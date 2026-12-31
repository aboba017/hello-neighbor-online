#pragma once
#include "wire.hpp"
namespace hn {
inline bool sameGate(const Rally& a,const Rally& b){
    return a.id && a.id==b.id && a.kind==b.kind && a.from==b.from && a.to==b.to;
}
inline int people(unsigned mask){return __builtin_popcount(mask&15u);}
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
            if(g.phase==Arrived || g.phase==Accepted)confirmed|=1<<i;
            if(g.phase==Accepted)acked|=1<<i;
        }
        route.members=confirmed&roster;
        if(route.phase==Release){
            if(released && ((acked==roster && now-sent>=450) || now-sent>=5000))reset();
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
