#pragma once
#include "engine.hpp"
namespace hn {
extern Array<Transform> localBones(Obj) asm("_ZN22USkeletalMeshComponent22GetBoneSpaceTransformsEv");
extern int boneCount(Obj) asm("_ZNK21USkinnedMeshComponent11GetNumBonesEv");
extern Name boneName(Obj,int) asm("_ZNK21USkinnedMeshComponent11GetBoneNameEi");
extern Array<Name> morphNames(Obj) asm("_ZNK13USkeletalMesh25K2_GetAllMorphTargetNamesEv");
extern Obj animInstance(Obj) asm("_ZNK22USkeletalMeshComponent15GetAnimInstanceEv");
extern float curveValue(Obj,Name) asm("_ZNK13UAnimInstance13GetCurveValueE5FName");
extern float morphValue(Obj,Name) asm("_ZNK22USkeletalMeshComponent14GetMorphTargetE5FName");
extern void setMorph(Obj,Name,float,bool) asm("_ZN22USkeletalMeshComponent14SetMorphTargetE5FNamefb");
extern void refreshMorph(Obj) asm("_ZN22USkeletalMeshComponent19RefreshMorphTargetsEv");
extern void overrideMorph(Obj) asm("_ZN22USkeletalMeshComponent31UpdateMorphTargetOverrideCurvesEv");
extern void refreshRender(Obj) asm("_ZN15UActorComponent26MarkRenderDynamicDataDirtyEv");
extern void finishBones(Obj) asm("_ZN21USkinnedMeshComponent21FinalizeBoneTransformEv");
extern void refreshAttachments(Obj,int,uint8_t) asm("_ZN15USceneComponent21UpdateChildTransformsE21EUpdateTransformFlags13ETeleportType");
extern Transform worldTransform(Obj) asm("_ZNK15USceneComponent22K2_GetComponentToWorldEv");
extern Transform socketTransform(Obj,Name,int) asm("_ZNK21USkinnedMeshComponent18GetSocketTransformE5FName23ERelativeTransformSpace");
extern bool eyesOpen(Obj) asm("_ZN9ANeighbor12IsEyesOpenedEv");
extern void setEyes(Obj,bool) asm("_ZN9ANeighbor11SetEyesOpenEb");
extern void swingDoor(Obj,uint8_t,Obj,float) asm("_ZN5ADoor12SetDoorStateE10EDoorStateP10ACharacterf");
inline Obj skeletalAsset(Obj m){return m?field<Obj>(m,0x478):nullptr;}
struct BoneBuffer {Transform* data;int count,capacity;};
inline BoneBuffer currentPose(Obj m){
    int i=field<int>(m,0x4ec);
    return i==0 || i==1 ? field<BoneBuffer>(m,0x4a8+16*i):BoneBuffer{};
}
extern Transform relativeTo(const Transform*,const Transform&) asm("_ZNK10FTransform20GetRelativeTransformERKS_");
extern Transform compose(const Transform&,const Transform&) asm("_ZN18UKismetMathLibrary17ComposeTransformsERK10FTransformS2_");
extern bool transformActor(Obj,const Transform&,bool,Obj,uint8_t) asm("_ZN6AActor17SetActorTransformERK10FTransformbP10FHitResult13ETeleportType");
inline int16_t quant(float v,float factor){
    return std::isfinite(v)?int16_t(std::round(std::clamp(v*factor,-32767.f,32767.f))):0;
}
inline Joint encode(const Transform& t,int index=0){
    Joint j;j.index=index;
    for(int k=0;k<4;k++)j.q[k]=quant(t.quat[k],32767);
    j.p[0]=quant(t.location.x,32);j.p[1]=quant(t.location.y,32);j.p[2]=quant(t.location.z,32);
    j.s[0]=quant(t.scale.x,4096);j.s[1]=quant(t.scale.y,4096);j.s[2]=quant(t.scale.z,4096);
    return j;
}
inline Transform decode(const Joint& j){
    Transform t{};float n=0;
    for(int k=0;k<4;k++)n+=sq(float(j.q[k]));
    float inv=1/std::sqrt(std::max(n,1.f));
    for(int k=0;k<4;k++)t.quat[k]=j.q[k]*inv;
    t.location={j.p[0]/32.f,j.p[1]/32.f,j.p[2]/32.f};
    t.scale={j.s[0]/4096.f,j.s[1]/4096.f,j.s[2]/4096.f};
    return t;
}
// Only skinning bones and facial controls need to be sent. Blender rig
// constraints, IK targets and end markers never drive the rendered copy.
struct Skeleton {
    Weak mesh,asset;
    Key id=0;
    int count=0;
    bool stopped=false,wasTicking=false,forced=false;
    uint8_t visibility=0;
    std::vector<uint16_t> indices;
    std::vector<Name> morphs;
    void releasePose(){
        if(auto m=mesh.get()){
            if(stopped){
                for(Name name:morphs)setMorph(m,name,0,true);
                if(!morphs.empty())refreshMorph(m);
                if(wasTicking)setCompTick(m,true);
            }
            if(forced)*reinterpret_cast<uint8_t*>(static_cast<char*>(m)+0x5fc)=visibility;
        }
        forced=stopped=false;
    }
    bool bind(Obj m){
        Obj a=skeletalAsset(m);
        if(!a || !isA(a,meshClass()))return false;
        if(mesh.get()==m && asset.get()==a)return id!=0;
        releasePose();mesh.set(m);asset.set(a);indices.clear();morphs.clear();
        id=0;count=boneCount(m);
        if(count<12 || count>2048)return false;
        for(int i=0;i<count;i++){
            Name nm=boneName(m,i);auto s=text(nameStr(&nm));std::string name(s.begin(),s.end());
            if(name.find("_end")!=std::string::npos || name.find("MCH-")==0 || name.find("ORG-")==0)continue;
            indices.push_back(i);
        }
        if(indices.size()<12 || indices.size()>MaxRig)return false;
        auto list=morphNames(a);
        for(int i=0;i<std::min(list.count,MaxMorphs);i++)morphs.push_back(list.data[i]);
        id=key(a);
        LOG("rig %s skin=%zu/%d shapes=%zu",objectName(a).c_str(),indices.size(),count,morphs.size());
        return id!=0;
    }
    void sample(Obj m,Packet& out,bool npc){
        if(!bind(m))return;
        if(!forced){
            // UE4 VisibilityBasedAnimTickOption. The host can look away while
            // another player still sees the Neighbor in the same room.
            auto& option=*reinterpret_cast<uint8_t*>(static_cast<char*>(m)+0x5fc);
            visibility=option;if(option<=3){option=0;forced=true;}
        }
        auto b=currentPose(m);if(!b.data || b.count!=count)return;
        auto& dst=npc?out.npcPose:out.actorPose;
        dst.reserve(indices.size());
        for(int i:indices){
            auto j=encode(b.data[i],i);
            if(!j.valid()){dst.clear();return;}
            dst.push_back(j);
        }
        if(!npc){out.h.avatarRig=id;return;}
        out.h.npcRig=id;
        auto anim=animInstance(m);
        out.h.faceCount=morphs.size();
        int renderedCount=field<int>(m,0x598);
        auto weights=field<float*>(m,0x590);
        for(size_t i=0;i<morphs.size();i++){
            auto n=morphs[i];
            float v=morphValue(m,n);
            if(anim && std::fabs(v)<.0001f)v=curveValue(anim,n);
            if(weights && renderedCount==int(morphs.size()) && std::isfinite(weights[i]))v=weights[i];
            out.h.face[i]=quant(v,8192);
        }
    }
    bool apply(Obj m,Key rig,const std::vector<Joint>& pose,const Header* npc=nullptr){
        if(!rig || pose.empty() || !bind(m) || rig!=id || pose.size()!=indices.size())return false;
        for(size_t k=0;k<pose.size();k++)if(indices[k]!=pose[k].index)return false;
        if(!stopped){
            wasTicking=compTicks(m);
            if(wasTicking)setCompTick(m,false);
            // Join any outstanding parallel animation evaluation before taking
            // over the game-thread copy of the component's render pose.
            auto sync=localBones(m);(void)sync;
            stopped=true;
        }
        auto b=currentPose(m);if(!b.data || b.count!=count)return false;
        // Android's GPU skinning caches the matrices by the engine's pose
        // revision. Editing the readable array directly left it unchanged.
        int write=field<int>(m,0x4e8);
        if(write!=0 && write!=1)return false;
        auto edit=field<BoneBuffer>(m,0x4a8+16*write);
        if(!edit.data || edit.count!=count || edit.capacity<edit.count)return false;
        if(edit.data!=b.data)std::memcpy(edit.data,b.data,count*sizeof(Transform));
        for(const auto& j:pose)edit.data[j.index]=decode(j);
        // bNeedToFlipSpaceBaseBuffers is bit 23 of the flags at 0x5fe.
        // FinalizeBoneTransform swaps the buffers and advances revision.
        *reinterpret_cast<uint8_t*>(static_cast<char*>(m)+0x600)|=0x80;
        finishBones(m);
        refreshAttachments(m,0,0);
        if(npc && !morphs.empty() && morphs.size()==npc->faceCount){
            for(size_t i=0;i<morphs.size();i++)setMorph(m,morphs[i],npc->face[i]/8192.f,false);
            refreshMorph(m);overrideMorph(m);
        }
        refreshRender(m);
        return true;
    }
};
}
