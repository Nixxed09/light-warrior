#include "LightWarriorNavBootstrapSubsystem.h"

#include "Engine/Level.h"
#include "Engine/World.h"
#include "NavigationSystem.h"
#include "NavMesh/RecastNavMesh.h"
#include "TimerManager.h"

namespace
{
// UNavigationSystemV1 keeps programmatic bounds registration protected; the
// map builder cannot author NavMeshBoundsVolume brushes, so promote access
// through a layout-identical accessor type (adds no members, non-virtual call).
struct FLightWarriorNavDataAccess : ANavigationData
{
    static void ForceDynamicGeneration(ANavigationData& Data)
    {
        static_cast<FLightWarriorNavDataAccess&>(Data).RuntimeGeneration = ERuntimeGenerationType::Dynamic;
    }
};

struct FLightWarriorNavBoundsAccess : UNavigationSystemV1
{
    static void AddBounds(UNavigationSystemV1& NavSys, const FNavigationBounds& Bounds)
    {
        static_cast<FLightWarriorNavBoundsAccess&>(NavSys).AddNavigationBounds(Bounds);
    }

    static void SpawnNavData(UNavigationSystemV1& NavSys, UWorld& World)
    {
        FLightWarriorNavBoundsAccess& Access = static_cast<FLightWarriorNavBoundsAccess&>(NavSys);

        // Config-file agent entries have proven unreliable at carrying the
        // NavDataClass; repair the agent list in code before spawning.
        if (Access.SupportedAgents.Num() == 0)
        {
            Access.SupportedAgents.Add(FNavDataConfig());
        }
        for (FNavDataConfig& Agent : Access.SupportedAgents)
        {
            if (Agent.GetNavDataClass<ANavigationData>() == nullptr)
            {
                Agent.SetNavDataClass(ARecastNavMesh::StaticClass());
            }
        }

        // Spawn the navmesh directly and force its config to match agent 0 so
        // the deferred registration's DoesSupportAgent check passes.
        ARecastNavMesh* NavData = World.SpawnActor<ARecastNavMesh>();
        if (NavData)
        {
            NavData->SetConfig(Access.SupportedAgents[0]);
            // Dynamic generation so runtime obstacles keep carving the mesh;
            // config-file overrides of this property have proven unreliable.
            FLightWarriorNavDataAccess::ForceDynamicGeneration(*NavData);
            Access.ProcessRegistrationCandidates();
        }
    }
};
}

bool ULightWarriorNavBootstrapSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void ULightWarriorNavBootstrapSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);

    if (!InWorld.IsGameWorld())
    {
        return;
    }

    UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(&InWorld);
    if (!NavSys)
    {
        UE_LOG(LogTemp, Warning, TEXT("LW_NAV_BOOTSTRAP failed=no_navigation_system"));
        return;
    }

    // Cover the playfield out past the boundary decor; invokers limit which
    // tiles actually generate inside these bounds.
    FNavigationBounds Bounds;
    Bounds.UniqueID = 0x4C574E42; // 'LWNB'
    Bounds.AreaBox = FBox(FVector(-4200.0, -4200.0, -500.0), FVector(4200.0, 4200.0, 800.0));
    Bounds.Level = InWorld.PersistentLevel;
    // Order matters: Build()/RebuildAll() would call GatherNavigationBounds,
    // which wipes programmatic bounds and refills only from volume actors.
    // Add the bounds, create the nav data, and let the invoker-driven dynamic
    // generator produce tiles from there.
    FLightWarriorNavBoundsAccess::AddBounds(*NavSys, Bounds);
    FLightWarriorNavBoundsAccess::SpawnNavData(*NavSys, InWorld);
    const ANavigationData* NavData = NavSys->GetDefaultNavDataInstance(FNavigationSystem::DontCreate);

    UE_LOG(
        LogTemp,
        Display,
        TEXT("LW_NAV_BOOTSTRAP bounds=1 box=8400x8400 navdata=%s agents=%d anywhere=%d"),
        NavData ? *NavData->GetName() : TEXT("null"),
        NavSys->GetSupportedAgents().Num(),
        NavSys->IsThereAnywhereToBuildNavigation() ? 1 : 0);

    // Delayed health probe: is there actually walkable navmesh under the arena?
    FTimerHandle ProbeHandle;
    InWorld.GetTimerManager().SetTimer(
        ProbeHandle,
        FTimerDelegate::CreateWeakLambda(this, [this]()
        {
            UWorld* World = GetWorld();
            UNavigationSystemV1* ProbeNavSys = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
            if (!ProbeNavSys)
            {
                return;
            }
            FNavLocation Projected;
            const bool bProjected = ProbeNavSys->ProjectPointToNavigation(FVector(-420.0, 0.0, 100.0), Projected, FVector(300.0, 300.0, 600.0));
            const ARecastNavMesh* Recast = Cast<ARecastNavMesh>(ProbeNavSys->GetDefaultNavDataInstance(FNavigationSystem::DontCreate));
            UE_LOG(
                LogTemp,
                Display,
                TEXT("LW_NAV_PROBE projected=%d tiles=%d building=%d runtime_mode=%d"),
                bProjected ? 1 : 0,
                Recast ? Recast->GetNavMeshTilesCount() : -1,
                ProbeNavSys->IsNavigationBuildInProgress() ? 1 : 0,
                Recast ? static_cast<int32>(Recast->GetRuntimeGenerationMode()) : -1);
        }),
        4.0f,
        false);
}
