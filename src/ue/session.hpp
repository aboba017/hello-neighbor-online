#pragma once
#include "engine.hpp"

namespace hn {
extern Obj saveClass() asm("_ZN11USaveSystem11StaticClassEv");
extern Obj createObject(Obj,Obj) asm("_ZN16UGameplayStatics11SpawnObjectE11TSubclassOfI7UObjectEPS1_");
extern void retain(Obj,Obj) asm("_ZN13UGameInstance24RegisterReferencedObjectEP7UObject");
extern void dropReference(Obj,Obj) asm("_ZN13UGameInstance26UnregisterReferencedObjectEP7UObject");
extern void initSession(Obj,Obj) asm("_ZN11USaveSystem4InitEP26UHelloNeighborGameInstance");
extern Str formatString(const char16_t*,...) asm("_ZN7FString10PrintfImplEPKDsz");

// Act I's normal restart removes the active save. A lobby instead owns a
// separate set of runtime slots. Never clear or rename the user's slots.
struct Session {
    Weak instanceRef,original,temporary;
    void finish(){
        auto gi=instanceRef.get(),before=original.get(),session=temporary.get();
        if(gi && before && session){
            if(field<Obj>(gi,0x528)==session)std::memcpy(static_cast<char*>(gi)+0x528,&before,sizeof(before));
            dropReference(gi,before);dropReference(gi,session);
        }
        *this={};
    }
    bool start(){
        finish();
        auto gi=instance(world);if(!isA(gi,gameClass()))return false;
        auto before=field<Obj>(gi,0x528);
        if(!isA(before,saveClass()) || field<Obj>(before,0x40)!=gi)return false;
        auto session=createObject(saveClass(),gi);
        if(!session || !isA(session,saveClass()))return false;
        initSession(session,gi);
        // FSlotData[3], 80 bytes each, with a UE-owned FString first.
        for(int i=0;i<3;i++){
            int off=0x50+0x50*i;
            auto label=formatString(u"HN_LAN_Act1_%d",i);
            if(!label.data || label.count<2)return false;
            auto prev=field<char16_t*>(session,off);
            std::memcpy(static_cast<char*>(session)+off,&label,sizeof(Str));
            label.data=nullptr;
            if(prev)release(prev);
        }
        retain(gi,before);retain(gi,session);
        instanceRef.set(gi);original.set(before);temporary.set(session);
        std::memcpy(static_cast<char*>(gi)+0x528,&session,sizeof(session));
        return true;
    }
};
}
