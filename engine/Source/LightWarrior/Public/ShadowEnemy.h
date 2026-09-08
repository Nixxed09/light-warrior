#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ShadowEnemy.generated.h"

class AAIController;
class ALightWarriorCharacter;
class UAnimSequence;
class UNavigationInvokerComponent;
class UPointLightComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

UENUM(BlueprintType)
enum class EShadowEnemyArchetype : uint8
{
    ShadowImp,
    Berserker,
    CorruptionSovereign
};

UCLASS()
class LIGHTWARRIOR_API AShadowEnemy : public ACharacter
{
    GENERATED_BODY()

public:
    AShadowEnemy();

    virtual void Tick(float DeltaSeconds) override;
    virtual float TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

    UFUNCTION(BlueprintCallable, Category = "Shadow")
    void ConfigureArchetype(EShadowEnemyArchetype NewArchetype);

    UFUNCTION(BlueprintCallable, Category = "Shadow")
    void BeginPressurePreview(float DurationSeconds);

    UFUNCTION(BlueprintCallable, Category = "Shadow")
    void PulseHitFeedback(float DurationSeconds = 0.32f);

    UFUNCTION(BlueprintPure, Category = "Shadow")
    bool IsDying() const { return bDying; }

    bool IsAttackWindingUp() const { return bAttackWindingUp; }
    float GetAttackWindupRemaining() const { return AttackWindupRemaining; }
    float GetAttackRadius() const { return AttackRange; }
    float GetHealthPercent() const { return FMath::Clamp(Health / FMath::Max(1.0f, MaxHealth), 0.0f, 1.0f); }
    bool IsRecovering() const { return !bAttackWindingUp && AttackCooldownRemaining > 0.0f && !bPressurePreviewActive; }
    bool IsAwakening() const { return bPressurePreviewActive; }

    // Weapon-hit reaction: knockback away from the striker plus a short flinch.
    void ReactToWeaponHit(const FVector& FromLocation);

    UFUNCTION(BlueprintPure, Category = "Shadow")
    int32 GetSovereignPhase() const { return SovereignPhase; }

    UFUNCTION(BlueprintPure, Category = "Shadow")
    EShadowEnemyArchetype GetArchetype() const { return Archetype; }

protected:
    virtual void BeginPlay() override;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shadow")
    float MaxHealth = 70.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shadow")
    float ContactDamage = 8.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shadow")
    float AttackRange = 185.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shadow")
    float AttackCooldown = 2.8f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shadow")
    float AttackWindupSeconds = 0.62f;

    UPROPERTY(BlueprintReadOnly, Category = "Shadow")
    float Health = 70.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shadow")
    EShadowEnemyArchetype Archetype = EShadowEnemyArchetype::ShadowImp;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> ShadowMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> ShadowHeadMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> ShadowAccentMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TArray<TObjectPtr<UStaticMeshComponent>> ShadowDetailMeshes;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> AttackTellMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UPointLightComponent> ShadowLight;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UTextRenderComponent> ShadowLabel;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UNavigationInvokerComponent> NavInvoker;

private:
    ALightWarriorCharacter* FindPlayer() const;
    void StartAttackWindup();
    void FinishAttack(ALightWarriorCharacter* Player);
    void UpdateAttackTell(float DeltaSeconds);
    void UpdatePressurePreview(float DeltaSeconds);
    void UpdateHitFeedback(float DeltaSeconds);
    void SpawnDeathBurst() const;
    void ApplyArchetypeVisuals();
    void ApplySkeletalArchetype();
    void LogNavPathOncePerLeg(AAIController* AI);
    void UpdateEnemyAnimation(float DeltaSeconds);
    void PlayEnemyLoopAnim(UAnimSequence* Anim);
    void PlayEnemyActionAnim(UAnimSequence* Anim, float LockSeconds);
    void StartEnemyDeath();
    void EnterSovereignPhaseTwo();

    float AttackCooldownRemaining = 0.0f;
    float NextPursuitUpdate = 0.0f;
    float AttackWindupRemaining = 0.0f;
    float PressurePreviewRemaining = 0.0f;
    float PressurePreviewDuration = 0.0f;
    float HitFeedbackRemaining = 0.0f;
    FLinearColor BaseShadowColor = FLinearColor(0.08f, 0.015f, 0.16f);
    FLinearColor TellColor = FLinearColor(1.0f, 0.08f, 0.32f);
    FLinearColor BurstColor = FLinearColor(1.0f, 0.82f, 0.24f);
    bool bAttackWindingUp = false;
    bool bPressurePreviewActive = false;
    bool bUsingSkeletalEnemy = false;
    bool bDying = false;
    bool bNavPathLogged = false;
    int32 SovereignPhase = 1;
    bool bNavStraightPathLogged = false;
    bool bNavMoveResultLogged = false;
    float EnemyAnimActionLockRemaining = 0.0f;
    FVector LastAnimSampleLocation = FVector::ZeroVector;

    UPROPERTY()
    TObjectPtr<UAnimSequence> EnemyIdleAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> EnemyRunAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> EnemyAttackAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> EnemyDeathAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> CurrentEnemyLoopAnim;
};
