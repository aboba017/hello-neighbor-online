#pragma once
#include "skeleton.hpp"
#include <array>

namespace hn {
// Inventory items may consist of several static mesh components. Record the
// actual transforms after the game's hand animation and attachment logic.
inline void sampleHands(Obj human,Packet& out,Skeleton& playerRig){
    auto m=component(human,componentClass());if(!m || !root(human))return;
    auto body=worldTransform(m),base=worldTransform(root(human));
    // The remote actor represents an unscaled capsule. Bake the player's
    // actual child/adult scale and crouch offset into this relative mount.
    base.scale={1,1,1};
    auto mount=encode(relativeTo(&body,base));
    if(!mount.valid() || !sane(decode(mount).location,400))return;
    out.h.avatarBase=mount;
    playerRig.sample(m,out,false);
    if(!out.h.held || out.actorPose.empty())return;
    auto inv=inventory(human);auto item=inv?selectedItem(inv):nullptr;if(!item)return;
    auto comps=components(item,staticComponentClass());
    for(int i=0;i<comps.count && i<2048 && out.parts.size()<MaxParts;i++){
        auto c=comps.data[i];if(!c)continue;
        Obj geo=field<Obj>(c,0x480);if(!geo)continue;
        auto t=worldTransform(c);
        if(!close(t.location,body.location,480))continue;
        auto offset=encode(relativeTo(&t,body),i);
        if(offset.valid())out.parts.push_back({key(geo),offset});
    }
}
struct HandView {
    struct Part {Weak actor;Key mesh=0;uint16_t index=0;};
    std::array<Part,MaxParts> parts{};
    Key shown=0;
    void remove(Part& p){if(auto a=p.actor.get())destroy(a);p={};}
    void clear(){for(auto& p:parts)remove(p);shown=0;}
    void spawnPart(Part& p,Obj item,const Attachment& entry){
        // Resolve only within the actual local inventory class/instance.
        auto list=components(item,staticComponentClass());Obj source=nullptr,mesh=nullptr;
        for(int i=0;i<list.count;i++){
            auto c=list.data[i];if(!c)continue;
            Obj geo=field<Obj>(c,0x480);if(!geo || key(geo)!=entry.mesh)continue;
            source=c;mesh=geo;if(entry.offset.index==i)break;
        }
        if(!source || !mesh)return;
        Transform t{};
        Obj a=spawn(world,propActorClass(),&t,1,nullptr);
        if(!a || !(a=finish(a,&t)))return;
        auto c=component(a,staticComponentClass());if(!c){destroy(a);return;}
        mobility(c,2);collisions(a,false);staticMesh(c,mesh);simulate(c,false);
        for(int i=0;i<std::min(16,materialCount(source));i++)if(auto mat=material(source,i))assignMaterial(c,i,mat);
        setHidden(c,false,1);setVisible(c,true,1);mainPass(c,true);
        p.actor.set(a);p.mesh=entry.mesh;p.index=entry.offset.index;hidden(a,true);
        LOG("held %s mesh=%s native attachment=%d",objectName(item).c_str(),objectName(mesh).c_str(),p.index);
    }
    void sync(Obj m,Obj item,const Packet& frame,bool hide){
        if(shown!=frame.h.held){clear();shown=frame.h.held;}
        if(!shown)return;
        Transform body=worldTransform(m);
        for(size_t i=0;i<parts.size();i++){
            auto& p=parts[i];
            if(i>=frame.parts.size()){if(p.mesh)remove(p);continue;}
            const auto& entry=frame.parts[i];
            if(p.mesh!=entry.mesh || p.index!=entry.offset.index)remove(p);
            if(!p.actor.get() && item)spawnPart(p,item,entry);
            auto a=p.actor.get();if(!a)continue;
            Transform attachment=compose(decode(entry.offset),body);
            bool valid=close(attachment.location,body.location,500) && sane(attachment.scale,10);
            if(valid)transformActor(a,attachment,false,nullptr,1);
            hidden(a,hide || !valid);
        }
    }
};
// A streamed pose is preferred even during locomotion, pickup, crouch and
// jump. Use local sequences only while waiting for a compatible skeleton.
struct Motion {
    std::string clip;
    void play(Obj m,const Header& h){
        std::string action=h.air?"jump_cycle":h.halfHeight<61?(h.speed>18?"crouch_walking_forward":"crouch_idle"):
            h.speed>345?"RunCasual":h.speed>18?"Walking":"idle_player";
        if(action==clip)return;
        std::string name="player_body_Anim_rig_"+action;
        std::string asset="/Game/Player/hands/"+name+"."+name;
        std::u16string path(asset.begin(),asset.end());
        auto seq=load(animClass(),nullptr,path.c_str(),nullptr,0,nullptr,true,nullptr);
        if(seq)animate(m,seq,true);
        clip=action;
    }
};
}
