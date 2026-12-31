#include "../src/ue/wire.hpp"
#include <cassert>
#include <iostream>
#include <limits>
using namespace hn;
int main(){
    Packet h,p; h.h.level=2;h.h.player=1;h.h.pose.pos={0,0,70};
    h.h.neighbor=1;h.h.npc.pos={120,0,50};h.h.items[1]=98;
    h.steps={{101,1,Door,1},{21,2,Glass,0x03},{25,3,Board,1},{33,4,Lock,1},{17,6,Trap,2},{20,7,Power,0}};
    h.bodies.push_back({98,{{0,220,40},{0,15,0}},{50,0,0},{0,0,5}});
    auto b=h.pack();
    assert(p.read(b,true) && p.steps[0].value==1 && p.bodies[0].w.z==5 && p.h.npc.pos.x==120);
    assert(!p.read(b,false) && owns(h.h,98) && !owns(h.h,0));
    assert(permitted(h.h,{0,0,0},Door) && !permitted(h.h,{650,0,0},Door));
    for(size_t i=0;i<b.size();++i)assert(!p.read(Bytes(b.begin(),b.begin()+i),true));
    h.h.neighbor=0;assert(p.read(h.pack(),false));
    h.h.pose.pos.x=std::numeric_limits<float>::quiet_NaN();assert(!p.read(h.pack(),false));h.h.pose.pos.x=0;
    h.steps[0].value=6;assert(!p.read(h.pack(),true));h.steps[0].value=3;
    h.steps.resize(1400,h.steps[0]);h.bodies.resize(400,h.bodies[0]);
    b=h.pack();assert(b.size()<=49152 && p.read(b,true) && !p.read(b,false));
    auto v=smooth({{0,0,30},{0,170,0}},{{80,0,30},{0,-170,0}},.5f);
    assert(v.angle.yaw==180 && v.pos.x==40);
    std::cout<<"RESULT PASS  world snapshots, client validation, transforms, max frame "<<b.size()<<" bytes\n";
}
