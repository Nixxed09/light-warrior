#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "LightWarriorPersistenceSubsystem.generated.h"

class ULightWarriorSaveGame;

// Loads and stores the persistent Light/Courage/Resonance Shard totals across
// runs and across sessions. Automation runs use their own slot so capture
// evidence stays reproducible without touching the player's save.
UCLASS()
class LIGHTWARRIOR_API ULightWarriorPersistenceSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    bool HasSave() const { return LoadedSave != nullptr; }

    // Persistence stays off for automation captures (deterministic loop runs)
    // except the dedicated save-proof scenarios that verify it.
    static bool IsPersistenceEnabled();
    float GetSavedLight() const;
    float GetSavedCourage() const;
    float GetSavedResonanceShards() const;

    void SaveRunSnapshot(float Light, float Courage, float ResonanceShards, bool bVictory);
    void DeleteSave();

    float GetMusicVolume() const;
    float GetSfxVolume() const;
    float GetMouseSensitivity() const;
    void SaveSettings(float MusicVolume, float SfxVolume, float MouseSensitivity);

private:
    FString GetSlotName() const;

    UPROPERTY()
    TObjectPtr<ULightWarriorSaveGame> LoadedSave;
};
