#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "LightWarriorSaveGame.generated.h"

// Persistent progression snapshot written at the end of every run.
UCLASS()
class LIGHTWARRIOR_API ULightWarriorSaveGame : public USaveGame
{
    GENERATED_BODY()

public:
    UPROPERTY()
    float Light = 0.0f;

    UPROPERTY()
    float Courage = 0.0f;

    UPROPERTY()
    float ResonanceShards = 0.0f;

    UPROPERTY()
    int32 RunsCompleted = 0;

    UPROPERTY()
    int32 Victories = 0;

    UPROPERTY()
    float MusicVolume = 0.8f;

    UPROPERTY()
    float SfxVolume = 1.0f;

    UPROPERTY()
    float MouseSensitivity = 1.0f;
};
