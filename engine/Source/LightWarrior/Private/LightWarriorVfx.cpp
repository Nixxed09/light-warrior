#include "LightWarriorVfx.h"

#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

UNiagaraComponent* FLightWarriorVfx::SpawnAt(UWorld* World, const TCHAR* SystemPath, const FVector& Location, float Scale)
{
    if (!World)
    {
        return nullptr;
    }

    UNiagaraSystem* System = LoadObject<UNiagaraSystem>(nullptr, SystemPath);
    if (!System)
    {
        return nullptr;
    }

    return UNiagaraFunctionLibrary::SpawnSystemAtLocation(
        World,
        System,
        Location,
        FRotator::ZeroRotator,
        FVector(Scale),
        true /*bAutoDestroy*/,
        true /*bAutoActivate*/);
}

UNiagaraComponent* FLightWarriorVfx::SpawnAttached(USceneComponent* AttachTo, const TCHAR* SystemPath, float Scale)
{
    if (!AttachTo)
    {
        return nullptr;
    }

    UNiagaraSystem* System = LoadObject<UNiagaraSystem>(nullptr, SystemPath);
    if (!System)
    {
        return nullptr;
    }

    UNiagaraComponent* Component = UNiagaraFunctionLibrary::SpawnSystemAttached(
        System,
        AttachTo,
        NAME_None,
        FVector::ZeroVector,
        FRotator::ZeroRotator,
        EAttachLocation::SnapToTarget,
        false /*bAutoDestroy*/);
    if (Component)
    {
        Component->SetWorldScale3D(FVector(Scale));
    }
    return Component;
}
