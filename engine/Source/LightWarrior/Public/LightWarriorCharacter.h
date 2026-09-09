#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "LightWarriorCombatRules.h"
#include "LightWarriorCharacter.generated.h"

class ASacredCircle;
class UAnimSequence;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class ULightWarriorProgressionComponent;
class UNavigationInvokerComponent;
class UPointLightComponent;
class USpringArmComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UTextRenderComponent;
struct FInputActionValue;

UCLASS()
class LIGHTWARRIOR_API ALightWarriorCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    ALightWarriorCharacter();

    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    virtual float TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
    virtual void FellOutOfWorld(const UDamageType& DamageType) override;

    UFUNCTION(BlueprintCallable, Category = "Light Warrior|Combat")
    void GrantThunderHammer(float DurationSeconds);

    UFUNCTION(BlueprintCallable, Category = "Light Warrior|Combat")
    void TriggerLightStrike();

    UFUNCTION(BlueprintCallable, Category = "Light Warrior|Progression")
    bool InvestTempleOffering();

    UFUNCTION(BlueprintPure, Category = "Light Warrior|Combat")
    bool HasThunderHammer() const { return ThunderHammerTimer > 0.0f; }

    UFUNCTION(BlueprintPure, Category = "Light Warrior|State")
    float GetHealth() const { return Health; }

    UFUNCTION(BlueprintPure, Category = "Light Warrior|State")
    float GetHealthPercent() const { return MaxHealth > 0.0f ? Health / MaxHealth : 0.0f; }

    UFUNCTION(BlueprintPure, Category = "Light Warrior|State")
    float GetMaxHealth() const { return MaxHealth; }

    float RestoreHealth(float Amount);
    float GetHealingFeedbackRemaining() const { return HealingFeedbackRemaining; }
    float GetLastHealingAmount() const { return LastHealingAmount; }

    UFUNCTION(BlueprintPure, Category = "Light Warrior|State")
    float GetTotalDamageTaken() const { return TotalDamageTaken; }

    UFUNCTION(BlueprintPure, Category = "Light Warrior|State")
    int32 GetDamageEventCount() const { return DamageEventCount; }

    UFUNCTION(BlueprintPure, Category = "Light Warrior|State")
    bool IsDefeated() const { return Health <= 0.0f; }

    UFUNCTION(BlueprintPure, Category = "Light Warrior|Combat")
    float GetThunderHammerRemaining() const { return ThunderHammerTimer; }

    float GetDashReady01() const { return 1.0f - FMath::Clamp(DashCooldownRemaining / DashCooldown, 0.0f, 1.0f); }
    bool HasDodgeCounter() const { return DodgeCounterRemaining > 0.0f; }
    float GetDodgeCounter01() const { return FMath::Clamp(DodgeCounterRemaining / 2.0f, 0.0f, 1.0f); }
    bool IsOutsideLight() const { return !bWasInsideCircle; }

    UFUNCTION(BlueprintPure, Category = "Light Warrior|Progression")
    ULightWarriorProgressionComponent* GetProgressionComponent() const { return ProgressionComponent; }

protected:
    virtual void BeginPlay() override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<USpringArmComponent> CameraBoom;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UCameraComponent> FollowCamera;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> HeroMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> HeroHeadMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> HeroLeftEyeMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> HeroRightEyeMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> HeroLeftArmMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> HeroRightArmMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> HeroCapeMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> HeroBackHaloMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TArray<TObjectPtr<UStaticMeshComponent>> HeroDetailMeshes;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> HeroHammerHandleMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> HeroHammerHeadMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> HeroHammerCoreMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> ForgedWeaponMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> ForgedSwordAsset;

    UPROPERTY()
    TObjectPtr<UStaticMesh> ForgedHammerAsset;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> HeroAuraMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UPointLightComponent> HeroLight;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UTextRenderComponent> HeroLabel;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> StrikePulseMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UPointLightComponent> StrikeLight;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UTextRenderComponent> StrikeLabel;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<ULightWarriorProgressionComponent> ProgressionComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UNavigationInvokerComponent> NavInvoker;

    UPROPERTY(EditDefaultsOnly, Category = "Light Warrior|Input")
    TObjectPtr<UInputMappingContext> DefaultMappingContext;

    UPROPERTY(EditDefaultsOnly, Category = "Light Warrior|Input")
    TObjectPtr<UInputAction> MoveAction;

    UPROPERTY(EditDefaultsOnly, Category = "Light Warrior|Input")
    TObjectPtr<UInputAction> LookAction;

    UPROPERTY(EditDefaultsOnly, Category = "Light Warrior|Input")
    TObjectPtr<UInputAction> DashAction;

    UPROPERTY(EditDefaultsOnly, Category = "Light Warrior|Input")
    TObjectPtr<UInputAction> StrikeAction;

    UPROPERTY(EditDefaultsOnly, Category = "Light Warrior|Input")
    TObjectPtr<UInputAction> PauseAction;

    UPROPERTY(EditDefaultsOnly, Category = "Light Warrior|Animation")
    TObjectPtr<UAnimSequence> HeroIdleAnim;

    UPROPERTY(EditDefaultsOnly, Category = "Light Warrior|Animation")
    TObjectPtr<UAnimSequence> HeroRunAnim;

    UPROPERTY(EditDefaultsOnly, Category = "Light Warrior|Animation")
    TObjectPtr<UAnimSequence> HeroAttackAnim;

    UPROPERTY(EditDefaultsOnly, Category = "Light Warrior|Animation")
    TObjectPtr<UAnimSequence> HeroDeathAnim;

    UPROPERTY(EditDefaultsOnly, Category = "Light Warrior|Animation")
    TObjectPtr<UAnimSequence> HeroDashAnim;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|Movement")
    float DashStrength = 1800.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|Movement")
    float DashCooldown = 0.70f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|Movement")
    float DashDuration = 0.20f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|Movement")
    float DashFriction = 0.15f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|Movement")
    float NormalGroundFriction = 7.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|Movement")
    float NormalBrakingDeceleration = 4200.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|Camera")
    float CameraYawSensitivity = 1.35f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|Camera")
    float CameraPitchSensitivity = 0.85f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|Camera")
    float MinCameraPitch = -62.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|Camera")
    float MaxCameraPitch = -34.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|Combat")
    float StrikeRadius = 360.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|Combat")
    float StrikeExpansionAmount = 95.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|Combat")
    float OutsideCircleDamagePerSecond = 10.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|State")
    float MaxHealth = 200.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Light Warrior|State")
    float Health = 200.0f;

    float HealingFeedbackRemaining = 0.0f;
    float LastHealingAmount = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Light Warrior|State")
    float TotalDamageTaken = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Light Warrior|State")
    int32 DamageEventCount = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Light Warrior|State")
    float ThunderHammerTimer = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Light Warrior|State")
    float FallDeathZ = -1200.0f;

private:
    void Move(const FInputActionValue& Value);
    void Look(const FInputActionValue& Value);
    void MoveForward(float Value);
    void MoveRight(float Value);
    void Turn(float Value);
    void LookUp(float Value);
    void StartDash();
    void FinishDash();
    void LightStrike();
    void BeginStrikeInput();
    void EndStrikeInput();
    void ResolveLightStrike();
    void TogglePauseMenu();
    float GetUserLookSensitivity() const;
    void CheckFallDeath();
    void KillFromFall();
    void HideLegacyHeroParts();
    void ApplyHitStop(float DurationSeconds);
    void UpdateHeroAnimation(float DeltaSeconds);
    void PlayHeroLoopAnim(UAnimSequence* Anim);
    void PlayHeroActionAnim(UAnimSequence* Anim, float LockSeconds);
    void StartHeroDeathAnim();
    void ApplyCirclePressure(float DeltaSeconds);
    void UpdateStrikePulse(float DeltaSeconds);
    void UpdateHeroReadability(float DeltaSeconds);
    void LogRecordedInputAction(const TCHAR* ActionName, const FString& Details = FString()) const;
    ASacredCircle* FindSacredCircle() const;

    float DashCooldownRemaining = 0.0f;
    float DashTimeRemaining = 0.0f;
    FVector CommittedDashDirection = FVector::ForwardVector;
    FVector DashStartLocation = FVector::ZeroVector;
    bool bQuickstepActive = false;
    float HitGraceRemaining = 0.0f;
    float DodgeCounterRemaining = 0.0f;
    bool bCounterEarnedThisDash = false;
    bool bStrikeCounter = false;
    bool bStrikeHammer = false;
    LightWarriorCombat::FStrikeRhythm StrikeRhythm;
    bool bStrikeHeld = false;
    mutable TWeakObjectPtr<ASacredCircle> CachedSacredCircle;
    float DamageFeedbackRemaining = 0.0f;
    float DamageFeedbackDuration = 0.34f;
    float StrikePulseTimer = 0.0f;
    float StrikePulseDuration = 0.42f;
    float LastRecordedMoveInputTime = -10.0f;
    float LastRecordedLookInputTime = -10.0f;
    bool bRecordPlayerInput = false;
    bool bUsingGeneratedHeroMesh = false;
    bool bUsingGeneratedHammerMesh = false;
    bool bUsingSkeletalHero = false;
    bool bDeathAnimStarted = false;
    float HeroAnimActionLockRemaining = 0.0f;
    int32 ComboStep = 0;
    float LastStrikeTimeSeconds = -10.0f;
    float ComboWindowSeconds = 1.1f;
    FVector LastAnimSampleLocation = FVector::ZeroVector;
    TObjectPtr<UAnimSequence> CurrentHeroLoopAnim;

    TArray<FLinearColor> HeroDetailColors;
    bool bWasInsideCircle = true;
    bool bAwardedCurrentExcursion = false;
    bool bKilledByFall = false;
};
