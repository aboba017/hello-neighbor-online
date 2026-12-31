#pragma once
#include "wire.hpp"
#include <string>
#include <utility>

// Private ABI for Android arm64, Hello Neighbor 648, UE 4.27.2. tools/build.py
// checks the original files and the linker resolves these against the actual game.
namespace hn {
using Obj=void*;
using Name=uint64_t;
struct XY { float x,y; };
struct alignas(16) Transform {
    float quat[4]={0,0,0,1};
    // The Android build uses scalar FVector storage. Scale starts at byte
    // 28, followed by two padding words at the end of the aligned struct.
    Vec location{};
    Vec scale{1,1,1};float pad[2]{};
};
static_assert(offsetof(Transform,scale)==28);
extern void release(void*) asm("_ZN7FMemory4FreeEPv");
template<class T> struct Array {
    T* data=nullptr;
    int32_t count=0, capacity=0;
    Array()=default;
    Array(const Array&)=delete;
    ~Array(){if(data) release(data);}
};
using Str=Array<char16_t>;
struct Weak {
    int32_t index=0,serial=0;
    Obj get() const;
    void set(Obj);
};
struct alignas(16) Task {
    void (*call)(void*);
    void *reserved=nullptr,*heap=nullptr,*unused=nullptr;
    void **ops=nullptr;
    void *payload[3]{};
};
static_assert(sizeof(Task)==64 && offsetof(Task,ops)==32 && sizeof(Transform)==48,"arm64");
extern void asyncTask(int,Task*) asm("_Z9AsyncTaskN13ENamedThreads4TypeE15TUniqueFunctionIFvvEE");
extern bool graphRunning() asm("_ZN19FTaskGraphInterface9IsRunningEv");
extern uint32_t gameThread asm("GGameThreadId");
extern bool tidSet asm("GIsGameThreadIdInitialized");
extern bool running asm("GIsRunning");
extern bool exiting asm("GIsRequestingExit");
extern int32_t gc asm("GIsGarbageCollecting");
extern bool loading asm("GIsInitialLoad");
extern Obj world asm("GWorld");
extern bool gameWorld(Obj) asm("_ZNK6UWorld11IsGameWorldEv");
extern bool begun(Obj) asm("_ZNK6UWorld12HasBegunPlayEv");
extern bool initialized(Obj) asm("_ZNK6UWorld20AreActorsInitializedEv");
extern Str mapName(Obj,bool) asm("_ZN16UGameplayStatics19GetCurrentLevelNameEPK7UObjectb");
extern Obj instance(Obj) asm("_ZN16UGameplayStatics15GetGameInstanceEPK7UObject");
extern Obj mode(Obj) asm("_ZN16UGameplayStatics11GetGameModeEPK7UObject");
extern Obj controller(Obj,int) asm("_ZN16UGameplayStatics19GetPlayerControllerEPK7UObjecti");
extern Obj pawn(Obj,int) asm("_ZN16UGameplayStatics13GetPlayerPawnEPK7UObjecti");
extern void all(Obj,Obj,Array<Obj>*) asm("_ZN16UGameplayStatics19GetAllActorsOfClassEPK7UObject11TSubclassOfI6AActorER6TArrayIPS4_22TSizedDefaultAllocatorILi32EEE");
extern Obj one(Obj,Obj) asm("_ZN16UGameplayStatics15GetActorOfClassEPK7UObject11TSubclassOfI6AActorE");
extern void openLevel(Obj,Name,bool,Str*) asm("_ZN16UGameplayStatics9OpenLevelEPK7UObject5FNameb7FString");
extern bool unpause(Obj,bool) asm("_ZN16UGameplayStatics13SetGamePausedEPK7UObjectb");
extern void startMap(Obj,uint8_t) asm("_ZN26UHelloNeighborGameInstance11SetStartMapE9EStartMap");
extern Name getMap(Obj,uint8_t) asm("_ZNK26UHelloNeighborGameInstance12GetNameLevelE11TEnumAsByteI9EStartMapE");
extern void makeName(Name*,const char16_t*,int) asm("_ZN5FNameC1EPKDs9EFindName");
extern Str nameStr(const Name*) asm("_ZNK5FName8ToStringEv");
extern Str pathName(Obj) asm("_ZN20UKismetSystemLibrary11GetPathNameEPK7UObject");
extern Obj load(Obj,Obj,const char16_t*,const char16_t*,uint32_t,Obj,bool,Obj) asm("_Z16StaticLoadObjectP6UClassP7UObjectPKDsS4_jP11UPackageMapbPK24FLinkerInstancingContext");
extern Obj spawn(Obj,Obj,const Transform*,uint8_t,Obj) asm("_ZN16UGameplayStatics32BeginDeferredActorSpawnFromClassEPK7UObject11TSubclassOfI6AActorERK10FTransform34ESpawnActorCollisionHandlingMethodPS4_");
extern Obj finish(Obj,const Transform*) asm("_ZN16UGameplayStatics19FinishSpawningActorEP6AActorRK10FTransform");
extern bool project(Obj,Vec,XY*,bool) asm("_ZNK17APlayerController28ProjectWorldLocationToScreenE7FVectorR9FVector2Db");
extern void viewport(Obj,int*,int*) asm("_ZNK17APlayerController15GetViewportSizeERiS0_");
extern void weakSet(Weak*,Obj) asm("_ZN14FWeakObjectPtraSEPK7UObject");
extern Obj weakGet(const Weak*) asm("_ZNK14FWeakObjectPtr3GetEv");
extern void allWidgets(Obj,Array<Obj>*,Obj,bool) asm("_ZN23UWidgetBlueprintLibrary20GetAllWidgetsOfClassEP7UObjectR6TArrayIP11UUserWidget22TSizedDefaultAllocatorILi32EEE11TSubclassOfIS3_Eb");
extern bool visible(Obj) asm("_ZNK7UWidget9IsVisibleEv");
extern bool inViewport(Obj) asm("_ZNK11UUserWidget12IsInViewportEv");
extern Obj widgetClass() asm("_ZN11UUserWidget11StaticClassEv");
extern Obj meshActorClass() asm("_ZN18ASkeletalMeshActor11StaticClassEv");
extern Obj meshClass() asm("_ZN13USkeletalMesh11StaticClassEv");
extern Obj componentClass() asm("_ZN22USkeletalMeshComponent11StaticClassEv");
extern Obj animClass() asm("_ZN13UAnimSequence11StaticClassEv");
extern Obj component(Obj,Obj) asm("_ZNK6AActor19GetComponentByClassE11TSubclassOfI15UActorComponentE");
extern void setVisible(Obj,bool,uint8_t) asm("_ZN15USceneComponent13SetVisibilityEbNS_22EVisibilityPropagationE");
extern void setHidden(Obj,bool,uint8_t) asm("_ZN15USceneComponent15SetHiddenInGameEbNS_22EVisibilityPropagationE");
extern void setScale(Obj,Vec) asm("_ZN6AActor15SetActorScale3DE7FVector");
extern Vec getScale(Obj) asm("_ZNK6AActor15GetActorScale3DEv");
extern bool rendered(Obj,float) asm("_ZNK6AActor19WasRecentlyRenderedEf");
extern void bounds(Obj,bool,Vec*,Vec*,bool) asm("_ZNK6AActor14GetActorBoundsEbR7FVectorS1_b");
extern Vec bone(Obj,Name,int) asm("_ZNK21USkinnedMeshComponent15GetBoneLocationE5FNameN11EBoneSpaces4TypeE");
extern Obj camera(Obj,int) asm("_ZN16UGameplayStatics22GetPlayerCameraManagerEPK7UObjecti");
extern Vec cameraPos(Obj) asm("_ZNK20APlayerCameraManager17GetCameraLocationEv");
extern void mainPass(Obj,bool) asm("_ZN19UPrimitiveComponent19SetRenderInMainPassEb");
extern void setMesh(Obj,Obj,bool) asm("_ZN22USkeletalMeshComponent15SetSkeletalMeshEP13USkeletalMeshb");
extern void animate(Obj,Obj,bool) asm("_ZN22USkeletalMeshComponent13PlayAnimationEP15UAnimationAssetb");
extern void mobility(Obj,uint8_t) asm("_ZN15USceneComponent11SetMobilityEN18EComponentMobility4TypeE");
extern void destroy(Obj) asm("_ZN6AActor15K2_DestroyActorEv");
extern void collisions(Obj,bool) asm("_ZN6AActor23SetActorEnableCollisionEb");
extern void hidden(Obj,bool) asm("_ZN6AActor20SetActorHiddenInGameEb");
extern bool ticks(Obj) asm("_ZNK6AActor18IsActorTickEnabledEv");
extern void setTick(Obj,bool) asm("_ZN6AActor19SetActorTickEnabledEb");
extern Obj movement(Obj) asm("_ZNK10ACharacter20GetMovementComponentEv");
extern bool compTicks(Obj) asm("_ZNK15UActorComponent22IsComponentTickEnabledEv");
extern void setCompTick(Obj,bool) asm("_ZN15UActorComponent23SetComponentTickEnabledEb");
extern void capsule(Obj,float*,float*) asm("_ZNK10ACharacter26GetSimpleCollisionCylinderERfS0_");
extern Vec location(Obj) asm("_ZNK15USceneComponent23K2_GetComponentLocationEv");
extern Rot rotation(Obj) asm("_ZNK15USceneComponent23K2_GetComponentRotationEv");
extern Vec velocity(Obj) asm("_ZNK6AActor11GetVelocityEv");
extern bool relocate(Obj,Vec,Rot,bool,Obj,uint8_t) asm("_ZN6AActor27SetActorLocationAndRotationE7FVector8FRotatorbP10FHitResult13ETeleportType");
extern bool simulating(Obj,Name) asm("_ZNK19UPrimitiveComponent19IsSimulatingPhysicsE5FName");
extern void simulate(Obj,bool) asm("_ZN19UPrimitiveComponent18SetSimulatePhysicsEb");
extern Vec linear(Obj,Name) asm("_ZN19UPrimitiveComponent24GetPhysicsLinearVelocityE5FName");
extern Vec angular(Obj,Name) asm("_ZNK19UPrimitiveComponent34GetPhysicsAngularVelocityInRadiansE5FName");
extern void setLinear(Obj,Vec,bool,Name) asm("_ZN19UPrimitiveComponent24SetPhysicsLinearVelocityE7FVectorb5FName");
extern void setAngular(Obj,Vec,bool,Name) asm("_ZN19UPrimitiveComponent34SetPhysicsAngularVelocityInRadiansE7FVectorb5FName");
extern Obj gameClass() asm("_ZN26UHelloNeighborGameInstance11StaticClassEv");
extern Obj humanClass() asm("_ZN6AHuman11StaticClassEv");
extern Obj neighborClass() asm("_ZN9ANeighbor11StaticClassEv");
extern Obj doorClass() asm("_ZN5ADoor11StaticClassEv");
extern Obj glassClass() asm("_ZN7AWindow11StaticClassEv");
extern Obj lockClass() asm("_ZN5ALock11StaticClassEv");
extern Obj boardClass() asm("_ZN6ABoard11StaticClassEv");
extern Obj trapClass() asm("_ZN5ATrap11StaticClassEv");
extern Obj powerClass() asm("_ZN9AElectric11StaticClassEv");
extern Obj flatClass() asm("_ZN10AFlatActor11StaticClassEv");
extern Obj primitive(Obj) asm("_ZNK10AFlatActor21GetPrimitiveComponentEv");
extern Obj inventory(Obj) asm("_ZN6AHuman12GetInventoryEv");
extern Obj itemAt(Obj,int) asm("_ZNK10UInventory15GetObjectBySlotE6ESlots");
extern bool pickup(Obj) asm("_ZNK10AFlatActor8IsPickUpEv");
extern void doorState(Obj,uint8_t,Obj) asm("_ZN5ADoor17SetForceDoorStateE10EDoorStateP10ACharacter");
extern bool broken(Obj,int) asm("_ZNK7AWindow9IsCrashedE11EWindowPart");
extern void breakPane(Obj,int,bool,bool) asm("_ZN7AWindow10SetCrashedE11EWindowPartbb");
extern void unlock(Obj) asm("_ZN5ALock4OpenEv");
extern void freeBoard(Obj) asm("_ZN6ABoard9FreeBoardEv");
extern int trapState(Obj) asm("_ZNK5ATrap12GetTrapStateEv");
extern void setTrap(Obj,int) asm("_ZN5ATrap12SetTrapStateE10ETrapState");
extern bool powerBroken(Obj) asm("_ZNK9AElectric18IsBreakElectricityEv");
extern void breakPower(Obj,bool) asm("_ZN9AElectric16BreakElectricityEb");
extern void npcState(Obj,uint8_t) asm("_ZN9ANeighbor8SetStateE14ENeighborState");
extern Obj selectedItem(Obj) asm("_ZNK10UInventory16GetCurrentObjectEv");
extern bool airborne(Obj) asm("_ZNK27UCharacterMovementComponent9IsFallingEv");
extern Obj characterMovementClass() asm("_ZN27UCharacterMovementComponent11StaticClassEv");
extern bool died(Obj) asm("_ZN6AHuman6IsDiedEv");
extern int boneIndex(Obj,Name) asm("_ZNK21USkinnedMeshComponent12GetBoneIndexE5FName");
extern Obj propActorClass() asm("_ZN16AStaticMeshActor11StaticClassEv");
extern Obj staticComponentClass() asm("_ZN20UStaticMeshComponent11StaticClassEv");
extern bool staticMesh(Obj,Obj) asm("_ZN20UStaticMeshComponent13SetStaticMeshEP11UStaticMesh");
extern int materialCount(Obj) asm("_ZNK20UStaticMeshComponent15GetNumMaterialsEv");
extern Obj material(Obj,int) asm("_ZNK20UStaticMeshComponent11GetMaterialEi");
extern void setMaterial(Obj,int,Obj) asm("_ZN19UPrimitiveComponent11SetMaterialEiP18UMaterialInterface");
extern Vec worldScale(Obj) asm("_ZNK15USceneComponent20K2_GetComponentScaleEv");
extern Obj actorClass() asm("_ZN6AActor11StaticClassEv");
extern Obj boxClass() asm("_ZN13UBoxComponent11StaticClassEv");
extern Obj nativeTriggerClass() asm("_ZN16ACutSceneTrigger11StaticClassEv");
extern Array<Obj> components(Obj,Obj) asm("_ZNK6AActor23K2_GetComponentsByClassE11TSubclassOfI15UActorComponentE");
extern void componentBounds(Obj,Vec*,Vec*,float*) asm("_ZN20UKismetSystemLibrary18GetComponentBoundsEPK15USceneComponentR7FVectorS4_Rf");
extern void generate(Obj,bool) asm("_ZN19UPrimitiveComponent24SetGenerateOverlapEventsEb");
extern void refreshOverlaps(Obj,bool) asm("_ZN6AActor14UpdateOverlapsEb");
extern uint8_t collisionType(Obj) asm("_ZNK19UPrimitiveComponent22GetCollisionObjectTypeEv");
extern void assignMaterial(Obj,int,Obj) asm("_ZN14UMeshComponent11SetMaterialEiP18UMaterialInterface");
extern uint8_t collisionMode(Obj) asm("_ZNK19UPrimitiveComponent19GetCollisionEnabledEv");
extern uint8_t collisionReaction(Obj,int) asm("_ZNK19UPrimitiveComponent29GetCollisionResponseToChannelE17ECollisionChannel");
extern float closest(Obj,const Vec&,Vec*,Name) asm("_ZNK19UPrimitiveComponent26GetClosestPointOnCollisionERK7FVectorRS0_5FName");
extern Obj sequenceActorClass() asm("_ZN19ALevelSequenceActor11StaticClassEv");
extern Obj sequenceAsset(Obj) asm("_ZNK19ALevelSequenceActor11GetSequenceEv");
extern Obj sequencePlayer(Obj) asm("_ZNK19ALevelSequenceActor17GetSequencePlayerEv");
extern bool isPlaying(Obj) asm("_ZNK25UMovieSceneSequencePlayer9IsPlayingEv");
extern bool isPaused(Obj) asm("_ZNK25UMovieSceneSequencePlayer8IsPausedEv");
extern void playFilm(Obj) asm("_ZN25UMovieSceneSequencePlayer4PlayEv");
extern void holdFilm(Obj) asm("_ZN25UMovieSceneSequencePlayer5PauseEv");
extern void rateFilm(Obj,float) asm("_ZN25UMovieSceneSequencePlayer11SetPlayRateEf");
extern float rateOf(Obj) asm("_ZNK25UMovieSceneSequencePlayer11GetPlayRateEv");
struct QualifiedTime {int frame;float sub;int num,den;};
extern QualifiedTime timeOf(Obj) asm("_ZNK25UMovieSceneSequencePlayer14GetCurrentTimeEv");
extern bool gamePaused(Obj) asm("_ZN16UGameplayStatics12IsGamePausedEPK7UObject");
extern void ignoreMove(Obj,bool) asm("_ZN11AController18SetIgnoreMoveInputEb");
extern void ignoreLook(Obj,bool) asm("_ZN11AController18SetIgnoreLookInputEb");
extern void face(Obj,const Rot&) asm("_ZN11AController18SetControlRotationERK8FRotator");

inline void Weak::set(Obj p){if(p)weakSet(this,p);else index=serial=0;}
inline Obj Weak::get()const{return serial?weakGet(this):nullptr;}
template<class T> inline T field(Obj o,int off){
    T value;std::memcpy(&value,static_cast<char*>(o)+off,sizeof(value));return value;
}
inline Obj root(Obj actor){return actor?field<Obj>(actor,0x130):nullptr;}
inline bool isA(Obj o,Obj cls){
    if(!o || !cls)return false;
    Obj type=field<Obj>(o,0x10);
    if(!type)return false;
    int level=field<int>(cls,0x38);
    if(level<0 || level>128 || field<int>(type,0x38)<level)return false;
    auto chain=field<Obj*>(type,0x30);
    return chain && chain[level]==static_cast<char*>(cls)+0x30;
}
inline Pose poseOf(Obj actor){
    Obj r=root(actor);return r? Pose{location(r),rotation(r)}:Pose{};
}
inline void place(Obj actor,Pose p){if(root(actor) && sane(p))relocate(actor,p.pos,p.angle,false,nullptr,1);}
inline std::u16string text(const Str& s){
    if(!s.data || s.count<=1 || s.count>4096)return {};
    return std::u16string(s.data,s.count-1);
}
inline Key key(Obj actor){
    if(!actor)return 0;
    auto s=pathName(actor);if(!s.data || s.count<=1)return 0;
    Key k=14695981039346656037ULL;
    for(int i=0;i<s.count-1;i++){k^=s.data[i];k*=1099511628211ULL;}
    return k;
}
inline std::string objectName(Obj o){
    if(!o)return {};
    auto n=field<Name>(o,0x18);
    auto u=text(nameStr(&n));return std::string(u.begin(),u.end());
}
}
