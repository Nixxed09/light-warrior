#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ShadowEnemy.h"
#include "LightWarriorGameMode.generated.h"

UENUM(BlueprintType)
enum class ELightWarriorRunState : uint8
{
    Waiting,
    Running,
    Victory,
    Failure
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FLightWarriorRunStateChanged, ELightWarriorRunState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FLightWarriorRunTimeChanged, float, RemainingSeconds);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FLightWarriorObjectiveProgressChanged, int32, PurifiedLightWells, int32, RequiredLightWells);

UCLASS()
class LIGHTWARRIOR_API ALightWarriorGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ALightWarriorGameMode();

    virtual void BeginPlay() override;
    virtual void RestartPlayer(AController* NewPlayer) override;
    virtual void Tick(float DeltaSeconds) override;

    UFUNCTION(BlueprintCallable, Category = "Light Warrior|Run")
    void StartRun();

    UFUNCTION(BlueprintCallable, Category = "Light Warrior|Run")
    void CompleteRun(bool bVictory);

    UFUNCTION(BlueprintPure, Category = "Light Warrior|Run")
    ELightWarriorRunState GetRunState() const { return RunState; }

    UFUNCTION(BlueprintPure, Category = "Light Warrior|Run")
    float GetRemainingRunSeconds() const { return RemainingRunSeconds; }

    UFUNCTION(BlueprintPure, Category = "Light Warrior|Run")
    float GetRunDurationSeconds() const { return RunDurationSeconds; }

    UFUNCTION(BlueprintPure, Category = "Light Warrior|Objectives")
    int32 GetPurifiedLightWells() const { return PurifiedLightWells; }

    UFUNCTION(BlueprintPure, Category = "Light Warrior|Objectives")
    int32 GetRequiredLightWells() const { return RequiredLightWells; }

    UFUNCTION(BlueprintPure, Category = "Light Warrior|Objectives")
    bool IsTempleUnlocked() const { return bTempleUnlocked; }

    UFUNCTION(BlueprintPure, Category = "Light Warrior|Objectives")
    bool IsFinalWaveStarted() const { return bFinalWaveStarted; }

    UFUNCTION(BlueprintPure, Category = "Light Warrior|Objectives")
    float GetFinalWaveRemainingSeconds() const { return FinalWaveRemainingSeconds; }

    UFUNCTION(BlueprintPure, Category = "Light Warrior|Objectives")
    float GetFinalWaveDurationSeconds() const { return FinalWaveDurationSeconds; }

    UFUNCTION(BlueprintPure, Category = "Light Warrior|Objectives")
    int32 GetActiveFinalWaveEnemies() const;
    AShadowEnemy* GetSanctuaryBoss() const { return SanctuaryBoss.Get(); }
    int32 GetCampaignLevel() const { return CampaignLevel; }

    // Enemy/wave spawning surface used by gameplay and the automation driver.
    AShadowEnemy* SpawnPressureEnemy(const FVector& SpawnLocation, const TCHAR* LabelPrefix, int32 Index, EShadowEnemyArchetype Archetype = EShadowEnemyArchetype::ShadowImp);
    class AThunderHammerTemple* FindThunderHammerTemple() const;
    FVector GetFinalWaveCenter() const;
    void TryStartFinalWave();

    // Marks all wells restored and the temple unlocked so automation scenarios
    // can stage late-run beats without playing the whole route.
    void ForceObjectivesCompleteForAutomation();

    UPROPERTY(BlueprintAssignable, Category = "Light Warrior|Run")
    FLightWarriorRunStateChanged OnRunStateChanged;

    UPROPERTY(BlueprintAssignable, Category = "Light Warrior|Run")
    FLightWarriorRunTimeChanged OnRunTimeChanged;

    UPROPERTY(BlueprintAssignable, Category = "Light Warrior|Objectives")
    FLightWarriorObjectiveProgressChanged OnObjectiveProgressChanged;

protected:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|Run")
    float RunDurationSeconds = 240.0f;

    // Editor override to bypass the title screen entirely. Automation and the
    // retry flow decide auto-start on their own in BeginPlay.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|Run")
    bool bAutoStartRun = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|Run")
    bool bRestartAfterFailure = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|Run")
    float FailureRestartDelaySeconds = 4.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Light Warrior|Run")
    ELightWarriorRunState RunState = ELightWarriorRunState::Waiting;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Light Warrior|Run")
    float RemainingRunSeconds = 180.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|Objectives")
    int32 RequiredLightWells = 3;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Light Warrior|Objectives")
    int32 PurifiedLightWells = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|Objectives")
    float FinalWaveDurationSeconds = 100.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|Objectives")
    int32 FinalWaveImpCount = 2;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|Objectives")
    int32 FinalWaveBerserkerCount = 1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|Objectives")
    float FinalWaveEntryPreviewSeconds = 0.8f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|Arena")
    bool bSpawnOpeningEnemies = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|Arena")
    int32 AutoSpawnEnemyCount = 5;

private:
    UFUNCTION()
    void HandleLightWellPurified(class ALightWell* LightWell);

    UFUNCTION()
    void HandleLightWellPurificationStarted(class ALightWell* LightWell);

    UFUNCTION()
    void HandleFinalWaveEnemyDestroyed(AActor* DestroyedActor);

    void SpawnOpeningEnemies();
    void SpawnHealingSupplies();
    void BindLightWellObjectives();
    void SpawnLightWellPressure(class ALightWell* LightWell, int32 EnemyCount, float SpawnRadius, const TCHAR* LabelPrefix);
    void StartFinalWave();
    void UpdateFinalWave(float DeltaSeconds);
    void ClearVictoryField();
    bool IsPlayerDefeated() const;
    void RestartLevelAfterFailure();
    void SetRunState(ELightWarriorRunState NewState);

    TSet<TWeakObjectPtr<class ALightWell>> LightWellsWithPressure;
    TSet<TWeakObjectPtr<AShadowEnemy>> ActiveFinalWaveEnemies;
    TWeakObjectPtr<AShadowEnemy> SanctuaryBoss;
    bool bBossSpawned = false;
    bool bPhaseTwoReinforcements = false;
    bool bTempleUnlocked = false;
    bool bFinalWaveStarted = false;
    bool bFinalWaveCleared = false;
    float FinalWaveRemainingSeconds = 0.0f;
    int32 CampaignLevel = 0;
};
