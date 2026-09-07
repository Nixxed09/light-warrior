#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LightWarriorMusicSubsystem.generated.h"

class UAudioComponent;

// Plays the looping music and ambience beds for every game world and applies
// the saved music volume.
UCLASS()
class LIGHTWARRIOR_API ULightWarriorMusicSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

    void ApplyMusicVolume(float Volume01);

private:
    UPROPERTY()
    TObjectPtr<UAudioComponent> MusicComponent;

    UPROPERTY()
    TObjectPtr<UAudioComponent> AmbienceComponent;
};
