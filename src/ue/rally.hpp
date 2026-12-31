#pragma once
#include "wire.hpp"
namespace hn {
inline bool sameGate(const Rally& a,const Rally& b){
    return a.id && a.id==b.id && a.kind==b.kind && a.from==b.from && a.to==b.to;
}
inline int people(unsigned mask){return __builtin_popcount(mask&15u);}
inline unsigned lessonMask(const Packet* peers[],unsigned roster,int me,bool local,unsigned last=0){
    // Missing samples are not dismissals. A peer can be paused while its
    // connection and seat in the lobby are still active.
    unsigned mask=0;
    for(int i=0;i<4;i++){
        bool shown=i==me ? local : peers[i] ? peers[i]->h.tutorial!=0 : (last & (1u<<i))!=0;
        if(shown)mask|=1u<<i;
    }
    return mask&roster;
}
// The host advertises the same decision until all remaining peers have seen
// it. Readiness is latched locally; a slow frame never counts as a departure.
struct Barrier {
    Rally route{};
    bool arrived=false,released=false;
    int64_t sent=0,opened=0;
    uint32_t ticket=0;
    void reset(){route={};arrived=released=false;sent=opened=0;}
    void select(Rally request,int64_t now){
        reset();route=request;route.phase=Gathering;route.members=0;opened=now;
        ticket=ticket%16000000+1;
    }
    void follow(const Rally& order,int64_t now){
        if(!order.id){if(released)reset();return;}
        if(!sameGate(order,route))select(order,now);
        route.spot=order.spot;route.members=order.members;
        if(order.phase==Release)route.phase=Release;
    }
    void host(const Packet* peers[],int roster,int64_t now){
        if(!route.id)return;
        int confirmed=arrived?1:0,acked=released?1:0;
        for(int i=1;i<4;i++)if((roster&(1<<i)) && peers[i]){
            const Rally& g=peers[i]->h.gate;
            if(!sameGate(g,route))continue;
            bool running=route.kind!=Film || peers[i]->h.film==route.id;
            if(running && g.phase==Arrived)confirmed|=1<<i;
            if(route.phase==Release && g.phase==Accepted){
                confirmed|=1<<i;acked|=1<<i;
            }
        }
        route.members=confirmed&roster;
        if(route.phase==Release){
            if(released && acked==roster && now-sent>=100)reset();
        }else if(confirmed==roster){
            route.phase=Release;sent=now;
        }
    }
    Rally message(bool host)const{
        Rally out=route;
        if(out.id && !host)out.phase=released?Accepted:arrived?Arrived:Gathering;
        return out;
    }
};
// A native skip can end a sequence in a single frame, even when it also
// changes worlds. Keep this latch in Episode, outside the per-map Scene.
struct Screening {
    Key id=0;
    bool done=false,released=false;
    unsigned ready=0;
    int64_t sent=0,missing=0;
    void start(Key movie){*this={};id=movie;}
    bool update(Header& self,const Packet* peers[],int me,unsigned roster,int64_t now){
        if(!id)return false;
        // The player reference can disappear briefly during a camera handoff.
        // Wait for a stable end, but block input from the first missing frame.
        if(!done && self.film==id)missing=0;
        if(!done && self.film!=id){
            if(!missing)missing=now;
            if(now-missing>=140 || self.film)done=true;
        }
        unsigned mine=1u<<me;
        if(!me){
            if(done)ready|=1;
            unsigned ack=1;
            for(int i=1;i<4;i++)if(peers[i] && (roster&(1u<<i))){
                const Header& h=peers[i]->h;
                if(h.screening!=id)continue;
                if(h.end==Finished || h.end==Confirmed)ready|=1u<<i;
                if(h.end==Confirmed)ack|=1u<<i;
            }
            ready&=roster;
            if(released && ack==roster && now-sent>=200){
                *this={};return false;
            }
            if(!released && done && ready==roster){released=true;sent=now;}
            self.readyMask=ready;
        }else if(peers[0]){
            const Header& host=peers[0]->h;
            if(host.screening==id){
                ready=(host.readyMask | (done?mine:0u))&roster;
                if(host.end==Continue && done)released=true;
            }else if(released){*this={};return false;}
        }
        self.screening=id;
        self.end=released?(me?Confirmed:Continue):done?Finished:Watching;
        return (done || missing) && !released;
    }
};
inline bool targetable(const Header& h,Pose npc,bool tracking=false){
    if(!h.player || h.protectedPlayer || h.film || h.end==Finished || h.gate.phase==Arrived || h.tutorial || h.opening)return false;
    Vec p=h.pose.pos;
    float d=d2(npc.pos,p);
    if(d>sq(tracking?1800:1500) || std::fabs(p.z-npc.pos.z)>340)return false;
    float yaw=npc.angle.yaw*.01745329252f;
    float forward=(p.x-npc.pos.x)*std::cos(yaw)+(p.y-npc.pos.y)*std::sin(yaw);
    // A close intruder, running feet or a tracked player can draw attention
    // behind him too. The world trace is always required before a catch.
    return tracking || d<sq(350) || (d<sq(760) && h.speed>170) || forward>std::sqrt(d)*.22f;
}
inline bool inReach(Vec npc,Vec player){
    return sq(npc.x-player.x)+sq(npc.y-player.y)<sq(166) && std::fabs(npc.z-player.z)<114;
}
struct Grab {
    uint16_t serial=0,handled=0;
    int victim=0;
    int64_t until=0,cooldown[4]{};
    Pose spot{};
    void start(int slot,Pose pose,int64_t now){
        if(!++serial)++serial;
        victim=slot;spot=pose;until=now+1950;cooldown[slot]=now+7400;
    }
    bool send(Header& h,int64_t now){
        if(!victim || now>=until)return false;
        h.victim=victim;h.catchId=serial;h.npc=spot;h.caught=1;return true;
    }
    bool receive(const Header& h,int me){
        if(!me || h.victim!=me || !h.catchId || h.catchId==handled)return false;
        handled=h.catchId;return true;
    }
};
struct Capture {
    Pose point{};
    bool inProgress=false,resetIntercepted=false,previous=false,wasNear=false;
    int64_t until=0;
    bool correct(Pose& p,Pose player,bool grabbed,bool dead,int64_t now){
        const bool near=close(p.pos,player.pos,325);
        if(!inProgress && ((grabbed && !previous) || (dead && (near || wasNear)))){
            if(!wasNear || near)point=p;
            inProgress=true;resetIntercepted=false;until=now+12000;
        }
        previous=grabbed;
        if(!inProgress){wasNear=near;if(near)point=p;return false;}
        if(now>until){*this={};return false;}
        if(!resetIntercepted && close(point.pos,p.pos,200) && !dead && grabbed)point=p;
        if(!resetIntercepted && !close(p.pos,point.pos,280)){
            resetIntercepted=true;until=std::max<int64_t>(until,now+1050);
        }
        if(resetIntercepted)p=point;
        if(!dead && !grabbed)until=std::min<int64_t>(until,now+(resetIntercepted?1050:2600));
        return resetIntercepted;
    }
};
}
