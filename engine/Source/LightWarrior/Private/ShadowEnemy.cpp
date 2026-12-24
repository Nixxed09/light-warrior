#include "ShadowEnemy.h"

#include "AIController.h"
#include "Animation/AnimSequence.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationInvokerComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/DamageEvents.h"
#include "LightWarriorCombatRules.h"
#include "Engine/PointLight.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "LightWarriorAudio.h"
#include "LightWarriorCharacter.h"
#include "LightWarriorGameMode.h"
#include "LightWarriorVfx.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
// How each enemy type looks and sounds. Combat numbers live in ConfigureArchetype.
struct FShadowLook
{
    const TCHAR* ModelName;
    float ModelScale;
    float LightRadius;
    float IdleLight;
    float RecoverLight;
    float WindupLight;
    float WindupPeakLight;
    float PreviewLight;
    float PreviewPeakLight;
    float PreviewScale;
    float PreviewPulseScale;
    float DeathPitch;
    float BurstScale;
    float BurstLight;
    float BurstRadius;
    float BurstSeconds;
};

const FShadowLook& LookFor(EShadowEnemyArchetype Archetype)
{
    static const FShadowLook Imp = {
        TEXT("ShadowImp"), 1.0f, 520.0f,
        1600.0f, 1800.0f, 6200.0f, 9200.0f, 8200.0f, 9800.0f,
        2.2f, 0.85f, 0.78f, 1.2f, 22000.0f, 1500.0f, 0.95f };
    static const FShadowLook Berserker = {
        TEXT("Berserker"), 1.0f, 780.0f,
        2200.0f, 2400.0f, 8800.0f, 13200.0f, 12000.0f, 14500.0f,
        3.8f, 1.35f, 1.05f, 1.7f, 32000.0f, 2100.0f, 1.15f };
    // The boss reuses the Berserker rig at a larger scale.
    static const FShadowLook Sovereign = {
        TEXT("Berserker"), 1.45f, 1080.0f,
        3200.0f, 3200.0f, 13800.0f, 18800.0f, 18500.0f, 21500.0f,
        5.2f, 1.85f, 0.62f, 2.4f, 46000.0f, 2900.0f, 1.45f };

    switch (Archetype)
    {
    case EShadowEnemyArchetype::Berserker:
        return Berserker;
    case EShadowEnemyArchetype::CorruptionSovereign:
        return Sovereign;
    default:
        return Imp;
    }
}

void ApplyShadowColor(UStaticMeshComponent* MeshComponent, const FLinearColor& Color, bool bEmissive)
{
    if (!MeshComponent)
    {
        return;
    }

    const TCHAR* MaterialPath = bEmissive
        ? TEXT("/Game/LightWarrior/Materials/M_LW_EmissiveTint.M_LW_EmissiveTint")
        : TEXT("/Game/LightWarrior/Materials/M_LW_SolidTint.M_LW_SolidTint");

    UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, MaterialPath);
    if (!Material)
    {
        Material = MeshComponent->GetMaterial(0);
    }

    if (Material)
    {
        UMaterialInstanceDynamic* DynamicMaterial = UMaterialInstanceDynamic::Create(Material, MeshComponent);
        if (DynamicMaterial)
        {
            DynamicMaterial->SetVectorParameterValue(TEXT("Color"), Color);
            DynamicMaterial->SetVectorParameterValue(TEXT("BaseColor"), Color);
            DynamicMaterial->SetVectorParameterValue(TEXT("EmissiveColor"), Color);
            MeshComponent->SetMaterial(0, DynamicMaterial);
        }
    }
}

}

AShadowEnemy::AShadowEnemy()
{
    PrimaryActorTick.bCanEverTick = true;
    GetCharacterMovement()->MaxWalkSpeed = 285.0f;

    // NavMesh pathfinding: an AIController drives movement, and a navigation
    // invoker generates navmesh tiles around this enemy at runtime (the arena
    // uses invoker-based dynamic generation instead of a bounds volume).
    AIControllerClass = AAIController::StaticClass();
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    NavInvoker = CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("NavInvoker"));
    NavInvoker->SetGenerationRadii(3000.0f, 3600.0f);

    AttackTellMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AttackTellMesh"));
    AttackTellMesh->SetupAttachment(RootComponent);
    AttackTellMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -78.0f));
    AttackTellMesh->SetRelativeScale3D(FVector(0.01f, 0.01f, 0.02f));
    AttackTellMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    AttackTellMesh->SetCastShadow(false);
    AttackTellMesh->SetHiddenInGame(true);
    if (UStaticMesh* GeneratedTellMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/VFX/SM_SacredCircle_MainRing.SM_SacredCircle_MainRing")))
    {
        AttackTellMesh->SetStaticMesh(GeneratedTellMesh);
    }
    else if (UStaticMesh* GeneratedInnerTellMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/VFX/SM_SacredCircle_InnerRing_250.SM_SacredCircle_InnerRing_250")))
    {
        AttackTellMesh->SetStaticMesh(GeneratedInnerTellMesh);
    }
    ApplyShadowColor(AttackTellMesh, FLinearColor(1.0f, 0.08f, 0.32f), true);

    ShadowLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("ShadowLight"));
    ShadowLight->SetupAttachment(RootComponent);
    ShadowLight->SetLightColor(FLinearColor(0.18f, 0.04f, 0.34f));
    ShadowLight->SetIntensity(0.14f * (1600.0f));
    ShadowLight->SetAttenuationRadius(520.0f);

    ShadowLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("ShadowLabel"));
    ShadowLabel->SetupAttachment(RootComponent);
    ShadowLabel->SetRelativeLocation(FVector(0.0f, 0.0f, 130.0f));
    ShadowLabel->SetHorizontalAlignment(EHTA_Center);
    ShadowLabel->SetTextRenderColor(FColor(198, 82, 255));
    ShadowLabel->SetWorldSize(58.0f);
    ShadowLabel->SetText(FText::FromString(TEXT("SHADOW")));
    ShadowLabel->SetHiddenInGame(true);
}

void AShadowEnemy::BeginPlay()
{
    Super::BeginPlay();
    Health = MaxHealth;
    ApplyArchetypeVisuals();
}

void AShadowEnemy::ConfigureArchetype(EShadowEnemyArchetype NewArchetype)
{
    Archetype = NewArchetype;

    switch (Archetype)
    {
    case EShadowEnemyArchetype::CorruptionSovereign:
        MaxHealth = 1100.0f;
        ContactDamage = 28.0f;
        AttackRange = 315.0f;
        AttackCooldown = 2.0f;
        AttackWindupSeconds = 1.22f;
        GetCharacterMovement()->MaxWalkSpeed = 270.0f;
        BaseShadowColor = FLinearColor(0.055f, 0.0f, 0.105f);
        TellColor = FLinearColor(1.0f, 0.04f, 0.38f);
        BurstColor = FLinearColor(1.0f, 0.30f, 0.95f);
        break;

    case EShadowEnemyArchetype::Berserker:
        MaxHealth = 145.0f;
        ContactDamage = 18.0f;
        AttackRange = 245.0f;
        AttackCooldown = 3.45f;
        AttackWindupSeconds = 0.95f;
        GetCharacterMovement()->MaxWalkSpeed = 215.0f;
        BaseShadowColor = FLinearColor(0.12f, 0.005f, 0.07f);
        TellColor = FLinearColor(1.0f, 0.08f, 0.12f);
        BurstColor = FLinearColor(1.0f, 0.50f, 0.18f);
        break;

    case EShadowEnemyArchetype::ShadowImp:
    default:
        MaxHealth = 55.0f;
        ContactDamage = 10.0f;
        AttackRange = 165.0f;
        AttackCooldown = 2.25f;
        AttackWindupSeconds = 0.48f;
        GetCharacterMovement()->MaxWalkSpeed = 360.0f;
        BaseShadowColor = FLinearColor(0.08f, 0.015f, 0.16f);
        TellColor = FLinearColor(0.82f, 0.10f, 1.0f);
        BurstColor = FLinearColor(1.0f, 0.82f, 0.24f);
        break;
    }

    Health = MaxHealth;
    // Before BeginPlay only the numbers are set, so each enemy is dressed once.
    if (HasActorBegunPlay())
    {
        ApplyArchetypeVisuals();
    }
}

void AShadowEnemy::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    UpdateEnemyAnimation(DeltaSeconds);
    if (bDying)
    {
        return;
    }

    if (const auto* Mode = GetWorld()->GetAuthGameMode<ALightWarriorGameMode>())
    {
        if (Mode->GetRunState() != ELightWarriorRunState::Running)
        {
            if (AAIController* AI = Cast<AAIController>(GetController())) AI->StopMovement();
            return;
        }
    }

    AttackCooldownRemaining = FMath::Max(0.0f, AttackCooldownRemaining - DeltaSeconds);
    UpdatePressurePreview(DeltaSeconds);
    UpdateAttackTell(DeltaSeconds);
    UpdateHitFeedback(DeltaSeconds);

    if (bPressurePreviewActive)
    {
        return;
    }

    ALightWarriorCharacter* Player = FindPlayer();
    if (!Player || Player->IsDefeated())
    {
        return;
    }

    const FVector ToPlayer = Player->GetActorLocation() - GetActorLocation();
    const float Distance = ToPlayer.Size2D();

    if (bAttackWindingUp)
    {
        if (LightWarriorCombat::WindupExpired(bAttackWindingUp, AttackWindupRemaining))
        {
            FinishAttack(Player);
        }
        return;
    }

    if (Distance > AttackRange)
    {
        if (AAIController* AI = Cast<AAIController>(GetController()))
        {
            if (GetWorld()->GetTimeSeconds() < NextPursuitUpdate) return;
            NextPursuitUpdate = GetWorld()->GetTimeSeconds() + 0.30f;
            const float Acceptance = LightWarriorCombat::PursuitAcceptance(AttackRange,
                GetCapsuleComponent()->GetScaledCapsuleRadius(), Player->GetCapsuleComponent()->GetScaledCapsuleRadius());
            const EPathFollowingRequestResult::Type MoveResult = AI->MoveToActor(Player, Acceptance, false, true);
            if (!bNavMoveResultLogged)
            {
                bNavMoveResultLogged = true;
                UE_LOG(LogTemp, Display, TEXT("LW_NAV_MOVE enemy=%s result=%d"), *GetName(), static_cast<int32>(MoveResult));
            }
            LogNavPathOncePerLeg(AI);
        }
        else
        {
            // No AI controller (e.g. subsystemless test worlds): fall back to
            // the old direct pursuit.
            AddMovementInput(ToPlayer.GetSafeNormal2D(), 1.0f);
        }
        return;
    }

    if (AAIController* AI = Cast<AAIController>(GetController()))
    {
        AI->StopMovement();
    }

    if (AttackCooldownRemaining <= 0.0f)
    {
        StartAttackWindup();
    }
}

void AShadowEnemy::LogNavPathOncePerLeg(AAIController* AI)
{
    if (bNavPathLogged || !AI)
    {
        return;
    }

    const UPathFollowingComponent* PathFollowing = AI->GetPathFollowingComponent();
    const FNavPathSharedPtr Path = PathFollowing ? PathFollowing->GetPath() : nullptr;
    if (!Path.IsValid())
    {
        return;
    }

    // Log the first multi-point (detour) path per pursuit leg; straight
    // two-point paths stay quiet so the marker means "pathed around something".
    if (Path->GetPathPoints().Num() > 2)
    {
        bNavPathLogged = true;
        UE_LOG(
            LogTemp,
            Display,
            TEXT("LW_NAV_PATH enemy=%s points=%d length=%.0f direct=%.0f"),
            *GetName(),
            Path->GetPathPoints().Num(),
            Path->GetLength(),
            FVector::Dist2D(GetActorLocation(), Path->GetEndLocation()));
    }
    else if (!bNavStraightPathLogged)
    {
        bNavStraightPathLogged = true;
        UE_LOG(
            LogTemp,
            Display,
            TEXT("LW_NAV_PATH_STRAIGHT enemy=%s points=%d partial=%d"),
            *GetName(),
            Path->GetPathPoints().Num(),
            Path->IsPartial() ? 1 : 0);
    }
}

float AShadowEnemy::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
    if (bDying)
    {
        return 0.0f;
    }

    const float Multiplier = Archetype == EShadowEnemyArchetype::CorruptionSovereign
        ? LightWarriorCombat::SovereignDamageMultiplier(bAttackWindingUp, IsRecovering()) : 1.0f;
    const float AppliedDamage = Super::TakeDamage(DamageAmount * Multiplier, DamageEvent, EventInstigator, DamageCauser);
    Health -= AppliedDamage;
    PulseHitFeedback(0.22f);

    if (Health <= 0.0f)
    {
        StartEnemyDeath();
    }
    else if (Archetype == EShadowEnemyArchetype::CorruptionSovereign
        && SovereignPhase == 1
        && Health <= MaxHealth * 0.5f)
    {
        EnterSovereignPhaseTwo();
    }

    return AppliedDamage;
}

void AShadowEnemy::EnterSovereignPhaseTwo()
{
    SovereignPhase = 2;

    // Readable transition tell: the Sovereign halts, flares white-violet, and
    // roars before the enraged pattern begins.
    if (UCharacterMovementComponent* Movement = GetCharacterMovement())
    {
        Movement->StopMovementImmediately();
        Movement->MaxWalkSpeed = 310.0f;
    }
    bAttackWindingUp = false;
    AttackWindupRemaining = 0.0f;
    AttackCooldownRemaining = 1.4f; // the pause IS the tell window
    AttackCooldown = 1.65f;
    AttackWindupSeconds = 1.05f;
    AttackRange = 430.0f; // complete visible footprint of the phase-two slam
    ContactDamage = 36.0f;
    BeginPressurePreview(1.4f);

    // Phase 2 tell reads differently on purpose: white-violet instead of pink.
    TellColor = FLinearColor(0.92f, 0.80f, 1.0f);
    if (ShadowLight)
    {
        ShadowLight->SetLightColor(FLinearColor(0.85f, 0.55f, 1.0f));
        ShadowLight->SetIntensity(0.14f * (26000.0f));
        ShadowLight->SetAttenuationRadius(2400.0f);
    }
    if (ShadowLabel)
    {
        ShadowLabel->SetText(FText::FromString(TEXT("SOVEREIGN ENRAGED")));
        ShadowLabel->SetTextRenderColor(FColor(232, 168, 255));
        ShadowLabel->SetWorldSize(76.0f);
        ShadowLabel->SetRelativeLocation(FVector(0.0f, 0.0f, 122.0f));
        ShadowLabel->SetHiddenInGame(false);
    }
    FLightWarriorVfx::SpawnAt(GetWorld(), TEXT("/Game/LightWarrior/VFX/NS_LW_DeathBurst.NS_LW_DeathBurst"), GetActorLocation() + FVector(0.0f, 0.0f, 120.0f), 2.6f);
    ULightWarriorAudio::PlaySfx(this, ELightWarriorSfx::ShadowDissolve, GetActorLocation(), 0.45f);

    UE_LOG(LogTemp, Display, TEXT("LW_SOVEREIGN_PHASE phase=2 health=%.0f max=%.0f"), Health, MaxHealth);
}

void AShadowEnemy::StartEnemyDeath()
{
    if (bDying)
    {
        return;
    }

    bDying = true;
    ULightWarriorAudio::PlaySfx(this, ELightWarriorSfx::ShadowDissolve, GetActorLocation(), LookFor(Archetype).DeathPitch);
    SpawnDeathBurst();
    SetActorEnableCollision(false);
    if (UCharacterMovementComponent* Movement = GetCharacterMovement())
    {
        Movement->StopMovementImmediately();
        Movement->DisableMovement();
    }
    if (ShadowLight)
    {
        ShadowLight->SetIntensity(0.14f * (0.0f));
    }
    if (AttackTellMesh)
    {
        AttackTellMesh->SetHiddenInGame(true);
    }

    if (bUsingSkeletalEnemy && EnemyDeathAnim && GetMesh() && GetWorld())
    {
        CurrentEnemyLoopAnim = nullptr;
        GetMesh()->bPauseAnims = false; // a hit flinch may have paused the mesh
        GetMesh()->PlayAnimation(EnemyDeathAnim, false);
        const float FreezeAt = EnemyDeathAnim->GetPlayLength() * 0.85f;
        FTimerHandle FreezeHandle;
        GetWorld()->GetTimerManager().SetTimer(
            FreezeHandle,
            FTimerDelegate::CreateWeakLambda(this, [this]()
            {
                if (GetMesh())
                {
                    GetMesh()->bPauseAnims = true;
                }
            }),
            FreezeAt,
            false);
        SetLifeSpan(FreezeAt + 0.4f);
    }
    else
    {
        Destroy();
    }
}

void AShadowEnemy::ReactToWeaponHit(const FVector& FromLocation)
{
    if (bDying || Archetype == EShadowEnemyArchetype::CorruptionSovereign)
    {
        return;
    }

    const FVector Away = (GetActorLocation() - FromLocation).GetSafeNormal2D();
    LaunchCharacter(Away * 260.0f + FVector(0.0f, 0.0f, 80.0f), true, true);

    if (bUsingSkeletalEnemy && GetMesh() && GetWorld())
    {
        GetMesh()->bPauseAnims = true;
        FTimerHandle FlinchHandle;
        GetWorld()->GetTimerManager().SetTimer(
            FlinchHandle,
            FTimerDelegate::CreateWeakLambda(this, [this]()
            {
                if (!bDying && GetMesh())
                {
                    GetMesh()->bPauseAnims = false;
                }
            }),
            0.14f,
            false);
    }
}

void AShadowEnemy::BeginPressurePreview(float DurationSeconds)
{
    bPressurePreviewActive = true;
    PressurePreviewDuration = FMath::Max(0.1f, DurationSeconds);
    PressurePreviewRemaining = PressurePreviewDuration;
    AttackTellMesh->SetHiddenInGame(false);
    ShadowLight->SetLightColor(TellColor);
    ShadowLight->SetIntensity(0.14f * LookFor(Archetype).PreviewLight);
}

void AShadowEnemy::PulseHitFeedback(float DurationSeconds)
{
    HitFeedbackRemaining = FMath::Max(0.05f, DurationSeconds);
    ShadowLight->SetIntensity(0.14f * (7200.0f));
    ShadowLight->SetLightColor(FLinearColor(0.85f, 0.20f, 1.0f));
}

ALightWarriorCharacter* AShadowEnemy::FindPlayer() const
{
    return Cast<ALightWarriorCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
}

void AShadowEnemy::StartAttackWindup()
{
    if (AAIController* AI = Cast<AAIController>(GetController())) AI->StopMovement();
    GetCharacterMovement()->StopMovementImmediately();
    bAttackWindingUp = true;
    AttackWindupRemaining = AttackWindupSeconds;
    PlayEnemyActionAnim(EnemyAttackAnim, EnemyAttackAnim ? FMath::Max(EnemyAttackAnim->GetPlayLength(), AttackWindupSeconds) : AttackWindupSeconds);
    AttackTellMesh->SetHiddenInGame(false);
    const float MeshRadius = AttackTellMesh->GetStaticMesh() ? FMath::Max(1.0f, AttackTellMesh->GetStaticMesh()->GetBounds().BoxExtent.GetMax()) : 50.0f;
    const float StartingTellScale = AttackRange / MeshRadius;
    AttackTellMesh->SetRelativeScale3D(FVector(StartingTellScale, StartingTellScale, 0.025f));
    UE_LOG(LogTemp, Display, TEXT("LW_ENEMY_WINDUP enemy=%s duration=%.2f radius=%.0f"), *GetName(), AttackWindupSeconds, AttackRange);
    ShadowLight->SetLightColor(TellColor);
    ShadowLight->SetIntensity(0.14f * LookFor(Archetype).WindupLight);
}

void AShadowEnemy::FinishAttack(ALightWarriorCharacter* Player)
{
    bAttackWindingUp = false;
    AttackTellMesh->SetHiddenInGame(true);
    AttackCooldownRemaining = AttackCooldown;
    ShadowLight->SetLightColor(BaseShadowColor);
    ShadowLight->SetIntensity(0.14f * LookFor(Archetype).RecoverLight);

    bool bConnected = false;
    if (Player && LightWarriorCombat::InAttackDisc(GetActorLocation(), Player->GetActorLocation(),
        AttackRange, Player->GetCapsuleComponent()->GetScaledCapsuleRadius()))
    {
        FHitResult Wall;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(EnemyStrikeOcclusion), false, this);
        Query.AddIgnoredActor(Player);
        const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Wall, GetActorLocation(), Player->GetActorLocation(), ECC_WorldStatic, Query);
        bConnected = !bBlocked && UGameplayStatics::ApplyDamage(Player, ContactDamage, GetController(), this, UDamageType::StaticClass()) > 0.0f;
        if (bConnected && (Archetype == EShadowEnemyArchetype::Berserker || Archetype == EShadowEnemyArchetype::CorruptionSovereign))
        {
            const FVector LaunchDirection = (Player->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
            const float LaunchStrength = Archetype == EShadowEnemyArchetype::CorruptionSovereign ? 930.0f : 720.0f;
            const float LaunchLift = Archetype == EShadowEnemyArchetype::CorruptionSovereign ? 190.0f : 130.0f;
            Player->LaunchCharacter(LaunchDirection * LaunchStrength + FVector(0.0f, 0.0f, LaunchLift), true, true);
        }
    }
    UE_LOG(LogTemp, Display, TEXT("LW_ENEMY_RESOLVE enemy=%s hit=%d recovery=%.2f"), *GetName(), bConnected ? 1 : 0, AttackCooldown);

    // Visual only. The visible disc, wall test and single damage event above
    // also own phase two; no hidden secondary shockwave damage volume.
    if (Archetype == EShadowEnemyArchetype::CorruptionSovereign && SovereignPhase >= 2)
    {
        FLightWarriorVfx::SpawnAt(GetWorld(), TEXT("/Game/LightWarrior/VFX/NS_LW_CircleExpansion.NS_LW_CircleExpansion"), GetActorLocation() + FVector(0.0f, 0.0f, 30.0f), 1.5f);
        if (ShadowLight)
        {
            ShadowLight->SetLightColor(FLinearColor(0.92f, 0.70f, 1.0f));
            ShadowLight->SetIntensity(0.14f * (34000.0f));
        }
        UE_LOG(LogTemp, Display, TEXT("LW_SOVEREIGN_SHOCKWAVE phase=2"));
    }
}

void AShadowEnemy::UpdateAttackTell(float DeltaSeconds)
{
    if (!bAttackWindingUp)
    {
        return;
    }

    AttackWindupRemaining = FMath::Max(0.0f, AttackWindupRemaining - DeltaSeconds);
    const float Alpha = 1.0f - AttackWindupRemaining / FMath::Max(0.01f, AttackWindupSeconds);
    const float Pulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 18.0f);
    const float MeshRadius = AttackTellMesh->GetStaticMesh() ? FMath::Max(1.0f, AttackTellMesh->GetStaticMesh()->GetBounds().BoxExtent.GetMax()) : 50.0f;
    // Stable outer footprint matches the strike. Urgency is brightness, not a
    // misleading ring that grows beyond the damage volume.
    const float TellScale = AttackRange / MeshRadius;
    AttackTellMesh->SetRelativeScale3D(FVector(TellScale, TellScale, 0.025f));
    const float MaxTellIntensity = LookFor(Archetype).WindupPeakLight;
    ShadowLight->SetIntensity(0.14f * (FMath::Lerp(4200.0f, MaxTellIntensity, FMath::Max(Alpha, Pulse * 0.8f))));
}

void AShadowEnemy::UpdatePressurePreview(float DeltaSeconds)
{
    if (!bPressurePreviewActive)
    {
        return;
    }

    PressurePreviewRemaining = FMath::Max(0.0f, PressurePreviewRemaining - DeltaSeconds);
    const float Alpha = 1.0f - PressurePreviewRemaining / FMath::Max(0.01f, PressurePreviewDuration);
    const float Pulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 14.0f);
    const float BaseScale = LookFor(Archetype).PreviewScale;
    const float TellPulseScale = LookFor(Archetype).PreviewPulseScale;
    const float TellScale = BaseScale + Pulse * TellPulseScale + Alpha * 0.65f;
    AttackTellMesh->SetHiddenInGame(false);
    AttackTellMesh->SetRelativeScale3D(FVector(TellScale, TellScale, 0.03f));
    ShadowLight->SetLightColor(TellColor);
    const float MaxPreviewIntensity = LookFor(Archetype).PreviewPeakLight;
    ShadowLight->SetIntensity(0.14f * (FMath::Lerp(6200.0f, MaxPreviewIntensity, Pulse)));

    if (PressurePreviewRemaining <= 0.0f)
    {
        bPressurePreviewActive = false;
        AttackTellMesh->SetHiddenInGame(true);
        ShadowLight->SetLightColor(BaseShadowColor);
        ShadowLight->SetIntensity(0.14f * LookFor(Archetype).IdleLight);
        AttackCooldownRemaining = FMath::Min(AttackCooldownRemaining, 0.35f);
    }
}

void AShadowEnemy::UpdateHitFeedback(float DeltaSeconds)
{
    if (HitFeedbackRemaining <= 0.0f)
    {
        return;
    }

    HitFeedbackRemaining = FMath::Max(0.0f, HitFeedbackRemaining - DeltaSeconds);
    if (HitFeedbackRemaining <= 0.0f && !bAttackWindingUp)
    {
        ShadowLight->SetLightColor(BaseShadowColor);
        ShadowLight->SetIntensity(0.14f * LookFor(Archetype).IdleLight);
    }
}

void AShadowEnemy::SpawnDeathBurst() const
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    const FShadowLook& Look = LookFor(Archetype);
    FLightWarriorVfx::SpawnAt(World, TEXT("/Game/LightWarrior/VFX/NS_LW_DeathBurst.NS_LW_DeathBurst"), GetActorLocation(), Look.BurstScale);

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    APointLight* Burst = World->SpawnActor<APointLight>(GetActorLocation() + FVector(0.0f, 0.0f, 60.0f), FRotator::ZeroRotator, SpawnParams);
    if (Burst && Burst->PointLightComponent)
    {
        Burst->PointLightComponent->SetLightColor(BurstColor);
        Burst->PointLightComponent->SetIntensity(Look.BurstLight);
        Burst->PointLightComponent->SetAttenuationRadius(Look.BurstRadius);
        Burst->SetLifeSpan(Look.BurstSeconds);
    }
}

void AShadowEnemy::ApplyArchetypeVisuals()
{
    const FShadowLook& Look = LookFor(Archetype);
    ApplyShadowColor(AttackTellMesh, TellColor, true);
    ShadowLight->SetAttenuationRadius(Look.LightRadius);
    ShadowLight->SetLightColor(BaseShadowColor);
    ShadowLight->SetIntensity(0.14f * Look.IdleLight);

    const FString Folder = FString::Printf(TEXT("/Game/LightWarrior/CharactersDimensionRepair/%s"), Look.ModelName);
    USkeletalMesh* Model = LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("%s/SK_LW_%s.SK_LW_%s"), *Folder, Look.ModelName, Look.ModelName));
    if (!Model || !GetMesh())
    {
        UE_LOG(LogTemp, Error, TEXT("LW_ENEMY_MODEL missing: %s/SK_LW_%s"), *Folder, Look.ModelName);
        return;
    }

    bUsingSkeletalEnemy = true;
    GetMesh()->SetSkeletalMesh(Model);
    GetMesh()->SetRelativeScale3D(FVector(Look.ModelScale));
    GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -88.0f));
    GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
    GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);

    auto LoadAnim = [&Folder, &Look](const TCHAR* AnimName) -> UAnimSequence*
    {
        return LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%s/A_LW_%s_%s.A_LW_%s_%s"), *Folder, Look.ModelName, AnimName, Look.ModelName, AnimName));
    };
    EnemyIdleAnim = LoadAnim(TEXT("Idle"));
    EnemyRunAnim = LoadAnim(TEXT("Run"));
    EnemyAttackAnim = LoadAnim(TEXT("Attack"));
    EnemyDeathAnim = LoadAnim(TEXT("Death"));

    CurrentEnemyLoopAnim = nullptr;
    PlayEnemyLoopAnim(EnemyIdleAnim);
}

void AShadowEnemy::UpdateEnemyAnimation(float DeltaSeconds)
{
    if (!bUsingSkeletalEnemy || bDying)
    {
        return;
    }

    if (EnemyAnimActionLockRemaining > 0.0f)
    {
        EnemyAnimActionLockRemaining -= DeltaSeconds;
        return;
    }

    // Displacement-based so locomotion reads even in headless capture runs.
    const FVector CurrentLocation = GetActorLocation();
    const float FrameSpeed = DeltaSeconds > UE_SMALL_NUMBER
        ? FVector::Dist2D(CurrentLocation, LastAnimSampleLocation) / DeltaSeconds
        : 0.0f;
    LastAnimSampleLocation = CurrentLocation;
    PlayEnemyLoopAnim(FrameSpeed > 40.0f ? EnemyRunAnim : EnemyIdleAnim);
}

void AShadowEnemy::PlayEnemyLoopAnim(UAnimSequence* Anim)
{
    if (!bUsingSkeletalEnemy || !Anim || CurrentEnemyLoopAnim == Anim || !GetMesh())
    {
        return;
    }

    CurrentEnemyLoopAnim = Anim;
    GetMesh()->PlayAnimation(Anim, true);
}

void AShadowEnemy::PlayEnemyActionAnim(UAnimSequence* Anim, float LockSeconds)
{
    if (!bUsingSkeletalEnemy || !Anim || bDying || !GetMesh())
    {
        return;
    }

    CurrentEnemyLoopAnim = nullptr;
    GetMesh()->PlayAnimation(Anim, false);
    EnemyAnimActionLockRemaining = LockSeconds;
}
