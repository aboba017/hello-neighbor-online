#pragma once
#include "skeleton.hpp"
#include "rally.hpp"
namespace hn {
extern Obj aiController(Obj) asm("_ZN25UAIBlueprintHelperLibrary15GetAIControllerEP6AActor");
extern int moveTo(Obj,const Vec&,float,bool,bool,bool,bool,Obj,bool) asm("_ZN13AAIController14MoveToLocationERK7FVectorfbbbb11TSubclassOfI22UNavigationQueryFilterEb");
extern void stopMoving(Obj) asm("_ZN13AAIController12StopMovementEv");
extern void rotateTo(Obj,const Vec&) asm("_ZN9ANeighbor15RotationToPointERK7FVector");
extern void hitPlayer(Obj,const Vec&) asm("_ZN6AHuman3DieERK7FVector");
extern bool atHome(Obj) asm("_ZNK6AHuman6IsHomeEv");
extern Obj hiding(Obj) asm("_ZN6AHuman13GetHideObjectEv");
extern float blinded(Obj) asm("_ZN9ANeighbor8GetBlindEv");
extern int traceChannel(int) asm("_ZN12UEngineTypes18ConvertToTraceTypeE17ECollisionChannel");
struct Color {float r,g,b,a;};
struct alignas(16) Hit {uint8_t bytes[256]{};};
extern bool blocked(Obj,Vec,Vec,int,bool,const Array<Obj>&,int,Hit&,bool,Color,Color,float)
    asm("_ZN20UKismetSystemLibrary15LineTraceSingleEPK7UObject7FVectorS3_15ETraceTypeQuerybRK6TArrayIP6AActor22TSizedDefaultAllocatorILi32EEEN15EDrawDebugTrace4TypeER10FHitResultb12FLinearColorSH_f");
inline bool clearView(Obj npc,Vec source,Vec target){
    source.z+=49;target.z+=24;
    Array<Obj> ignore;Hit hit{};
    return !blocked(npc,source,target,traceChannel(3),false,ignore,0,hit,true,{},{},0);
}
struct Neighbor {
    Weak ref;
    Skeleton rig;
    Capture capture;
    Grab grab;
    bool paused=false,actorOn=false,motionOn=false,originalEyes=false;
    int64_t steer=0,sighted=0;
    Vec destination{};
    int chasing=0;
    void restore(){
        rig.releasePose();
        Obj a=ref.get();
        if(a && paused){
            setEyes(a,originalEyes);
            if(actorOn)setTick(a,true);
            if(auto m=movement(a);m && motionOn)setCompTick(m,true);
        }
        if(a && chasing)if(auto ai=aiController(a))stopMoving(ai);
        paused=false;chasing=0;sighted=0;steer=0;
    }
    void pursue(Obj npc,Header& h,const Packet* peers[],int64_t now){
        auto ai=aiController(npc);
        if(grab.send(h,now)){
            if(ai && now>=steer){stopMoving(ai);steer=now+240;}
            place(npc,grab.spot);return;
        }
        int slot=0;
        bool active=!h.caught && blinded(npc)<=0 && !(field<uint8_t>(npc,0x719)&10);
        if(active){
            // Compare all players in world space, independently of whether
            // their visual proxy has spawned or is hidden by the camera.
            float nearest=targetable(h,h.npc) && clearView(npc,h.npc.pos,h.pose.pos)?
                d2(h.npc.pos,h.pose.pos):sq(1801);
            for(int i=1;i<4;i++)if(peers[i] && now>=grab.cooldown[i]){
                const auto& remote=peers[i]->h;
                bool tracking=i==chasing && now-sighted<1400;
                float distance=d2(h.npc.pos,remote.pose.pos)*(tracking?.76f:1.f);
                if(distance>=nearest || !targetable(remote,h.npc,tracking))continue;
                if(!clearView(npc,h.npc.pos,remote.pose.pos))continue;
                nearest=distance;slot=i;
            }
        }
        if(!slot){
            // Finish approaching the last visible point around a corner,
            // never catch a player through the obstruction.
            if(active && chasing && peers[chasing] && !peers[chasing]->h.protectedPlayer &&
               now-sighted<900 && !close(h.npc.pos,destination,100))return;
            if(chasing && ai)stopMoving(ai);
            chasing=0;sighted=0;return;
        }
        auto p=peers[slot]->h.pose.pos;
        sighted=now;
        if(inReach(h.npc.pos,p)){
            if(ai)stopMoving(ai);
            chasing=0;rotateTo(npc,p);npcState(npc,2);
            grab.start(slot,poseOf(npc),now);grab.send(h,now);
            LOG("caught remote slot=%d event=%d",slot,h.catchId);
        }else if(ai && (now>=steer || chasing!=slot || !close(p,destination,185))){
            // Use the game's navmesh, retaining normal door and wall collisions.
            if(chasing!=slot || close(h.npc.pos,p,450))rotateTo(npc,p);
            int result=moveTo(ai,p,60.f,true,true,true,false,nullptr,true);
            if(slot!=chasing)LOG("tracking remote slot=%d route=%d",slot,result);
            destination=p;chasing=slot;steer=now+(result==0?130:260);
        }
    }
    void update(Obj npc,Packet& frame,const Packet* peers[],int me,bool scripted,Obj human,int64_t now){
        auto& out=frame.h;
        if(ref.get()!=npc){restore();ref.set(npc);capture={};steer=0;}
        if(!npc || !root(npc))return;
        if(scripted){
            // While the host waits at an overlap, the other players are
            // still walking there. Keep their NPC under host authority.
            if(!me && out.gate.kind==Zone && out.gate.phase==Gathering &&
               (out.gate.members&1) && !out.film){
                out.npc=poseOf(npc);
                if(sane(out.npc)){
                    out.neighbor=1;out.behavior=field<uint8_t>(npc,0x750);
                    out.eyes=eyesOpen(npc);rig.sample(component(npc,componentClass()),frame,true);
                }else out.npc={};
                return;
            }
            restore();return;
        }
        if(human)out.protectedPlayer=died(human) || atHome(human) || hiding(human)!=nullptr;
        auto m=component(npc,componentClass());
        if(!me){
            out.npc=poseOf(npc);
            bool grabbed=field<uint8_t>(npc,0x71a)!=0;
            bool dead=human && died(human);
            if(human && capture.correct(out.npc,out.pose,grabbed,dead,now))place(npc,out.npc);
            if(!sane(out.npc)){out.npc={};return;}
            out.caught=capture.inProgress;
            out.neighbor=1;
            pursue(npc,out,peers,now);
            out.behavior=field<uint8_t>(npc,0x750);
            out.eyes=eyesOpen(npc);
            rig.sample(m,frame,true);
        }else if(peers[0] && peers[0]->h.neighbor){
            const auto& host=peers[0]->h;
            if(!paused){
                originalEyes=eyesOpen(npc);actorOn=ticks(npc);setTick(npc,false);
                if(auto mv=movement(npc)){motionOn=compTicks(mv);setCompTick(mv,false);}
                paused=true;
            }
            place(npc,host.caught?host.npc:smooth(poseOf(npc),host.npc,.76f));
            if(host.behavior<16 && field<uint8_t>(npc,0x750)!=host.behavior)npcState(npc,host.behavior);
            if(eyesOpen(npc)!=bool(host.eyes))setEyes(npc,host.eyes);
            if(!rig.apply(m,host.npcRig,peers[0]->npcPose,&host) && rig.stopped)rig.releasePose();
            if(human && !out.protectedPlayer && close(out.pose.pos,host.npc.pos,360) && grab.receive(host,me)){
                float radius=0,height=0;capsule(npc,&radius,&height);
                Vec point=host.npc.pos;point.z+=height*.75f;
                hitPlayer(human,point);
                LOG("local catch slot=%d event=%d",me,host.catchId);
            }
        }else restore();
#ifdef HN_QA
        if(out.seq%120==15){
            const auto& h=me && peers[0]?peers[0]->h:out;
            int shapes=0;for(auto v:h.face)if(v)++shapes;
            LOG("poses human=%zu npc=%zu remote=%d facial=%d eyes=%d safe=%d parts=%zu",
                frame.actorPose.size(),me && peers[0]?peers[0]->npcPose.size():frame.npcPose.size(),
                int(rig.stopped),shapes,h.eyes,out.protectedPlayer,frame.parts.size());
        }
#endif
    }
};
}
