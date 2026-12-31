#pragma once
#include "engine.hpp"
#include "rally.hpp"
#include <unordered_map>
#include <unordered_set>

namespace hn {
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
    Key windowScene=0;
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
            if(!f || (!isPlaying(f) && !isPaused(f) && f!=pausedFilm.get()))continue;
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
        if(now>=scanAt)scan(h.level,human,now);
        auto& barrier=ep.group;
        auto& g=barrier.route;
        const Header* host=peers[0]?&peers[0]->h:nullptr;
        Obj movie=currentMovie(human,h);
        float radius=28,height=h.halfHeight;
        if(human)capsule(human,&radius,&height);
        if(!multi){
            ep.screening={};
            if(barrier.arrived && g.kind==Zone && zones.count(g.id))zones[g.id].restore(true,human);
            arms(false);ep.crossing={};barrier.reset();lock(nullptr,false,false);resume();normalRate();
            return false;
        }
        arms(true);
        const bool finished=ep.screening.update(h,peers,me,mask,now);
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
        if(me && host){
            if(sameGate(g,host->gate) || validOrder(host->gate,h.level) || !host->gate.id)
                barrier.follow(host->gate,now);
        }
        // If a script has already changed worlds, the transfer supersedes a
        // local movie. Joining the new world still requires the old party.
        if(ep.crossing.id && !sameGate(ep.crossing,g) && g.kind!=Passage)barrier.select(ep.crossing,now);
        if(!me && g.kind!=Passage){
            for(int i=1;i<4;i++)if(peers[i] && (mask&(1<<i))){
                const auto& r=peers[i]->h.gate;
                if(r.phase==Arrived && (!g.id || r.kind==Passage) && validOrder(r,h.level)){
                    barrier.select(r,now);break;
                }
            }
        }
        if(!g.id && h.player && human){
            if(movie && !played.count(h.film))barrier.select(offer(h.film,Film,h.level,h.pose),now);
            if(!g.id && !movie)for(auto& [id,z]:zones)if(z.inside(h.pose.pos,height,radius)){
                barrier.select(offer(id,Zone,h.level,h.pose),now);break;
            }
        }
        if(g.id && !barrier.released){
            bool jump=warp>0 && unsigned(warp)==barrier.ticket && !barrier.arrived && human && h.player;
            bool matched=(g.kind==Film && h.film==g.id);
            if(jump && !matched && !movie && g.from==h.level && validOrder(g,h.level)){
                place(human,g.spot);if(pc)face(pc,g.spot.angle);
                h.pose=poseOf(human);
                if(g.kind==Film){
                    for(auto& [id,z]:zones)if(z.inside(h.pose.pos,height,radius)){
                        z.restore(true,human);break;
                    }
                }
                LOG("warp %llx -> %.0f %.0f %.0f",(unsigned long long)g.id,h.pose.pos.x,h.pose.pos.y,h.pose.pos.z);
            }
            // A save may mark an intro as seen. Let that player explicitly
            // join at the invite, then wait for the other viewers to finish.
            bool here=matched || (jump && g.kind==Film && !movie && g.from==h.level &&
                now-barrier.opened>=4000 && validOrder(g,h.level));
            if(g.kind==Zone && h.player && zones.count(g.id))
                here=zones[g.id].inside(h.pose.pos,height,radius);
            if(g.kind==Passage)here=h.level==g.to || (h.player && (close(h.pose.pos,g.spot.pos,240) || now<ep.togetherUntil));
            if(here && !barrier.arrived){
                barrier.arrived=true;
                LOG("arrived slot=%d type=%d id=%llx",me,g.kind,(unsigned long long)g.id);
            }
            if(matched && movie && isPlaying(movie) && !played.count(g.id) && !pausedFilm.get()){
                holdFilm(movie);pausedFilm.set(movie);
            }
            if(barrier.arrived && g.kind==Zone && human && !close(h.pose.pos,g.spot.pos,20) &&
               zones.count(g.id) && !zones[g.id].inside(h.pose.pos,height,radius)){
                place(human,g.spot);
            }
        }
        if(!me)barrier.host(peers,mask,now);
        if(g.phase==Release && !barrier.released){
            barrier.released=true;
            lock(nullptr,false,false);
            LOG("release type=%d id=%llx mask=%d",g.kind,(unsigned long long)g.id,mask);
            if(g.kind==Zone && zones.count(g.id)){
                zones[g.id].restore(true,human);scriptUntil=now+3500;ep.togetherUntil=now+10000;
            }else if(g.kind==Film){
                played.insert(g.id);ep.screening.start(g.id);resume();ep.togetherUntil=now+10000;
            }else if(g.kind==Passage){
                ep.crossing={};
                if(h.level!=g.to)ep.travelTo=g.to;
            }
        }
        bool pending=g.id && !barrier.released;
        if(pending && (barrier.arrived || g.kind!=Film || now-barrier.opened>4000)){
            hud[18]=barrier.arrived?1:2;hud[19]=people(g.members|(barrier.arrived?1<<me:0));hud[20]=people(mask);
            hud[21]=barrier.ticket;hud[22]=g.kind;
        }
        if(!pending || g.kind!=Film)resume();
        lock(pc,pending && barrier.arrived,pending && barrier.arrived && g.kind!=Film);
        if(!pending)matchRate(movie,h,host);else normalRate();
        h.gate=barrier.message(!me);
        if(h.player && !movie && !ep.crossing.id){ep.lastPlayer=h.pose;ep.hadPlayer=true;}
        // The break-in and grab run in gameplay *after* the window movie.
        // Each local script must retain its own ticking Neighbor until the next shot.
        if(movie)scriptUntil=std::max<int64_t>(scriptUntil,now+(h.film==windowScene?10500:1800));
        if(me && host && host->film)scriptUntil=std::max<int64_t>(scriptUntil,now+400);
        return movie || now<scriptUntil || (pending && barrier.arrived);
    }
};
}
