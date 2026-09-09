#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LightWarriorNormalInputProof.generated.h"

// A read-only observer of game state whose ONLY gameplay writes are device events.
// Deliberately independent of the legacy fixture's staging and route helpers.
UCLASS()
class LIGHTWARRIOR_API ULightWarriorNormalInputProof : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void Tick(float DeltaSeconds) override;
    virtual TStatId GetStatId() const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
private:
    bool bStarted = false;
    bool bFinished = false;
    bool bAttackHeld = false;
    bool bDashHeld = false;
    bool bBossTellCaptured = false;
    bool bHealingFeedbackCaptured = false;
    float LastDash = -10.0f;
    float InitialCameraYaw = 0.0f;
    float MaxCameraYawDrift = 0.0f;
    bool MoveHeld[4] = {false, false, false, false};
    float LastAttack = -10.0f;
    float LastSample = -10.0f;
    float LastMotion = 0.0f;
    FVector LastLocation = FVector::ZeroVector;
    float DistanceTravelled = 0.0f;
    int32 InputSamples = 0;
    float LastPathQuery = -10.0f;
    TArray<FVector> PathPoints;
    int32 PathIndex = 1;
};
