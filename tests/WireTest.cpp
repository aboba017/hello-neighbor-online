#include "../src/ue/rally.hpp"
#include <cassert>
#include <iostream>
#include <limits>
using namespace hn;
static void endTest(){
    Screening h,c;
    Packet host,one,two,three;
    const Packet* hp[4]={nullptr,&one,&two,&three};
    const Packet* cp[4]={&host,nullptr,&two,&three};
    h.start(144);c.start(144);
    host.h.level=one.h.level=1;host.h.film=144;
    assert(!h.update(host.h,hp,0,15,0));
    // Client skips first. Players 3 and 4 are on different scenes.
    assert(c.update(one.h,cp,1,15,20));
    two.h.screening=143;two.h.end=Finished;
    assert(!h.update(host.h,hp,0,15,50) && h.ready==2);
    host.h.film=0;host.h.level=2;
    assert(h.update(host.h,hp,0,15,60) && h.ready==3);
    two.h.screening=144;
    assert(h.update(host.h,hp,0,15,90) && h.ready==7);
    assert(!h.update(host.h,hp,0,7,110) && host.h.end==Continue);
    assert(!c.update(one.h,cp,1,7,130) && one.h.end==Confirmed);
    two.h.end=Confirmed;
    assert(!h.update(host.h,hp,0,7,350) && !h.id);
    Packet p;
    one.h.end=Continue;assert(!p.read(one.pack(),false));
    h.start(151);c.start(151);one.h.film=151;
    assert(h.update(host.h,hp,0,3,400));
    assert(!c.update(one.h,cp,1,3,410));
    assert(h.update(host.h,hp,0,3,420));
    one.h.film=0;
    assert(c.update(one.h,cp,1,3,430));
    assert(!h.update(host.h,hp,0,3,440));
    std::cout<<"RESULT PASS  skip by either side, late finish, travel, disconnect, stale clip\n";
}
static void poseTest(){
    Packet p,q;auto& h=p.h;
    h.level=1;h.player=h.neighbor=1;h.avatarRig=1;h.npcRig=2;
    Joint j{};j.q[3]=32767;h.avatarBase=j;
    h.held=h.items[0]=223;p.parts.push_back({20,j});
    h.faceCount=26;h.face[17]=5400;
    for(int i=0;i<MaxRig;i++){j.index=i;p.actorPose.push_back(j);p.npcPose.push_back(j);}
    p.steps.resize(MaxSteps,{40,1,Door,1});p.bodies.resize(MaxBodies,{60,{},{},{}});
    auto b=p.pack();
    assert(b.size()<=FrameLimit && q.read(b,true) && q.h.face[17]==5400 && q.parts.size()==1);
    p.actorPose.back().index=2;assert(!q.read(p.pack(),true));p.actorPose.back().index=MaxRig-1;
    p.npcPose.back().q[3]=1;assert(!q.read(p.pack(),true));
    Header remote{};remote.player=1;remote.pose.pos.x=110;
    assert(targetable(remote,{}) && inReach({},remote.pose.pos));
    remote.protectedPlayer=1;assert(!targetable(remote,{}));
    remote.protectedPlayer=0;remote.pose.pos.x=-570;assert(!targetable(remote,{}));
    assert(!inReach({},{70,0,180}) && !inReach({},{190,0,0}));
    Grab authority,receiver;
    authority.start(3,{},100);assert(authority.send(h,200));
    assert(!receiver.receive(h,1) && receiver.receive(h,3) && !receiver.receive(h,3));
    assert(!authority.send(h,2300));
    std::cout<<"RESULT PASS  poses, face, attachment, target and addressed catch\n";
}
static void storyTest(){
    Packet host,one,two,three;
    const Packet* peers[4]={nullptr,&one,&two,&three};
    Rally zone{381,{{450,20,10},{0,90,0}},Zone,1,0,Arrived};
    Barrier gate,client;
    one.h.gate=zone;
    gate.select(one.h.gate,10);
    gate.host(peers,15,20);
    assert(gate.route.members==2 && gate.route.phase==Gathering);
    client.follow(gate.message(true),35);
    client.arrived=true;two.h.gate=client.message(false);
    gate.arrived=true;gate.host(peers,15,40);
    assert(gate.route.members==7 && gate.route.phase==Gathering);
    three.h.gate=zone;three.h.gate.id++;
    gate.host(peers,15,50);assert(gate.route.phase==Gathering);
    // The fourth player leaves, so three participants can proceed.
    gate.host(peers,7,60);assert(gate.route.phase==Release);
    client.follow(gate.message(true),70);assert(client.route.phase==Release);
    gate.released=true;client.released=true;
    two.h.gate=client.message(false);
    gate.host(peers,7,550);assert(gate.route.id==381);
    one.h.gate.phase=Accepted;
    gate.host(peers,7,560);assert(!gate.route.id);
    client.follow({},570);assert(!client.route.id);
    for(auto kind:{Film,Passage}){
        zone.kind=kind; zone.to=(kind==Passage?2:0);
        gate.select(zone,600);gate.arrived=true;
        gate.host(peers,3,601);assert(gate.route.phase==Gathering);
        one.h.gate=zone;gate.host(peers,3,610);assert(gate.route.phase==Release);
        host.h.level=1;host.h.gate=gate.message(true);
        Packet q;assert(q.read(host.pack(),true) && !q.read(host.pack(),false));
        host.h.gate.spot.pos.x=std::numeric_limits<float>::infinity();
        assert(!q.read(host.pack(),true));
    }
    Capture c;
    Pose player={{20,40,120},{}},npc={{50,60,120},{}};
    assert(!c.correct(npc,player,true,false,120));
    npc.pos={5200,1900,100};
    assert(c.correct(npc,player,false,true,200) && npc.pos.x==50);
    player.pos={1200,1100,100};
    assert(c.correct(npc,player,false,false,900));
    assert(!c.correct(npc,player,false,false,2000));
    std::cout<<"RESULT PASS  cutscene / transition barrier, departure, stale arrival, release ack, catch return\n";
}
int main(){
    endTest();poseTest();
    storyTest();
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
    h.h.air=1;h.h.vz=530;h.h.held=98;h.h.heldType=121;h.h.pickupSeq=2;
    assert(p.read(h.pack(),false) && p.h.held==98 && p.h.air && p.h.vz==530 && p.h.pickupSeq==2);
    h.h.held=99;assert(!p.read(h.pack(),false));h.h.held=98;
    h.h.caught=1;assert(!p.read(h.pack(),false));h.h.caught=0;
    h.h.pose.pos.x=std::numeric_limits<float>::quiet_NaN();assert(!p.read(h.pack(),false));h.h.pose.pos.x=0;
    h.steps[0].value=6;assert(!p.read(h.pack(),true));h.steps[0].value=3;
    h.steps.resize(1400,h.steps[0]);h.bodies.resize(400,h.bodies[0]);
    b=h.pack();assert(b.size()<=49152 && p.read(b,true) && !p.read(b,false));
    auto v=smooth({{0,0,30},{0,170,0}},{{80,0,30},{0,-170,0}},.5f);
    assert(v.angle.yaw==180 && v.pos.x==40);
    std::cout<<"RESULT PASS  world snapshots, client validation, transforms, max frame "<<b.size()<<" bytes\n";
}
