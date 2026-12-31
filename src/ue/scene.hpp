#pragma once
#include "engine.hpp"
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
    int clip=-1;
    float scale=1;
    Name head=0;
    Pose last{};
    void erase(){
        if(auto p=actor.get())destroy(p);
        *this={};
    }
    bool show(const Header& h){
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
            actor.set(a);clip=-1;last=p;
            auto m=component(a,componentClass());
            if(!m){erase();return false;}
            mobility(m,2);collisions(a,false);setMesh(m,model,true);
            setScale(a,{scale,scale,scale});setHidden(m,false,1);setVisible(m,true,1);
            mainPass(m,true);hidden(a,false);setCompTick(m,true);
            makeName(&head,u"DEF-head",1);
        }
        int anim=h.halfHeight<61?(h.speed>18?4:3):h.speed>345?2:h.speed>18?1:0;
        if(anim!=clip){
            static const char16_t* clips[]={
                u"/Game/Player/hands/player_body_Anim_rig_idle_player.player_body_Anim_rig_idle_player",
                u"/Game/Player/hands/player_body_Anim_rig_Walking.player_body_Anim_rig_Walking",
                u"/Game/Player/hands/player_body_Anim_rig_RunCasual.player_body_Anim_rig_RunCasual",
                u"/Game/Player/hands/player_body_Anim_rig_crouch_idle.player_body_Anim_rig_crouch_idle",
                u"/Game/Player/hands/player_body_Anim_rig_crouch_walking_forward.player_body_Anim_rig_crouch_walking_forward"};
            Obj seq=load(animClass(),nullptr,clips[anim],nullptr,0,nullptr,true,nullptr);
            Obj m=component(a,componentClass());if(m && seq)animate(m,seq,true);
            clip=anim;
        }
        last=smooth(last,p,.65f);place(a,last);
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
    bool paused=false,actorOn=false,motionOn=false;
    void restore(){
        Obj a=ref.get();
        if(a && paused){
            if(actorOn)setTick(a,true);
            if(auto m=movement(a);m && motionOn)setCompTick(m,true);
        }
        paused=false;
    }
    void update(Obj npc,Header& out,const Header* authority,bool host){
        if(ref.get()!=npc){restore();ref.set(npc);}
        if(!npc || !root(npc))return;
        if(host){
            out.npc=poseOf(npc);
            if(sane(out.npc)){
                out.neighbor=1;out.behavior=field<uint8_t>(npc,0x750);
            }else out.npc={};
        }else if(authority && authority->neighbor){
            if(!paused){
                actorOn=ticks(npc);setTick(npc,false);
                if(auto m=movement(npc)){motionOn=compTicks(m);setCompTick(m,false);}
                paused=true;
            }
            place(npc,smooth(poseOf(npc),authority->npc,.8f));
            if(authority->behavior<16 && field<uint8_t>(npc,0x750)!=authority->behavior)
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
    Neighbor neighbor;
    Weak npc;
    uint32_t serial=0;
    int tick=0;
    void detach(){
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
            Key id=key(a);if(!id)continue;
            if(k){
                auto& p=props[id];
                if(p.ref.get()!=a){p={};p.ref.set(a);p.kind=k;}
            }
            if(physical){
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
        if(auto inv=inventory(player))for(int i=0;i<4;i++)h.items[i]=key(itemAt(inv,i));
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
    Bytes update(int level,int me,const Packet* peers[],float hud[24]){
        Packet out;out.h.level=level;out.h.seq=++tick;
        if(tick==1 || tick==8 || tick%60==0)scan();
        auto pc=controller(world,0);
        auto player=pawn(world,0);
        readPlayer(out.h,player);
        int width=0,height=0;if(pc)viewport(pc,&width,&height);
        for(int i=0;i<4;i++){
            if(i==me)continue;
            if(!peers[i] || !peers[i]->h.player){models[i].erase();continue;}
            auto& h=peers[i]->h;
            if(models[i].show(h)){
                bool overlap=out.h.player && close(out.h.pose.pos,h.pose.pos,45);
                if(auto actor=models[i].actor.get())hidden(actor,overlap);
                if(overlap)continue;
                models[i].label(pc,width,height,hud+8+2*i,h,tick%100==20);
                hud[4]++;
            }
        }
        if(!npc.get() && tick%12==1)npc.set(one(world,neighborClass()));
        neighbor.update(npc.get(),out.h,peers[0]?&peers[0]->h:nullptr,me==0);
        interact(out,peers,me);physics(out,peers,me);
        hud[2]=out.h.player;hud[3]=npc.get()?1:0;
        hud[5]=props.size();hud[6]=rigid.size();hud[7]=out.bodies.size();
        hud[16]=out.steps.size();hud[17]=neighbor.paused?1:0;
        if(tick%100==20){
            Vec my=out.h.pose.pos;auto cam=camera(world,0);Vec eye=cam?cameraPos(cam):Vec{};
            Vec n=npc.get()?poseOf(npc.get()).pos:Vec{};
            LOG("local %.0f/%.0f/%.0f eyes %.0f/%.0f/%.0f half=%.0f speed=%.0f npc %.0f/%.0f/%.0f synced=%d",
                my.x,my.y,my.z,eye.x,eye.y,eye.z,out.h.halfHeight,out.h.speed,n.x,n.y,n.z,(int)neighbor.paused);
        }
        return out.pack();
    }
};
}
