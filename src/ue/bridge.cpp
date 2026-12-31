#include <cstddef>
#include <jni.h>
#include <android/log.h>
#include <unistd.h>
#include <mutex>
#include <chrono>
#define LOG(...) __android_log_print(ANDROID_LOG_INFO,"HNCoop",__VA_ARGS__)
#include "scene.hpp"
#include "session.hpp"

namespace hn {
static int64_t clockMs(){
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
struct Input {
    int round=0,chapter=0,me=-1,mask=0,warp=0;
    Bytes data[4];
};
struct Output {
    int round=0;
    float hud[24]{};
    Bytes packet;
    Output(){std::fill(hud+8,hud+16,-1.f);}
};
static std::mutex mutex;
static Input input;
static Output output;
static bool queued=false;
struct Game {
    int round=0,requested=0,level=0;
    int64_t asked=0,lastCheck=0;
    Episode ep;
    Session session;
    bool menu=false;
    Weak w;
    Scene scene;
    void clear(){
        if(w.get()==world)scene.detach();
        scene=Scene{};
    }
    void change(int id){
        LOG("travel %d -> %d",level,id);
        clear();requested=id;asked=clockMs();
        travel(id);
    }
    void step(Input& in,Output& out){
        out.round=in.round;
        if(!running || exiting || loading || gc || !world || !gameWorld(world) || !initialized(world) || !begun(world))return;
        auto now=clockMs();
        if(w.get()!=world){
            int old=level;
            scene=Scene{};w.set(world);level=current();menu=false;lastCheck=0;
            if(!requested && round && round==in.round)ep.switched(old,level);
            LOG("world %d active, thread %u",level,gameThread);
        }
        out.hud[1]=level;
        if(requested){
            if(level==requested){requested=0;}
            else if(now-asked>90000){requested=0;session.finish();out.hud[0]=-1;LOG("travel timeout");return;}
            else{out.hud[0]=3;return;}
        }
        if(round!=in.round){
            int prev=round;round=in.round;ep={};
            if(!round){
                clear();
                // Keep any end-of-level autosave on the LAN slots until the
                // old world has finished unloading.
                if(prev && level!=MENU){change(MENU);out.hud[0]=3;return;}
            }else{
                session.finish();
                if(in.chapter==1){
                    const bool isolated=session.start();
                    LOG("Act I session isolated=%d",int(isolated));
                    if(!isolated){round=0;out.hud[0]=-4;return;}
                    ep.opening=true;
                }
                out.hud[0]=3;
                change(in.chapter);return;
            }
        }
        if(!round){
            if(level==MENU && session.temporary.get())session.finish();
            if(!lastCheck || now-lastCheck>700){lastCheck=now;menu=inMainMenu(level);}
            out.hud[0]=menu?1:2;return;
        }
        out.hud[0]=2;
        if(level==MENU){session.finish();out.hud[0]=4;return;}
        if(!level){out.hud[0]=5;return;}
        Packet packets[4];const Packet* peers[4]{};
        for(int i=0;i<4;i++)if(i!=in.me && packets[i].read(in.data[i],i==0)){
            peers[i]=&packets[i];
        }
        out.packet=scene.update(level,in.me,peers,out.hud,ep,in.mask,in.warp,now);
        if(ep.travelTo && (in.me || now-ep.group.sent>=300)){
            int target=ep.travelTo;ep.travelTo=0;ep.hadPlayer=false;
            if(target!=level){change(target);out.hud[0]=3;return;}
        }
        if(scene.tick==1 || scene.tick%250==0)
            LOG("map=%d slot=%d player=%.0f npc=%.0f avatars=%.0f props=%.0f bodies=%.0f bytes=%zu",
                level,in.me,out.hud[2],out.hud[3],out.hud[4],out.hud[5],out.hud[6],out.packet.size());
    }
};
static void frame(void*){
    static Game game;
    Input in;
    {std::lock_guard<std::mutex> guard(mutex);in=std::move(input);}
    Output out;
    if(static_cast<uint32_t>(gettid())==gameThread)game.step(in,out);
    else{out.hud[0]=-2;out.round=in.round;LOG("Game thread mismatch %d vs %u",gettid(),gameThread);}
    {std::lock_guard<std::mutex> guard(mutex);output=std::move(out);queued=false;}
}
// UE4 TUniqueFunction<void()> stores an inline erased callable. The UE graph task
// moves 32 inline bytes, invokes getAddress and the function, then destroys the payload.
// This stateless adapter allocates nothing and never holds a JNI pointer.
static void* addr(void* p){return p;}
static void done(void*){}
static void schedule(){
    static void* ops[]={reinterpret_cast<void*>(&done),reinterpret_cast<void*>(&addr),reinterpret_cast<void*>(&done)};
    // This Android 4.27 build assigns AudioThread=1 and GameThread=2.
    Task t{};t.call=frame;t.ops=ops;asyncTask(2,&t);
}
}
extern "C" JNIEXPORT jbyteArray JNICALL Java_lan_Bridge_exchange(
    JNIEnv* env,jclass,jint round,jint chapter,jint me,jobjectArray frames,jfloatArray hud,jint mask,jint warp){
    using namespace hn;
    if(!hud || env->GetArrayLength(hud)!=24 || (round && (me<0 || me>3 || chapter<1 || chapter>4)))return nullptr;
    Input next;next.round=round;next.chapter=chapter;next.me=me;next.mask=mask&15;next.warp=warp;
    if(round && frames && env->GetArrayLength(frames)==4){
        for(int i=0;i<4;i++){
            auto b=static_cast<jbyteArray>(env->GetObjectArrayElement(frames,i));
            if(!b)continue;
            int len=env->GetArrayLength(b);
            if(len>0 && len<=49152){
                next.data[i].resize(len);
                env->GetByteArrayRegion(b,0,len,reinterpret_cast<jbyte*>(next.data[i].data()));
            }
            env->DeleteLocalRef(b);
        }
    }
    Output prev;
    bool send=false;
    {
        std::lock_guard<std::mutex> guard(mutex);
        if(!next.warp && input.round==round)next.warp=input.warp;
        input=std::move(next);
        if(output.round==round){
            std::memcpy(prev.hud,output.hud,sizeof(prev.hud));
            prev.packet=std::move(output.packet);
        }
        if(!queued && tidSet && running && !exiting && !loading && graphRunning()){
            queued=true;send=true;
        }
    }
    if(send)schedule();
    env->SetFloatArrayRegion(hud,0,24,prev.hud);
    if(prev.packet.empty())return nullptr;
    auto buf=env->NewByteArray(prev.packet.size());
    if(buf)env->SetByteArrayRegion(buf,0,prev.packet.size(),reinterpret_cast<const jbyte*>(prev.packet.data()));
    return buf;
}
