#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LightWarriorGameMode.h"
#include "LightWarriorAutomationDriver.generated.h"

class ALightWarriorCharacter;
class ALightWell;
class AShadowEnemy;

// Owns everything behind the -LWAutoCapture command line: scenario staging,
// route playback, combat gates, screenshot/quit timers, and proof logging.
// Gameplay classes stay automation-free; the game mode only answers queries.
UCLASS()
class LIGHTWARRIOR_API ULightWarriorAutomationDriver : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Tick(float DeltaSeconds) override;
    virtual TStatId GetStatId() const override;
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

    bool IsAutomationActive() const { return bAutomationActive; }

    // The failure-state proof must stay on the failure screen for its capture
    // instead of auto-restarting the level.
    bool ShouldSuppressFailureRestart() const;

private:
    UFUNCTION()
    void HandleRunStateChanged(ELightWarriorRunState NewState);

    void ConfigureFromCommandLine();
    void CaptureAutomationScreenshot();
    void QuitAfterAutomationCapture();
    void PlaceAutomationPlayerAtFirstLightWell();
    void PlaceAutomationPlayerInCombat();
    void StageAutomationThunderHammer(bool bSpawnShowcaseEnemies);
    void PlaceAutomationPlayerAtThunderHammer();
    void PlaceAutomationPlayerAtFirstTempleRun();
    void StartAutomationFirstTempleRunProof();
    void StartAutomationFirstTempleRunRouteProof();
    void StartAutomationFirstTempleRunPacedProof();
    void StartUIShellProof();
    void StartCampaignShellProof();
    void StartSettingsProof();
    void StartInputProof();
    void UpdateAutomationRoute(float DeltaSeconds);
    void MoveAutomationPlayerToLocation(const FVector& Location, float YawDegrees);
    void BreakAutomationFinalWaveEnemies();
    void TriggerAutomationFailure();
    void ResetRouteState();
    void LogRunCompletion(bool bVictory);
    ALightWell* FindAutomationLightWellNear(const FVector& TargetLocation) const;
    ALightWarriorGameMode* GetLightWarriorGameMode() const;
    ALightWarriorCharacter* GetPlayerCharacter() const;

    struct FAutomationRouteStep
    {
        FVector Target = FVector::ZeroVector;
        float AcceptanceRadius = 160.0f;
        float HoldSeconds = 0.0f;
        bool bActivateTemple = false;
        bool bStartFinalWave = false;
        bool bBreakFinalWave = false;
        int32 GateImpCount = 0;
        int32 GateBerserkerCount = 0;
    };

    void SpawnAutomationCombatGate(const FAutomationRouteStep& Step, const FVector& GateCenter);
    int32 GetActiveAutomationCombatGateEnemies() const;
    void UpdateAutomationCombatGate(float DeltaSeconds, ALightWarriorCharacter* Character);
    void ApplyAutomationSurvivalPressure(ALightWarriorCharacter* Character);

    FString AutomationScreenshotPath;
    FString AutomationScenario;
    bool bAutomationActive = false;
    bool bRunStateBound = false;

    TArray<FAutomationRouteStep> AutomationRouteSteps;
    int32 AutomationRouteStepIndex = INDEX_NONE;
    float AutomationRouteHoldRemaining = 0.0f;
    float AutomationRouteStartWorldSeconds = 0.0f;
    float AutomationCombatStrikeCooldownRemaining = 0.0f;
    int32 AutomationHoldDefenseStrikesRemaining = 14;
    float AutomationInputHoldSeconds = 0.0f;
    int32 AutomationInputMoveSamples = 0;
    int32 AutomationInputCombatActions = 0;
    int32 AutomationInputOfferingActions = 0;
    int32 AutomationInputSurvivalActions = 0;
    int32 AutomationCombatGatesStarted = 0;
    int32 AutomationCombatGatesCompleted = 0;
    bool bAutomationRouteActive = false;
    bool bAutomationRouteStepActionFired = false;
    bool bAutomationRouteStepMoveLogged = false;
    bool bAutomationCombatGateActive = false;
    bool bAutomationSurvivalPressureApplied = false;
    bool bRunCompletionLogged = false;

    TSet<TWeakObjectPtr<AShadowEnemy>> ActiveAutomationCombatGateEnemies;
};
