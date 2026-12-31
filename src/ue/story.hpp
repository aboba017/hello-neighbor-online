#pragma once
#include "engine.hpp"
#include "rally.hpp"
#include <unordered_map>
#include <unordered_set>

namespace hn {
extern void assignMovie(Obj,Obj,bool,bool,bool) asm("_ZN6AHuman11SetCutSceneEP19ALevelSequenceActorbbb");
inline bool has(const std::string& n,const char* s){return n.find(s)!=std::string::npos;}
inline bool storyBox(int map,const std::string& actor,const std::string& box,bool native){
    if(native)return true;
    if(has(actor,"BP_TeleportAct1_") || has(actor,"BP_TeleportScene_"))
        return box=="BoxComponent" || box=="Box";
    if(has(actor,"BP_Act1_Basement_"))return box=="BoxCutScene" || box=="BoxEnd";
    if(map==1 && has(actor,"BP_Act1_"))return box=="BoxCutScene2" || box=="BoxTutorial";
    if(has(actor,"BP_Act2FinishController"))return box=="Box";
    if(map==7 && (has(actor,"TriggerBox") || has(actor,"NeighborTrigger") || has(actor,"PlayerTrigger")))return true;
    return has(box,"BoxCutScene") || has(box,"BoxCutscene");
}
inline Rally offer(Key id,int kind,int from,Pose at,int to=0){
    Rally r;r.id=id;r.spot=at;r.kind=kind;r.from=from;r.to=to;r.phase=Arrived;return r;
}
inline Rally passage(int from,int to,Pose at){
    return offer(0x7061737300000000ULL | (Key(from)<<8) | to,Passage,from,at,to);
}
inline bool linkAllowed(int from,int to){
    if(!from || !to || from==20 || to==20 || from==to || from>levelCount || to>levelCount)return false;
    switch(from){
        case 1:return to==5 || to==2 || to==12 || to==13;
        case 5:return to==1 || to==2 || to==16;
        case 2:return to==3 || to==7 || to==14 || to==15 || to==16 || to==17;
        case 3:return to==7 || to==6 || to==17;
        case 6:return to==8 || to==4 || to==18 || to==19 || to==21;
        case 7:return to==6 || to==3;
        case 8:return to==4 || to==6 || to==10;
        case 4:case 9:case 10:case 11:return to==4 || (to>=9 && to<=11);
        case 12:case 13:return to==1;
        case 14:case 15:case 16:case 17:return to==2 || to==3;
        default:return to==6 || to==8;
    }
}
struct Area {
    Weak owner,component;
    Vec center{},extent{};
    bool armed=false,spent=false;
    bool query(Obj c)const{return c && (collisionMode(c)&1);}
    bool inside(Vec p,float half,float radius)const{
        auto c=component.get();if(!armed || !query(c))return false;
        if(std::fabs(center.x-p.x)>extent.x+radius || std::fabs(center.y-p.y)>extent.y+radius ||
            std::fabs(center.z-p.z)>extent.z+half)return false;
        Vec aim=p,nearest{};
        float shaft=std::max(0.f,half-radius);
        aim.z+=std::clamp(center.z-p.z,-shaft,shaft);
        float distance=closest(c,aim,&nearest,0);
        return distance>=0 && distance<=std::max(1.f,radius-1.f);
    }
    void restore(bool fire,Obj pawn){
        auto c=component.get();
        if(!armed || !c)return;
        armed=false;spent=fire;
        generate(c,true);
        if(fire){
            if(auto a=owner.get())refreshOverlaps(a,true);
            if(pawn && root(pawn))refreshOverlaps(pawn,true);
        }
    }
};
struct Episode {
    Barrier group;
    Screening screening;
    bool opening=false;
    Rally crossing{};
    Pose lastPlayer{};
    bool hadPlayer=false;
    int64_t togetherUntil=0;
    int travelTo=0;
    void switched(int old,int level){
        if(hadPlayer && linkAllowed(old,level)){
            crossing=passage(old,level,lastPlayer);
            LOG("transition %d to %d",old,level);
            if(group.released)group.reset();
        }
    }
};
struct Story {
    std::unordered_map<Key,Area> zones;
    std::unordered_map<Key,std::vector<Weak>> films;
    std::unordered_set<Key> played;
    Weak locked,pausedFilm,adjusted;
    float originalRate=1;
    int64_t scriptUntil=0,scanAt=0;
    Key windowScene=0,intro=0,tour=0,windowTrigger=0;
    int64_t lastUi=0,sceneReady=0,beginAt=0,forceAt=0,lessonGrace=0;
    bool popup=false,loadScreen=true;
    unsigned lessons=0;
    Key forced=0;
    bool waiting=false,pausedWorld=false;
    int track=0;
    void lock(Obj pc,bool stop,bool pause){
        if(auto old=locked.get();old && (!stop || old!=pc)){
            ignoreMove(old,false);ignoreLook(old,false);locked={};
        }
        if(stop && pc && !locked.get()){
            ignoreMove(pc,true);ignoreLook(pc,true);locked.set(pc);
        }
        if(pausedWorld && !pause){unpause(world,false);pausedWorld=false;}
        if(pause && !pausedWorld && !gamePaused(world))pausedWorld=unpause(world,true);
        waiting=stop;
    }
    void resume(){
        if(auto f=pausedFilm.get();f && isPaused(f))playFilm(f);
        pausedFilm={};
    }
    void normalRate(){
        if(auto f=adjusted.get())rateFilm(f,originalRate);
        adjusted={};
    }
    void detach(){
        lock(nullptr,false,false);resume();normalRate();
        for(auto& [id,z]:zones)z.restore(false,nullptr);
    }
    void scan(int map,Obj player,int64_t now){
        Array<Obj> list;all(world,actorClass(),&list);
        films.clear();
        for(int i=0;i<list.count;i++){
            Obj a=list.data[i];if(!a)continue;
            if(isA(a,sequenceActorClass())){
                Obj asset=sequenceAsset(a);if(!asset)continue;
                auto name=objectName(asset);
                if(has(name,"Service") || has(name,"Loading") || has(name,"Loop"))continue;
                Key id=key(asset);
                if(map==1 && name=="Act1_Intro_Master")intro=id;
                if(map==1 && name=="TutorialScene")tour=id;
                if(map==1 && name=="Act1_Sneaking_Master")windowScene=id;
                Weak f;f.set(a);films[id].push_back(f);
                continue;
            }
            auto type=field<Name>(a,0x18);
            if(!type)continue;
            auto n=objectName(a);
            bool native=isA(a,nativeTriggerClass());
            if(!native && !has(n,"BP_Act") && !has(n,"Trigger") && !has(n,"Teleport") && !has(n,"CutScene"))continue;
            auto boxes=components(a,boxClass());
            for(int j=0;j<boxes.count;j++){
                Obj c=boxes.data[j];if(!c)continue;
                auto b=objectName(c);if(!storyBox(map,n,b,native))continue;
                Key id=key(c);if(!id)continue;
                if(map==1 && b=="BoxCutScene2" && has(n,"BP_Act1_"))windowTrigger=id;
                Area& z=zones[id];
                if(z.component.get()!=c){
                    z={};z.owner.set(a);z.component.set(c);
                    float r;componentBounds(c,&z.center,&z.extent,&r);
                    int ch=(player && root(player))?collisionType(root(player)):2;
                    LOG("area %s.%s id=%llx center %.0f %.0f %.0f type=%d response=%d",n.c_str(),b.c_str(),
                        (unsigned long long)id,z.center.x,z.center.y,z.center.z,ch,collisionReaction(c,ch));
                }
            }
        }
        scanAt=now+(track++<2?1100:6000);
    }
    void inspectUi(int64_t now,bool opening){
        // Never reuse a positive result across a pause transition. The
        // widget may already be gone when its native OK button unpauses.
        if(now-lastUi<110 && !popup)return;
        lastUi=now;
        bool tutorial=false,loading=false;
        if(opening || popup || gamePaused(world)){
            Array<Obj> widgets;allWidgets(world,&widgets,widgetClass(),true);
            for(int i=0;i<widgets.count;i++){
                auto w=widgets.data[i];
                if(!w || !inViewport(w) || !visible(w))continue;
                auto name=objectName(w);
                if(has(name,"BPW_Loading"))loading=true;
                if(has(name,"BPW_TutorialMobile") || has(name,"TutorialPopup"))tutorial=true;
            }
        }
        if(popup!=tutorial || loading!=loadScreen)LOG("overlay tutorial=%d loading=%d paused=%d",tutorial,loading,gamePaused(world));
        popup=tutorial;loadScreen=loading;
    }
    bool knownClip(Key id)const{return id && (id==intro || id==windowScene || id==tour);}
    bool launchMissing(Key id,Obj human,int64_t now){
        // Restrict recovery to the three known Act I clips and an existing
        // local sequence actor. Prefer the runtime player with BP callbacks.
        if(!human || !knownClip(id) || !films.count(id) ||
           played.count(id) || forced==id || now<forceAt || loadScreen || popup || gamePaused(world))return false;
        Obj choice=nullptr;
        for(auto& weak:films.at(id)){
            auto a=weak.get();if(!a || !sequencePlayer(a) || key(sequenceAsset(a))!=id)continue;
            if(!choice || has(objectName(a),"LevelSequenceActor_"))choice=a;
        }
        if(!choice)return false;
        Obj f=sequencePlayer(choice);
        forced=id;forceAt=now+1200;
        assignMovie(human,choice,true,true,true);
        if(!isPlaying(f))playFilm(f);
        LOG("story recovery %s playing=%d",objectName(sequenceAsset(choice)).c_str(),isPlaying(f));
        return isPlaying(f);
    }
    void arms(bool multi){
        for(auto& [id,z]:zones){
            Obj c=z.component.get();if(!c || z.spent)continue;
            if(!multi){z.restore(false,nullptr);continue;}
            if((field<uint32_t>(c,0x210)&256u) && z.query(c)){
                generate(c,false);z.armed=true;
            }
        }
    }
    Obj currentMovie(Obj human,Header& h){
        // 648 AHuman::SetCutScene stores the sequence actor here. Only follow
        // it if it exists in the list of live actors. Loading loops stay local.
        Obj assigned=human?field<Obj>(human,0xb90):nullptr;
        for(auto& [id,actors]:films)for(auto& weak:actors){
            auto a=weak.get();if(!a || a!=assigned)continue;
            auto f=sequencePlayer(a);
            if(!f || (!isPlaying(f) && !isPaused(f)))continue;
            auto t=timeOf(f);
            if(t.num<=0 || t.den<=0)continue;
            float seconds=(t.frame+t.sub)*t.den/t.num;
            h.seconds=std::isfinite(seconds)?std::clamp(seconds,0.f,86400.f):0.f;h.film=id;
            return f;
        }
        return nullptr;
    }
    void matchRate(Obj f,const Header& self,const Header* host){
        if(!f || !host || !self.film || self.film!=host->film || !isPlaying(f)){normalRate();return;}
        if(adjusted.get()!=f){normalRate();adjusted.set(f);originalRate=rateOf(f);}
        float delta=host->seconds-self.seconds;
        float rate=originalRate*(std::fabs(delta)<.11f ? 1.f : 1.f+std::clamp(delta*.45f,-.38f,.38f));
        if(std::fabs(rateOf(f)-rate)>.01f)rateFilm(f,rate);
    }
    bool validOrder(const Rally& r,int level)const{
        if(!r.id || !sane(r.spot))return false;
        if(r.kind==Passage)return (level==r.from || level==r.to) && linkAllowed(r.from,r.to) &&
            r.id==passage(r.from,r.to,{}).id;
        if(r.from!=level)return false;
        if(r.kind==Film)return films.count(r.id)>0;
        auto it=zones.find(r.id);if(it==zones.end())return false;
        const Area& z=it->second;
        return !z.spent && std::fabs(r.spot.pos.x-z.center.x)<z.extent.x+160 &&
             std::fabs(r.spot.pos.y-z.center.y)<z.extent.y+160 && std::fabs(r.spot.pos.z-z.center.z)<z.extent.z+250;
    }
    bool step(Episode& ep,Header& h,const Packet* peers[],int me,int mask,int warp,int64_t now,Obj human,Obj pc,float* hud){
        bool multi=people(mask)>1;
        if(!beginAt)beginAt=now;
        if(now>=scanAt)scan(h.level,human,now);
        auto& barrier=ep.group;
        auto& g=barrier.route;
        const Header* host=peers[0]?&peers[0]->h:nullptr;
        Obj movie=currentMovie(human,h);
        float radius=28,height=h.halfHeight;
        if(human)capsule(human,&radius,&height);
        if(!multi){
            ep.screening={};ep.opening=false;lessons=0;lessonGrace=0;
            if(barrier.arrived && g.kind==Zone && zones.count(g.id))zones[g.id].restore(true,human);
            arms(false);ep.crossing={};barrier.reset();lock(nullptr,false,false);resume();normalRate();
            return false;
        }
        arms(true);
        hud[23]=movie?1:0;
        h.opening=ep.opening && h.level==1;
        inspectUi(now,h.opening);
        // A tutorial owns input only on the device showing it. All others
        // pause locally. Never mistake the mod's own pause for a tutorial.
        // A popup can appear after another player's lesson already paused
        // this world. Hand pause ownership to the native widget in that case.
        h.tutorial=popup && gamePaused(world);
        if(h.tutorial)pausedWorld=false;
        lessons=lessonMask(peers,mask,me,h.tutorial,lessons);
        if(lessons)lessonGrace=now+210;
        if(lessons || now<lessonGrace){
            h.gate=barrier.message(!me);
            bool wait=!h.tutorial;
            if(wait){
                hud[18]=1;hud[19]=people(mask)-people(lessons);hud[20]=people(mask);hud[22]=5;
            }
            lock(pc,wait,wait);normalRate();
            return true;
        }
        if(lessonGrace){
            lessonGrace=0;lock(pc,false,false);
        }
        if(h.opening && !loadScreen && human && !movie && !sceneReady && !gamePaused(world)){
            auto cam=camera(world,0);
            if(cam && close(cameraPos(cam),h.pose.pos,260))sceneReady=now;
        }
        const bool releasedBefore=ep.screening.released;
        const bool finished=ep.screening.update(h,peers,me,mask,now);
        if(!releasedBefore && ep.screening.released && ep.screening.id==windowScene){
            // Count from the party's resume, even after a long skip wait.
            scriptUntil=now+10500;
        }
        if(finished){
            // Still acknowledge the start if someone pressed skip immediately.
            if(!me && barrier.released)barrier.host(peers,mask,now);
            if(me && host && barrier.released && !host->gate.id)barrier.follow({},now);
            h.gate=barrier.message(!me);
            hud[18]=1;hud[19]=people(ep.screening.ready|(1<<me));hud[20]=people(mask);
            hud[21]=0;hud[22]=4;
            lock(pc,true,true);normalRate();
            return true;
        }
        if(h.opening && intro && ep.screening.id==intro && ep.screening.released){
            ep.opening=false;h.opening=0;
            // A previously completed save can leave the pawn at the house.
            // Correct only the exit of the first prologue in a fresh lobby.
            Pose street{{-7589,-11216,1607},{0,81.55f,0}};
            if(human && !close(h.pose.pos,street.pos,420)){
                place(human,street);if(pc)face(pc,street.angle);h.pose=poseOf(human);
                LOG("recovered Act I street spawn");
            }
        }
        if(me && host){
            if(sameGate(g,host->gate) || validOrder(host->gate,h.level) || !host->gate.id)
                barrier.follow(host->gate,now);
        }
        // If a script has already changed worlds, the transfer supersedes a
        // local movie. Joining the new world still requires the old party.
        if(ep.crossing.id && !sameGate(ep.crossing,g) && g.kind!=Passage)barrier.select(ep.crossing,now);
        if(!me && g.kind!=Passage){
            for(int i=1;i<4;i++)if(peers[i] && (mask&(1<<i))){
                const auto& remote=peers[i]->h;
                const auto& r=remote.gate;
                if(r.kind==Film && (remote.film!=r.id || played.count(r.id)))continue;
                if(r.phase==Arrived && (!g.id || r.kind==Passage) && validOrder(r,h.level)){
                    barrier.select(r,now);break;
                }
            }
        }
        if(h.opening && intro && !g.id && !played.count(intro)){
            barrier.select(offer(intro,Film,1,h.pose),now);
        }
        if(!g.id && h.player && human && !h.opening){
            if(movie && !played.count(h.film))barrier.select(offer(h.film,Film,h.level,h.pose),now);
            if(!g.id && !movie)for(auto& [id,z]:zones)if(z.inside(h.pose.pos,height,radius)){
                barrier.select(offer(id,Zone,h.level,h.pose),now);break;
            }
        }
        if(g.id && !barrier.released){
            if(g.kind==Film && !movie && h.level==1 && now-barrier.opened>2800 &&
               (g.id!=intro || (sceneReady && now-sceneReady>2800)) && launchMissing(g.id,human,now)){
                movie=currentMovie(human,h);
            }
            bool joinable=g.kind!=Film || !knownClip(g.id);
            bool jump=joinable && warp>0 && unsigned(warp)==barrier.ticket && !barrier.arrived && human && h.player;
            bool matched=(g.kind==Film && h.film==g.id);
            if(jump && !matched && !movie && g.from==h.level && validOrder(g,h.level)){
                place(human,g.spot);if(pc)face(pc,g.spot.angle);
                h.pose=poseOf(human);
                LOG("warp %llx -> %.0f %.0f %.0f",(unsigned long long)g.id,h.pose.pos.x,h.pose.pos.y,h.pose.pos.z);
            }
            bool here=matched && movie;
            if(g.kind==Film && !here)barrier.arrived=false;
            if(g.kind==Zone && h.player && zones.count(g.id))
                here=zones[g.id].inside(h.pose.pos,height,radius);
            if(g.kind==Passage)here=h.level==g.to || (h.player && (close(h.pose.pos,g.spot.pos,240) || now<ep.togetherUntil));
            if(here && !barrier.arrived){
                barrier.arrived=true;
                LOG("arrived slot=%d type=%d id=%llx",me,g.kind,(unsigned long long)g.id);
            }
            if(barrier.arrived && g.kind==Zone && human && !close(h.pose.pos,g.spot.pos,20) &&
               zones.count(g.id) && !zones[g.id].inside(h.pose.pos,height,radius)){
                place(human,g.spot);
            }
        }
        bool wasZone=g.kind==Zone && barrier.released;
        bool wasWindow=wasZone && g.id==windowTrigger;
        if(!me)barrier.host(peers,mask,now);
        if(wasZone && !g.id){
            // The final acknowledgement may clear the zone *after* normal
            // clip selection. Keep the screen blocked for this frame too.
            Key next=movie?h.film:wasWindow?windowScene:0;
            if(next && !played.count(next))barrier.select(offer(next,Film,h.level,h.pose),now);
        }
        if(g.phase==Release && !barrier.released && (g.kind!=Film || (movie && h.film==g.id))){
            barrier.released=true;
            lock(nullptr,false,false);
            LOG("release type=%d id=%llx mask=%d",g.kind,(unsigned long long)g.id,mask);
            if(g.kind==Zone && zones.count(g.id)){
                zones[g.id].restore(true,human);scriptUntil=now+3500;ep.togetherUntil=now+10000;
            }else if(g.kind==Film && movie && h.film==g.id){
                played.insert(g.id);ep.screening.start(g.id);resume();ep.togetherUntil=now+10000;
            }else if(g.kind==Passage){
                ep.crossing={};
                if(h.level!=g.to)ep.travelTo=g.to;
            }
        }
        bool pending=g.id && !barrier.released;
        bool preload=h.opening && !movie && !played.count(intro);
        // The native overlap can start the movie while the previous zone is
        // still being acknowledged. Hold the very first frame through that gap.
        bool handoff=(g.kind==Zone && barrier.released &&
            ((movie && !played.count(h.film)) || (g.id==windowTrigger && !played.count(windowScene)))) ||
            (pending && g.kind==Film && movie && h.film==g.id && !played.count(g.id));
        if(handoff && movie && isPlaying(movie) && !pausedFilm.get()){
            holdFilm(movie);pausedFilm.set(movie);
        }
        bool blocked=handoff || preload || (pending && (barrier.arrived || (g.kind==Film && knownClip(g.id))));
        if(pending || preload || handoff){
            hud[18]=blocked?1:2;
            hud[19]=people(g.members|(barrier.arrived?1<<me:0));hud[20]=people(mask);
            hud[21]=barrier.ticket;hud[22]=preload?6:handoff?Film:g.kind;
            if(!me && ((pending && g.kind==Film && now-barrier.opened>120000) ||
                        (preload && now-beginAt>125000)))hud[0]=4;
        }
        if(!handoff && (!pending || g.kind!=Film))resume();
        lock(pc,blocked,pending && barrier.arrived && g.kind!=Film);
        if(!pending)matchRate(movie,h,host);else normalRate();
        h.gate=barrier.message(!me);
        if(h.player && !movie && !ep.crossing.id){ep.lastPlayer=h.pose;ep.hadPlayer=true;}
        // The break-in and grab run in gameplay *after* the window movie.
        // Each local script must retain its own ticking Neighbor until the next shot.
        if(movie)scriptUntil=std::max<int64_t>(scriptUntil,now+(h.film==windowScene?10500:1800));
        if(me && host && host->film)scriptUntil=std::max<int64_t>(scriptUntil,now+400);
        return blocked || movie || now<scriptUntil;
    }
};
}
