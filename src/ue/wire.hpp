#pragma once
#include <stdint.h>
#include <cmath>
#include <cstring>
#include <vector>
#include <algorithm>

namespace hn {
using Bytes=std::vector<uint8_t>;
using Key=uint64_t;
struct Vec { float x,y,z; };
struct Rot { float pitch,yaw,roll; };
struct Pose { Vec pos; Rot angle; };
inline float sq(float x){return x*x;}
inline float d2(Vec a, Vec b){return sq(a.x-b.x)+sq(a.y-b.y)+sq(a.z-b.z);}
inline bool sane(Vec a,float bound=2000000){
    return std::fabs(a.x)<=bound && std::fabs(a.y)<=bound && std::fabs(a.z)<=bound;
}
inline bool sane(Pose t){return sane(t.pos) && sane(Vec{t.angle.pitch,t.angle.yaw,t.angle.roll},3600);}
inline bool close(Vec a,Vec b,float distance){return d2(a,b)<sq(distance);}
inline float swing(float a,float b){return std::remainder(b-a,360.f);}
inline Pose smooth(Pose p,Pose q,float factor){
    if(!close(p.pos,q.pos,350))return q;
    return {{p.pos.x+(q.pos.x-p.pos.x)*factor,p.pos.y+(q.pos.y-p.pos.y)*factor,p.pos.z+(q.pos.z-p.pos.z)*factor},
            {p.angle.pitch+swing(p.angle.pitch,q.angle.pitch)*factor,p.angle.yaw+swing(p.angle.yaw,q.angle.yaw)*factor,p.angle.roll+swing(p.angle.roll,q.angle.roll)*factor}};
}
enum Kind : uint8_t { Door=1, Glass, Lock, Board, Trap, Power };
constexpr uint32_t Magic=0x484e3408;
enum GateType:uint8_t {None=0, Zone=1, Film=2, Passage=3};
enum Phase:uint8_t {Idle=0, Gathering=1, Arrived=2, Release=3, Accepted=4};
enum FilmEnd:uint8_t {Off=0, Watching, Finished, Continue, Confirmed};
struct Rally {
    Key id=0;
    Pose spot{};
    uint8_t kind=0,from=0,to=0,phase=0,members=0,padding[3]{};
};
constexpr int levelCount=21;
constexpr int MaxSteps=1200, MaxBodies=370;
constexpr int FrameLimit=49152, MaxRig=430, MaxMorphs=48, MaxParts=6;
// Quantized component-space transforms. Only indices into a matching local
// skeleton are transmitted. No UE names, asset paths or pointers go on wire.
struct Joint {
    uint16_t index=0;
    int16_t q[4]{},p[3]{},s[3]{};
    bool valid()const{
        float n=0;
        for(auto v:q)n+=sq(v/32767.f);
        return index<2048 && n>.988f && n<1.012f;
    }
};
struct Attachment {Key mesh=0;Joint offset{};uint16_t reserved=0;};
struct Header {
    uint32_t magic=Magic,seq=0;
    uint8_t level=0, player=0, neighbor=0, behavior=0;
    float halfHeight=86;
    Pose pose{},npc{};
    Key items[4]{};
    uint16_t steps=0,bodies=0;
    float speed=0;
    Key held=0, film=0,heldType=0;
    float vz=0, seconds=0;
    uint8_t air=0, caught=0, pickupSeq=0, tutorial=0, opening=0, reserved[3]{};
    Rally gate{};
    Key screening=0;
    uint8_t end=0, readyMask=0, protectedPlayer=0, eyes=0, victim=0, faceCount=0;
    uint16_t catchId=0;
    Key avatarRig=0,npcRig=0;
    Joint avatarBase{};
    uint16_t actorBones=0,npcBones=0,parts=0;
    int16_t face[MaxMorphs]{};
};
struct Step {
    Key id;
    uint32_t event;
    Kind kind;
    uint8_t value;
    uint16_t reserved=0;
};
struct Body {
    Key id;
    Pose pose;
    Vec v,w;
};
static_assert(sizeof(Header)==344 && sizeof(Body)==56 && sizeof(Step)==16 &&
    sizeof(Joint)==22 && sizeof(Attachment)==32,"wire layout");
struct Packet {
    Header h{};
    std::vector<Step> steps;
    std::vector<Body> bodies;
    std::vector<Joint> actorPose,npcPose;
    std::vector<Attachment> parts;
    Bytes pack(){
        h.steps=std::min<int>(steps.size(),MaxSteps);
        h.actorBones=std::min<int>(actorPose.size(),MaxRig);
        h.npcBones=std::min<int>(npcPose.size(),MaxRig);
        h.parts=std::min<int>(parts.size(),MaxParts);
        size_t a=h.steps*sizeof(Step),p=h.actorBones*sizeof(Joint),q=h.npcBones*sizeof(Joint),r=h.parts*sizeof(Attachment);
        size_t used=sizeof(Header)+a+p+q+r;
        static_assert(sizeof(Header)+MaxSteps*sizeof(Step)+2*MaxRig*sizeof(Joint)+MaxParts*sizeof(Attachment)<FrameLimit);
        h.bodies=std::min<int>({int(bodies.size()),MaxBodies,int((FrameLimit-used)/sizeof(Body))});
        size_t b=h.bodies*sizeof(Body);
        Bytes buf(used+b);
        std::memcpy(buf.data(),&h,sizeof(Header));
        if(a)std::memcpy(buf.data()+sizeof(Header),steps.data(),a);
        if(b)std::memcpy(buf.data()+sizeof(Header)+a,bodies.data(),b);
        auto pos=buf.data()+sizeof(Header)+a+b;
        if(p)std::memcpy(pos,actorPose.data(),p);
        if(q)std::memcpy(pos+p,npcPose.data(),q);
        if(r)std::memcpy(pos+p+q,parts.data(),r);
        return buf;
    }
    bool read(const Bytes &buf,bool host){
        if(buf.size()<sizeof(Header) || buf.size()>FrameLimit)return false;
        std::memcpy(&h,buf.data(),sizeof(Header));
        const auto& g=h.gate;
        if(h.actorBones>MaxRig || h.npcBones>MaxRig || h.parts>MaxParts || h.faceCount>MaxMorphs ||
           h.protectedPlayer>1 || h.eyes>1 || h.victim>3 || bool(h.victim)!=bool(h.catchId) ||
           (h.actorBones && (!h.player || !h.avatarRig || !h.avatarBase.valid())) ||
           (h.parts && (!h.held || !h.actorBones)) || (h.npcBones && !h.npcRig) ||
           ((!host || !h.neighbor) && (h.npcBones || h.eyes || h.faceCount || h.victim)))return false;
        if(h.tutorial>1 || h.opening>1 || (h.opening && h.level!=1) ||
           h.end>Confirmed || bool(h.end)!=bool(h.screening) || h.readyMask>15 ||
           (!host && (h.end==Continue || h.readyMask)) || (host && h.end==Confirmed))return false;
        if(h.air>1 || h.caught>1 || !std::isfinite(h.vz) || std::fabs(h.vz)>50000 ||
           (h.held && (!h.player || std::find(h.items,h.items+4,h.held)==h.items+4)) ||
           (!h.held && h.heldType) || (!host && h.caught) ||
           !(h.seconds>=0 && h.seconds<=86400) || g.phase>Accepted || g.kind>Passage || !sane(g.spot) ||
           g.from>levelCount || g.to>levelCount || g.members>15 || (g.id==0)!=(g.kind==None) ||
           (g.id==0)!=(g.phase==Idle) || (g.id && !g.from) || (g.kind==Passage && (!g.to || g.from==g.to)) ||
           (g.kind!=Passage && g.to) || (!host && g.phase==Release) || (host && g.phase==Accepted))return false;
        if(h.magic!=Magic || h.level>levelCount || !h.level || h.player>1 || h.neighbor>1 ||
           !(h.halfHeight>0 && h.halfHeight<=500) || !(h.speed>=0 && h.speed<=10000) ||
           !sane(h.pose) || !sane(h.npc) || h.steps>(host?MaxSteps:32) || h.bodies>(host?MaxBodies:12) ||
           (!host && h.neighbor))return false;
        size_t a=h.steps*sizeof(Step),b=h.bodies*sizeof(Body);
        size_t p=h.actorBones*sizeof(Joint),q=h.npcBones*sizeof(Joint),r=h.parts*sizeof(Attachment);
        if(buf.size()!=sizeof(Header)+a+b+p+q+r)return false;
        steps.resize(h.steps);bodies.resize(h.bodies);
        if(a)std::memcpy(steps.data(),buf.data()+sizeof(Header),a);
        if(b)std::memcpy(bodies.data(),buf.data()+sizeof(Header)+a,b);
        actorPose.resize(h.actorBones);npcPose.resize(h.npcBones);parts.resize(h.parts);
        auto pos=buf.data()+sizeof(Header)+a+b;
        if(p)std::memcpy(actorPose.data(),pos,p);
        if(q)std::memcpy(npcPose.data(),pos+p,q);
        if(r)std::memcpy(parts.data(),pos+p+q,r);
        for(auto* list:{&actorPose,&npcPose}){
            int prev=-1;
            for(auto& j:*list){if(j.index<=prev || !j.valid())return false;prev=j.index;}
        }
        for(auto& v:parts)if(!v.mesh || !v.offset.valid() || v.reserved)return false;
        for(const auto &s:steps)if(!s.id || s.kind<Door || s.kind>Power || s.reserved!=0 ||
            (s.kind==Door && s.value>3) || (s.kind==Trap && s.value>5) ||
            ((s.kind==Lock || s.kind==Board || s.kind==Power) && s.value>1))return false;
        for(const auto &r:bodies)if(!r.id || !sane(r.pose) || !sane(r.v,50000) || !sane(r.w,2000))return false;
        return true;
    }
};
inline bool owns(const Header& h,Key id){
    return id && h.player && std::find(h.items,h.items+4,id)!=h.items+4;
}
inline bool permitted(const Header& peer,Vec target,Kind k){
    return peer.player && close(peer.pose.pos,target,k==Glass?2400.f:460.f);
}
}
