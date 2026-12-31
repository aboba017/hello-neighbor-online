#pragma once
#include "story.hpp"
#include "hands.hpp"
#include <unordered_map>
#include <array>

namespace hn {
constexpr int MENU=20;
static const char16_t* levels[]={
    u"", u"Act1_Main", u"Act2_Main", u"Apartments_Main", u"Final",
    u"Act1_Basement_Main",u"Act3_Main",u"Act3_Intro_Main",u"Act3_Basement",
    u"Final_Thing",u"FinalBattle_Scene",u"FinaleMain",u"CarCrash",u"GiantNeighbor",
    u"AmusementPark",u"Hospital",u"BasementWakeup",u"Missing",u"Fear_Darkness",
    u"Fear_School",u"Start",u"Fear_Supermarket"
};
static_assert(sizeof(levels)/sizeof(levels[0])==levelCount+1,"level list");
inline int current(){
    auto value=text(mapName(world,true));
    for(int n=1;n<=levelCount;n++)if(value==levels[n])return n;
    return 0;
}
inline bool inMainMenu(int map){
    if(map==MENU)return true;
    Array<Obj> widgets;allWidgets(world,&widgets,widgetClass(),true);
    for(int i=0;i<widgets.count;i++){
        auto w=widgets.data[i];if(!w || !inViewport(w) || !visible(w))continue;
        auto path=text(pathName(w));
        if(path.find(u"UI_MainMenu_C")!=std::u16string::npos)return true;
    }
    return false;
}
inline void travel(int id){
    if(id<1 || id>levelCount)return;
    Name n{};makeName(&n,levels[id],1);
    auto gi=instance(world);
    if(isA(gi,gameClass())){
        for(int i=0;i<=31;i++)if(getMap(gi,i)==n){startMap(gi,i);break;}
    }
    Str options;
    unpause(world,false);
    openLevel(world,n,true,&options);
}

struct Model {
    Weak actor;
    HandView hand;
    Motion motion;
    float scale=1;
    Name head=0;
    Pose last{};
    void erase(){
        hand.clear();
        if(auto p=actor.get())destroy(p);
        *this={};
    }
    bool show(const Header& h,Obj item,int64_t now,bool overlap){
        Pose p=h.pose;p.pos.z-=h.halfHeight;
        p.angle={0,h.pose.angle.yaw-90,0};
        Obj a=actor.get();
        if(!a){
            Obj model=load(meshClass(),nullptr,u"/Game/Player/PlayerChild/SkeletalMesh/player_kid.player_kid",nullptr,0,nullptr,true,nullptr);
            if(!model)return false;
            // Pose bounds are cached in local space on registration. A translated
            // spawn can double the offset until the first visible mesh tick.
            Transform t{};
            scale=std::clamp(std::max(76.f,h.halfHeight)*2/284.f,.53f,1.4f);
            a=spawn(world,meshActorClass(),&t,1,nullptr);
            if(!a)return false;
            a=finish(a,&t);if(!a)return false;
            actor.set(a);motion={};last=p;
            auto m=component(a,componentClass());
            if(!m){erase();return false;}
            mobility(m,2);collisions(a,false);setMesh(m,model,true);
            setScale(a,{scale,scale,scale});setHidden(m,false,1);setVisible(m,true,1);
            mainPass(m,true);hidden(a,false);setCompTick(m,true);
            makeName(&head,u"DEF-head",1);
            hand.bind(m);
        }
        auto mesh=component(a,componentClass());
        if(!mesh){erase();return false;}
        hand.choose(h.held,item,now);
        motion.play(mesh,h,hand,now);
        last=smooth(last,p,.65f);place(a,last);
        hidden(a,overlap);
        hand.sync(mesh,last,overlap || (motion.take && now-motion.take<145));
        return true;
    }
    void label(Obj pc,int width,int height,float* out,const Header& h,bool report){
        Vec v=last.pos;v.z+=scale*310;
        Obj a=actor.get();Obj m=a?component(a,componentClass()):nullptr;
        Vec pivot=m?bone(m,head,0):Vec{};
        if(sane(pivot) && pivot.z>last.pos.z+30 && close(last.pos,pivot,scale*380)){
            v=pivot;v.z+=scale*78;
        }
        if(a && report){
            Vec actual=poseOf(a).pos,center{},extent{},sc=getScale(a);
            bounds(a,false,&center,&extent,false);
            LOG("avatar xyz=%.0f/%.0f/%.0f desiredZ=%.0f half=%.0f scale=%.2f bounds=%.0f/%.0f/%.0f extZ=%.0f head=%.0f drawn=%d",
                actual.x,actual.y,actual.z,last.pos.z,h.halfHeight,sc.z,center.x,center.y,center.z,extent.z,pivot.z,(int)rendered(a,1));
        }
        XY screen{};
        if(pc && width>0 && height>0 && project(pc,v,&screen,false)){
            out[0]=screen.x/width;out[1]=screen.y/height;
        }
    }
};

struct Neighbor {
    Weak ref;
    Capture capture;
    bool paused=false,actorOn=false,motionOn=false;
    void restore(){
        Obj a=ref.get();
        if(a && paused){
            if(actorOn)setTick(a,true);
            if(auto m=movement(a);m && motionOn)setCompTick(m,true);
        }
        paused=false;
    }
    void update(Obj npc,Header& out,const Header* authority,bool host,bool scripted,Obj human,int64_t now){
        if(ref.get()!=npc){restore();ref.set(npc);}
        if(!npc || !root(npc))return;
        if(scripted)restore();
        if(host){
            out.npc=poseOf(npc);
            bool grabbed=field<uint8_t>(npc,0x71a)!=0;
            bool dead=human && died(human);
            bool before=capture.inProgress;
            if(scripted && capture.inProgress)capture.until=now+2000;
            if(human && capture.correct(out.npc,out.pose,grabbed,dead,now) && !scripted){
                place(npc,out.npc);
            }
            if(before!=capture.inProgress)LOG("capture %d xyz %.0f %.0f %.0f",int(capture.inProgress),
                 capture.point.pos.x,capture.point.pos.y,capture.point.pos.z);
            if(scripted)return;
            out.caught=capture.inProgress;
            if(sane(out.npc)){
                out.neighbor=1;out.behavior=field<uint8_t>(npc,0x750);
            }else out.npc={};
        }else if(!scripted && authority && authority->neighbor){
            if(!paused){
                actorOn=ticks(npc);setTick(npc,false);
                if(auto m=movement(npc)){motionOn=compTicks(m);setCompTick(m,false);}
                paused=true;
            }
            place(npc,authority->caught?authority->npc:smooth(poseOf(npc),authority->npc,.8f));
            if(!authority->caught && authority->behavior<16 && field<uint8_t>(npc,0x750)!=authority->behavior)
                npcState(npc,authority->behavior);
        }else restore();
    }
};

struct Prop {
    Weak ref;
    Kind kind{};
    int last=-1;
    uint32_t pending=0, latest[4]{};
    int resend=0;
    int read(Obj a)const{
        switch(kind){
        case Door:return field<Obj>(a,0x350)?field<uint8_t>(a,0x341):-1;
        case Glass:{
            int mask=0;
            for(int i=0;i<8;i++)if(broken(a,i))mask|=1<<i;
            return mask;
        }
        case Lock:return field<Obj>(a,0x390)?0:1;
        case Board:return field<Obj>(a,0x358)?0:1;
        case Trap:return field<Obj>(a,0x350)?trapState(a):-1;
        case Power:return field<Obj>(a,0x348)?int(powerBroken(a)):-1;
        }
        return -1;
    }
    void apply(Obj a,int value){
        int before=read(a);
        if(before<0 || before==value)return;
        switch(kind){
        case Door:if(value<=3)doorState(a,value,nullptr);break;
        case Glass:
            for(int i=0;i<8;i++)if(((value^before)>>i)&1)breakPane(a,i,(value>>i)&1,false);
            break;
        case Lock:if(value && !before)unlock(a);break;
        case Board:if(value && !before && field<Obj>(a,0x228) && field<Obj>(a,0x238))freeBoard(a);break;
        case Trap:if(value<=5)setTrap(a,value);break;
        case Power:breakPower(a,value!=0);break;
        }
    }
};
struct Rigid {
    Weak ref;
    bool remote=false,wasPhysics=false;
    int owner=-1;
    int grace=0;
    Pose last{};
    bool known=false;
    void conceal(Obj a,Obj c,bool take){
        if(remote==take)return;
        if(take){
            wasPhysics=simulating(c,0);
            if(wasPhysics)simulate(c,false);
            collisions(a,false);hidden(a,true);
        }else{
            hidden(a,false);collisions(a,true);
            if(wasPhysics)simulate(c,true);
        }
        remote=take;
    }
    void release(){
        if(auto a=ref.get();remote && a)if(auto c=primitive(a))conceal(a,c,false);
    }
    void apply(const Body& b){
        auto a=ref.get();if(!a || remote || !root(a))return;
        auto c=primitive(a);if(!c || !simulating(c,0))return;
        Pose p=poseOf(a);
        if(close(p.pos,b.pose.pos,1.8f) && std::fabs(swing(p.angle.yaw,b.pose.angle.yaw))<1.5f &&
           std::fabs(swing(p.angle.pitch,b.pose.angle.pitch))<1.5f && std::fabs(swing(p.angle.roll,b.pose.angle.roll))<1.5f &&
           close(linear(c,0),b.v,5) && close(angular(c,0),b.w,.25f))return;
        place(a,b.pose);setLinear(c,b.v,false,0);setAngular(c,b.w,false,0);
    }
};
struct Scene {
    std::unordered_map<Key,Prop> props;
    std::unordered_map<Key,Rigid> rigid;
    std::array<Model,4> models{};
    std::unordered_map<Key,Weak> types;
    struct Identity {Weak actor;Key value=0;};
    std::unordered_map<Key,Identity> transient;
    Key itemKey(Obj a,bool discover=false){
        if(!a)return 0;
        Key raw=key(a);
        auto it=transient.find(raw);
        if(it!=transient.end() && it->second.actor.get()==a)return it->second.value;
        if(!discover || !has(objectName(a),"_2147"))return raw;
        // UE allocates runtime suffixes independently on each device. Bind
        // once at spawn, before inventory attachment can move the item.
        auto pos=poseOf(a).pos;if(!sane(pos))return raw;
        Key id=key(field<Obj>(a,0x10));
        for(float f:{pos.x,pos.y,pos.z}){id^=uint32_t(int32_t(std::round(f/8.f)));id*=1099511628211ULL;}
        if(!id || (rigid.count(id) && rigid.at(id).ref.get() && rigid.at(id).ref.get()!=a)
             || (props.count(id) && props.at(id).ref.get() && props.at(id).ref.get()!=a))id=raw;
        auto& alias=transient[raw];alias.actor.set(a);alias.value=id;return id;
    }
    Key selected=0,previousItems[4]{};
    uint8_t pickups=0;
    Neighbor neighbor;
    Story story;
    Weak npc;
    uint32_t serial=0;
    int tick=0;
    void detach(){
        story.detach();
        neighbor.restore();
        for(auto& m:models)m.erase();
        for(auto& pair:rigid)pair.second.release();
    }
    void scan(){
        npc.set(one(world,neighborClass()));
        for(auto it=props.begin();it!=props.end();)if(!it->second.ref.get())it=props.erase(it);else ++it;
        for(auto it=rigid.begin();it!=rigid.end();)if(!it->second.ref.get())it=rigid.erase(it);else ++it;
        const Obj kinds[]={nullptr,doorClass(),glassClass(),lockClass(),boardClass(),trapClass(),powerClass()};
        Array<Obj> flat;all(world,flatClass(),&flat);
        for(int i=0;i<flat.count;i++){
            Obj a=flat.data[i];if(!a || !root(a))continue;
            Kind k{};
            for(int j=Door;j<=Power;j++)if(isA(a,kinds[j])){k=Kind(j);break;}
            Obj c=primitive(a);
            bool physical=c && (pickup(a) || simulating(c,0));
            if(!physical && !k)continue;
            Key id=itemKey(a,true);if(!id)continue;
            if(k){
                auto& p=props[id];
                if(p.ref.get()!=a){p={};p.ref.set(a);p.kind=k;}
            }
            if(physical){
                if(pickup(a))types[key(field<Obj>(a,0x10))].set(a);
                auto& r=rigid[id];
                if(r.ref.get()!=a){r={};r.ref.set(a);}
            }
        }
    }
    void readPlayer(Header& h,Obj player){
        if(!isA(player,humanClass()) || !root(player))return;
        Pose p=poseOf(player);if(!sane(p))return;
        h.player=1;h.pose=p;
        Vec v=velocity(player);
        if(sane(v))h.speed=std::min(10000.f,std::sqrt(sq(v.x)+sq(v.y)));
        float radius=0,height=0;capsule(player,&radius,&height);
        if(height>10 && height<300)h.halfHeight=height;
        auto mv=movement(player);
        if(sane(v,50000))h.vz=v.z;
        if(mv && isA(mv,characterMovementClass()))h.air=airborne(mv);
        if(auto inv=inventory(player)){
            for(int i=0;i<4;i++)h.items[i]=itemKey(itemAt(inv,i));
            auto active=selectedItem(inv);
            auto id=itemKey(active);
            if(active && owns(h,id)){
                h.held=id;h.heldType=key(field<Obj>(active,0x10));
                if(id!=selected && std::find(previousItems,previousItems+4,id)==previousItems+4)++pickups;
            }
        }
        std::copy(h.items,h.items+4,previousItems);selected=h.held;h.pickupSeq=pickups;
    }
    void interact(Packet& out,const Packet* peers[],int me){
        const bool host=me==0;
        int matched=0;
        if(host){
            for(int i=1;i<4;i++)if(peers[i]){
                for(auto& req:peers[i]->steps){
                    auto it=props.find(req.id);if(it==props.end())continue;
                    auto& p=it->second;
                    if(req.kind!=p.kind || req.event==0 || p.latest[i]==req.event)continue;
                    p.latest[i]=req.event;
                    Obj a=p.ref.get();if(!a || !root(a) || !permitted(peers[i]->h,poseOf(a).pos,p.kind))continue;
                    LOG("client action slot=%d type=%d value=%d",i,int(p.kind),req.value);
                    p.apply(a,req.value);
                }
            }
        }
        for(auto& [id,p]:props){
            auto a=p.ref.get();if(!a || !root(a))continue;
            int v=p.read(a);if(v<0 || v>255 || (p.kind==Door && v>3) || (p.kind==Trap && v>5))continue;
            if(host){
                out.steps.push_back({id,0,p.kind,uint8_t(v)});
            }else{
                if(p.last!=-1 && p.last!=v && permitted(out.h,poseOf(a).pos,p.kind)){
                    p.pending=++serial;p.resend=5;
                }
                if(p.resend>0 && out.steps.size()<32){
                    out.steps.push_back({id,p.pending,p.kind,uint8_t(v)});--p.resend;
                }
            }
            p.last=v;
        }
        if(!host && peers[0]){
            for(auto& s:peers[0]->steps){
                auto it=props.find(s.id);if(it==props.end())continue;
                auto& p=it->second;if(s.kind!=p.kind)continue;
                ++matched;
                if(p.last==s.value){p.resend=0;continue;}
                if(p.resend>0)continue;
                if(Obj a=p.ref.get();a && root(a)){
                    p.apply(a,s.value);
                    if(p.ref.get())p.last=p.read(a);
                }
            }
        }
        if(!host && peers[0] && tick%200==20)LOG("world matched=%d/%d",matched,int(peers[0]->steps.size()));
    }
    void physics(Packet& out,const Packet* peers[],int me){
        const bool host=me==0;
        std::vector<Body> refill;
        for(auto& [id,r]:rigid){
            auto a=r.ref.get();if(!a || !root(a))continue;
            auto c=primitive(a);if(!c)continue;
            bool mine=owns(out.h,id);
            int owner=-1;
            for(int i=0;i<4;i++)if(i!=me && peers[i] && owns(peers[i]->h,id)){
                if(i==r.owner || !host || close(peers[i]->h.pose.pos,poseOf(a).pos,520)){owner=i;break;}
            }
            if(mine){r.owner=me;r.grace=9;continue;}
            if(owner>=0){
                r.owner=owner;r.grace=9;
                if(pickup(a))r.conceal(a,c,true);
                continue;
            }
            r.conceal(a,c,false);
            bool released=r.grace>0;
            if(released)--r.grace;else r.owner=-1;
            if(!simulating(c,0))continue;
            if(!host && !(released && r.owner==me))continue;
            Pose p=poseOf(a);if(!sane(p))continue;
            bool moved=!r.known || !close(p.pos,r.last.pos,1.5f) ||
                std::fabs(swing(p.angle.yaw,r.last.angle.yaw))>1 ||
                std::fabs(swing(p.angle.roll,r.last.angle.roll))>1 ||
                std::fabs(swing(p.angle.pitch,r.last.angle.pitch))>1;
            if(!moved && !released && ((id+tick)%40)!=0)continue;
            Body b{id,p,linear(c,0),angular(c,0)};
            if(!sane(b.v,50000) || !sane(b.w,2000))continue;
            if(moved || released)out.bodies.push_back(b);else refill.push_back(b);
            r.last=p;r.known=true;
        }
        out.bodies.insert(out.bodies.end(),refill.begin(),refill.end());
        if(!host && out.bodies.size()>12)out.bodies.resize(12);
        for(int i=0;i<4;i++)if(peers[i] && (host || i==0)){
            for(auto& b:peers[i]->bodies){
                auto it=rigid.find(b.id);if(it==rigid.end() || owns(out.h,b.id))continue;
                auto& r=it->second;
                if(host){
                    if(r.owner!=i || r.grace==0 || !peers[i]->h.player ||
                       !close(peers[i]->h.pose.pos,b.pose.pos,1050) || !sane(b.v,5500))continue;
                }else if(r.owner==me && r.grace>0)continue;
                r.apply(b);
            }
        }
    }
    Bytes update(int level,int me,const Packet* peers[],float hud[24],Episode& ep,int mask,int warp,int64_t now){
        Packet out;out.h.level=level;out.h.seq=++tick;
        if(tick==1 || tick==8 || tick%60==0)scan();
#ifdef HN_QA
        if(tick==25 || tick==1200){
            Array<Obj> list;all(world,actorClass(),&list);
            for(int i=0;i<list.count;i++){
                Obj a=list.data[i];if(!a)continue;
                auto name=objectName(a);
                if(name.find("Act")==std::string::npos && name.find("Trigger")==std::string::npos &&
                   name.find("Teleport")==std::string::npos && name.find("Basement")==std::string::npos &&
                   name.find("Sequence")==std::string::npos && name.find("Tutorial")==std::string::npos)continue;
                auto bs=components(a,boxClass());
                for(int j=0;j<bs.count;j++){
                    Obj c=bs.data[j];Vec v{},e{};float r=0;componentBounds(c,&v,&e,&r);
                    LOG("BOX %s %s %.0f %.0f %.0f ext %.0f %.0f %.0f gen=%d mode=%d pawn=%d",name.c_str(),objectName(c).c_str(),v.x,v.y,v.z,e.x,e.y,e.z,int((field<unsigned>(c,0x210)&256)!=0),collisionMode(c),collisionReaction(c,2));
                }
                if(isA(a,sequenceActorClass()))LOG("FILM %s %s",name.c_str(),objectName(sequenceAsset(a)).c_str());
            }
        }
#endif
        auto pc=controller(world,0);
        auto player=pawn(world,0);
        readPlayer(out.h,player);
        Obj human=out.h.player?player:nullptr;
#ifdef HN_QA
        if(human && tick%240==28){
            int n=0;
            for(auto& [key,body]:rigid)if(auto p=body.ref.get();p && pickup(p) && close(poseOf(p).pos,out.h.pose.pos,660) && n++<14){
                auto v=poseOf(p).pos;
                LOG("near %s %.0f %.0f %.0f",objectName(p).c_str(),v.x,v.y,v.z);
            }
        }
#endif
        bool scripted=story.step(ep,out.h,peers,me,mask,warp,now,human,pc,hud);
        for(int i=0;i<4;i++)if(peers[i] && peers[i]->h.level!=level)peers[i]=nullptr;
        if(!npc.get() && tick%12==1)npc.set(one(world,neighborClass()));
        neighbor.update(npc.get(),out.h,peers[0]?&peers[0]->h:nullptr,me==0,scripted,human,now);
        int width=0,height=0;if(pc)viewport(pc,&width,&height);
        for(int i=0;i<4;i++){
            if(i==me)continue;
            if(scripted || !peers[i] || peers[i]->h.film || !peers[i]->h.player){models[i].erase();continue;}
            auto& h=peers[i]->h;
            bool overlap=out.h.player && close(out.h.pose.pos,h.pose.pos,45);
            Obj item=nullptr;
            if(owns(h,h.held)){
                auto it=rigid.find(h.held);if(it!=rigid.end())item=it->second.ref.get();
                if(!item && types.count(h.heldType))item=types[h.heldType].get();
            }
            if(models[i].show(h,item,now,overlap)){
                if(overlap)continue;
                models[i].label(pc,width,height,hud+8+2*i,h,tick%100==20);
                hud[4]++;
            }
        }
        if(!scripted){interact(out,peers,me);physics(out,peers,me);}
        hud[2]=out.h.player;hud[3]=npc.get()?1:0;
        hud[5]=props.size();hud[6]=rigid.size();hud[7]=out.bodies.size();
        hud[16]=out.steps.size();hud[17]=neighbor.paused?1:0;
        if(tick%100==20){
            LOG("story id=%llx t=%.2f scripted=%d phase=%d mask=%d capture=%d",(unsigned long long)out.h.film,out.h.seconds,scripted,out.h.gate.phase,mask,int(out.h.caught));
            Vec my=out.h.pose.pos;auto cam=camera(world,0);Vec eye=cam?cameraPos(cam):Vec{};
            Vec n=npc.get()?poseOf(npc.get()).pos:Vec{};
            LOG("local %.0f/%.0f/%.0f eyes %.0f/%.0f/%.0f half=%.0f speed=%.0f npc %.0f/%.0f/%.0f synced=%d",
                my.x,my.y,my.z,eye.x,eye.y,eye.z,out.h.halfHeight,out.h.speed,n.x,n.y,n.z,(int)neighbor.paused);
        }
        return out.pack();
    }
};
}
