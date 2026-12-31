#pragma once
#include "engine.hpp"

namespace hn {
inline Obj bodySequence(const std::string& action){
    std::string clip="player_body_Anim_rig_"+action;
    std::string asset="/Game/Player/hands/"+clip+"."+clip;
    std::u16string path(asset.begin(),asset.end());
    return load(animClass(),nullptr,path.c_str(),nullptr,0,nullptr,true,nullptr);
}
// Resolve known animations locally. Neither mesh paths nor animation names
// are ever supplied by a network peer.
inline std::string gripFor(Obj item,Obj mesh){
    std::string n=objectName(item)+" "+objectName(mesh);
    for(char& c:n)if(c>='A' && c<='Z')c+='a'-'A';
    for(auto g:{"alarm_clock","armchair","watering_can","school_bench","flashlight","soft_toy","toolbox","trashbag",
                "apple","ball","banana","bell","book","boot","bread","bulb","camera","crowbar","dummy",
                "electromagnet","hanger","hat","jackhammer","kettle","key","lamp","milk","mop","mug","pan",
                "phone","picture","pills","plate","pot","rifle","slice","stone","stool","tomato","toster",
                "vase","wheel","wrench","box"})
        if(n.find(g)!=std::string::npos)return g;
    if(n.find("brick")!=std::string::npos)return "bricks";
    if(n.find("bottle")!=std::string::npos)return "bottle2";
    if(n.find("remote")!=std::string::npos)return "remote_TV";
    if(n.find("tv_")!=std::string::npos)return "TV";
    return "apple";
}
struct HandView {
    Weak prop;
    Name right=0,left=0;
    Key shown=0;
    int64_t retry=0;
    std::string grip="apple";
    void clear(){
        if(auto a=prop.get())destroy(a);
        prop={};shown=0;retry=0;
    }
    void bind(Obj m){
        makeName(&right,u"DEF-palm_02_R",1);makeName(&left,u"DEF-palm_02_L",1);
        if(boneIndex(m,right)<0)makeName(&right,u"DEF-hand_R",1);
        if(boneIndex(m,left)<0)makeName(&left,u"DEF-hand_L",1);
    }
    bool two()const{return grip=="box" || grip=="armchair" || grip=="ball" || grip=="stool" ||
        grip=="wheel" || grip=="toolbox" || grip=="TV" || grip=="school_bench";}
    void choose(Key id,Obj item,int64_t now){
        if(id!=shown){clear();shown=id;}
        if(!id || !item || prop.get() || now<retry)return;
        retry=now+1200;
        auto list=components(item,staticComponentClass());Obj source=nullptr,mesh=nullptr;
        float best=-1;
        for(int i=0;i<list.count;i++){
            Obj c=list.data[i];if(!c)continue;
            Obj geometry=field<Obj>(c,0x480);if(!geometry)continue;
            Vec v{},e{};float r=0;componentBounds(c,&v,&e,&r);
            if(r>best){best=r;source=c;mesh=geometry;}
        }
        grip=gripFor(item,mesh);
        if(!source || !mesh)return;
        Transform t{};
        Obj a=spawn(world,propActorClass(),&t,1,nullptr);
        if(!a || !(a=finish(a,&t)))return;
        auto c=component(a,staticComponentClass());if(!c){destroy(a);return;}
        mobility(c,2);collisions(a,false);staticMesh(c,mesh);simulate(c,false);
        for(int i=0;i<std::min(16,materialCount(source));i++)if(auto mat=material(source,i))assignMaterial(c,i,mat);
        Vec sc=worldScale(source);
        float k=best>49?49.f/best:1.f;
        if(!sane(sc,1000))sc={1,1,1};
        setScale(a,{sc.x*k,sc.y*k,sc.z*k});
        setHidden(c,false,1);setVisible(c,true,1);mainPass(c,true);
        prop.set(a);hidden(a,true);
        LOG("held %s mesh=%s grip=%s",objectName(item).c_str(),objectName(mesh).c_str(),grip.c_str());
    }
    void sync(Obj m,Pose feet,bool hide){
        auto a=prop.get();if(!a)return;
        Vec pos=bone(m,right,0);
        if(!sane(pos) || !close(pos,feet.pos,280) || pos.z<feet.pos.z+4){hidden(a,true);return;}
        if(two()){
            Vec other=bone(m,left,0);
            if(sane(other) && close(pos,other,145))pos={(pos.x+other.x)/2,(pos.y+other.y)/2,(pos.z+other.z)/2};
        }
        float yaw=feet.angle.yaw+90,rad=yaw*.0174532925f;
        pos.x+=std::cos(rad)*7;pos.y+=std::sin(rad)*7;pos.z+=two()?4:1;
        // Correct for off-centre pivots (keys, tools and furniture).
        place(a,{pos,{0,yaw,0}});
        Vec center{},ext{};bounds(a,false,&center,&ext,false);
        if(close(pos,center,120))place(a,{{2*pos.x-center.x,2*pos.y-center.y,2*pos.z-center.z},{0,yaw,0}});
        hidden(a,hide);
    }
};
struct Motion {
    bool first=true,wasAir=false;
    int64_t launch=0,land=0,take=0;
    uint8_t lastPick=0;
    Key previous=0;
    std::string clip;
    void play(Obj m,const Header& h,const HandView& hand,int64_t now){
        if(h.air && !wasAir)launch=now;
        if(!h.air && wasAir)land=now;
        if(!first && h.held && (lastPick!=h.pickupSeq || (!previous && h.held)))take=now;
        wasAir=h.air;previous=h.held;lastPick=h.pickupSeq;first=false;
        std::string action;bool loop=true;
        if(h.air){
            if(h.vz>10 && now-launch<190){action="jump_start";loop=false;}
            else action="jump_cycle";
        }else if(land && now-land<175){action="jump_finish";loop=false;}
        else if(h.held && take && now-take<440){
            if(now-take<175)action=hand.two()?"pick_start_two_hand":"pick_start";
            else if(hand.grip=="bricks")action="pick_finish_brick";
            else if(hand.grip=="alarm_clock")action="pick_finish_alarmclock";
            else if(hand.grip=="armchair")action="pick_finish_armchair_-_1";
            else action="pick_finish_"+hand.grip;
            loop=false;
        }else if(h.halfHeight<61)action=h.speed>18?"crouch_walking_forward":"crouch_idle";
        else if(h.speed>18)action=h.speed>345?"RunCasual":"Walking";
        else if(h.held)action="holding_"+hand.grip;
        else action="idle_player";
        if(action==clip)return;
        Obj seq=bodySequence(action);
        if(!seq && !loop)seq=bodySequence("pick_finish");
        if(!seq)seq=bodySequence("idle_player");
        if(seq)animate(m,seq,loop);
#ifdef HN_QA
        LOG("animation %s found=%d",action.c_str(),int(seq!=nullptr));
#endif
        clip=action;
    }
};
}
