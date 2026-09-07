#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LightWarriorNavBootstrapSubsystem.generated.h"

// Registers the arena's navigation bounds programmatically at run start.
// The map has no NavMeshBoundsVolume (brush volumes cannot be authored from
// the scripted map builder); combined with invoker-only generation this gives
// enemies a dynamic navmesh across the playfield.
UCLASS()
class LIGHTWARRIOR_API ULightWarriorNavBootstrapSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
};
