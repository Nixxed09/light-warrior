#pragma once

#include "CoreMinimal.h"

class UNiagaraComponent;
class USceneComponent;

// Thin spawn helpers for the game's Niagara systems. Call sites treat a null
// return as "asset missing" and can fall back to the legacy scaled-mesh pulse.
struct FLightWarriorVfx
{
    static UNiagaraComponent* SpawnAt(UWorld* World, const TCHAR* SystemPath, const FVector& Location, float Scale = 1.0f);
    static UNiagaraComponent* SpawnAttached(USceneComponent* AttachTo, const TCHAR* SystemPath, float Scale = 1.0f);
};
