#pragma once
#include "CoreMinimal.h"

namespace LightWarriorCampaign
{
inline constexpr int32 LevelCount = 3;
inline int32 IndexForMap(const FString& Map)
{
    if (Map.Contains(TEXT("AshenCauseway"))) return 1;
    if (Map.Contains(TEXT("CrownBastion"))) return 2;
    return 0;
}
inline const TCHAR* MapPath(int32 Index)
{
    static const TCHAR* Maps[] = {TEXT("/Game/LightWarrior/Maps/L_LightWarrior_Arena"), TEXT("/Game/LightWarrior/Maps/L_LightWarrior_AshenCauseway"), TEXT("/Game/LightWarrior/Maps/L_LightWarrior_CrownBastion")};
    return Maps[FMath::Clamp(Index, 0, LevelCount - 1)];
}
inline const TCHAR* Name(int32 Index)
{
    static const TCHAR* Names[] = {TEXT("SANCTUARY"), TEXT("ASHEN CAUSEWAY"), TEXT("CROWN BASTION")};
    return Names[FMath::Clamp(Index, 0, LevelCount - 1)];
}
inline FVector WellPosition(int32 Level, int32 Well)
{
    static const FVector Wells[3][3] = {
        {FVector(1450,0,0), FVector(-780,1320,0), FVector(-780,-1320,0)},
        {FVector(1800,-350,0), FVector(-1600,950,0), FVector(-1000,-1600,0)},
        {FVector(1850,850,0), FVector(-1750,950,0), FVector(0,-2000,0)}
    };
    return Wells[FMath::Clamp(Level,0,2)][FMath::Clamp(Well,0,2)];
}
inline float HealingAmount(int32 Tier) { return Tier <= 0 ? 25.0f : Tier == 1 ? 60.0f : 120.0f; }
}
