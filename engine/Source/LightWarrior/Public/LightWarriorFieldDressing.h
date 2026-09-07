#pragma once

#include "CoreMinimal.h"

class AThunderHammerTemple;
class UWorld;

// Runtime field dressing spawned in response to gameplay beats (temple unlock
// route, victory payoff). Static arena dressing is authored in
// /Game/LightWarrior/Maps/L_LightWarrior_Arena instead.
struct FLightWarriorFieldDressing
{
    static void SpawnVictoryFieldPayoff(UWorld* World, const FVector& Center);
    static void SpawnTempleUnlockRewards(UWorld* World, AThunderHammerTemple* Temple);
    static void SpawnLightShard(UWorld* World, const FVector& SpawnLocation, const TCHAR* LabelPrefix, int32 Index);
    static void SpawnBeaconLight(UWorld* World, const FVector& Location, const FLinearColor& Color, float Intensity, float Radius, const TCHAR* Label);
    static void SpawnRouteSegment(UWorld* World, const FVector& Start, const FVector& End, const FLinearColor& Color, const TCHAR* Label);
};
