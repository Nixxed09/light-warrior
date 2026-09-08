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
#include "Engine/StaticMeshActor.h"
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

void ConfigureMeshPart(UStaticMeshComponent* MeshComponent, UStaticMesh* Mesh, const FVector& Location, const FRotator& Rotation, const FVector& Scale, const FLinearColor& Color)
{
    if (!MeshComponent)
    {
        return;
    }

    if (Mesh)
    {
        MeshComponent->SetStaticMesh(Mesh);
        MeshComponent->SetHiddenInGame(false);
        MeshComponent->SetVisibility(true, true);
        MeshComponent->SetRelativeLocation(Location);
        MeshComponent->SetRelativeRotation(Rotation);
        MeshComponent->SetRelativeScale3D(Scale);
        ApplyShadowColor(MeshComponent, Color, true);
        return;
    }

    MeshComponent->SetHiddenInGame(true);
    MeshComponent->SetVisibility(false, true);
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

    ShadowMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShadowMesh"));
    ShadowMesh->SetupAttachment(RootComponent);
    ShadowMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -25.0f));
    ShadowMesh->SetRelativeScale3D(FVector(0.85f, 0.85f, 0.85f));
    ShadowMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> ShadowMeshAsset(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (ShadowMeshAsset.Succeeded())
    {
        ShadowMesh->SetStaticMesh(ShadowMeshAsset.Object);
    }
    ApplyShadowColor(ShadowMesh, FLinearColor(0.08f, 0.015f, 0.16f), true);

    ShadowHeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShadowHeadMesh"));
    ShadowHeadMesh->SetupAttachment(RootComponent);
    ShadowHeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ShadowHeadMesh->SetHiddenInGame(true);

    ShadowAccentMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShadowAccentMesh"));
    ShadowAccentMesh->SetupAttachment(RootComponent);
    ShadowAccentMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ShadowAccentMesh->SetHiddenInGame(true);

    for (int32 DetailIndex = 0; DetailIndex < 16; ++DetailIndex)
    {
        UStaticMeshComponent* DetailMesh = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("ShadowDetail_%02d"), DetailIndex));
        DetailMesh->SetupAttachment(RootComponent);
        DetailMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        DetailMesh->SetCastShadow(false);
        DetailMesh->SetHiddenInGame(true);
        ShadowDetailMeshes.Add(DetailMesh);
    }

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
    ApplyArchetypeVisuals();
    Health = MaxHealth;
}

void AShadowEnemy::ConfigureArchetype(EShadowEnemyArchetype NewArchetype)
{
    Archetype = NewArchetype;

    switch (Archetype)
    {
    case EShadowEnemyArchetype::CorruptionSovereign:
        MaxHealth = 260.0f;
        ContactDamage = 24.0f;
        AttackRange = 315.0f;
        AttackCooldown = 4.2f;
        AttackWindupSeconds = 1.22f;
        GetCharacterMovement()->MaxWalkSpeed = 168.0f;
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
        ContactDamage = 7.0f;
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
    ApplyArchetypeVisuals();
    ApplySkeletalArchetype();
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

    const float AppliedDamage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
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
        Movement->MaxWalkSpeed = 245.0f; // enraged: faster than phase 1's 168
    }
    bAttackWindingUp = false;
    AttackWindupRemaining = 0.0f;
    AttackCooldownRemaining = 1.4f; // the pause IS the tell window
    AttackCooldown = 2.6f;          // then attacks come faster
    AttackWindupSeconds = 0.85f;
    ContactDamage = 30.0f;

    // Phase 2 tell reads differently on purpose: white-violet instead of pink.
    TellColor = FLinearColor(0.92f, 0.80f, 1.0f);
    ApplyShadowColor(ShadowMesh, FLinearColor(0.55f, 0.10f, 0.85f), true);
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
    const float DissolvePitch = Archetype == EShadowEnemyArchetype::CorruptionSovereign ? 0.62f : (Archetype == EShadowEnemyArchetype::Berserker ? 1.05f : 0.78f);
    ULightWarriorAudio::PlaySfx(this, ELightWarriorSfx::ShadowDissolve, GetActorLocation(), DissolvePitch);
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
    if (bDying)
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
    ShadowLight->SetIntensity(0.14f * (Archetype == EShadowEnemyArchetype::CorruptionSovereign ? 18500.0f : (Archetype == EShadowEnemyArchetype::Berserker ? 12000.0f : 8200.0f)));
}

void AShadowEnemy::PulseHitFeedback(float DurationSeconds)
{
    HitFeedbackRemaining = FMath::Max(0.05f, DurationSeconds);
    ApplyShadowColor(ShadowMesh, FLinearColor(0.72f, 0.18f, 1.0f), true);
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
    ShadowLight->SetIntensity(0.14f * (Archetype == EShadowEnemyArchetype::CorruptionSovereign ? 13800.0f : (Archetype == EShadowEnemyArchetype::Berserker ? 8800.0f : 6200.0f)));
}

void AShadowEnemy::FinishAttack(ALightWarriorCharacter* Player)
{
    bAttackWindingUp = false;
    AttackTellMesh->SetHiddenInGame(true);
    AttackCooldownRemaining = AttackCooldown;
    ShadowLight->SetLightColor(BaseShadowColor);
    ShadowLight->SetIntensity(0.14f * (Archetype == EShadowEnemyArchetype::CorruptionSovereign ? 3200.0f : (Archetype == EShadowEnemyArchetype::Berserker ? 2400.0f : 1800.0f)));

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

    // Enraged Sovereign: every strike also detonates a corruption shockwave
    // around the boss, so staying close costs extra unless the player dashes
    // out during the (white-violet) tell.
    if (Archetype == EShadowEnemyArchetype::CorruptionSovereign && SovereignPhase >= 2)
    {
        FLightWarriorVfx::SpawnAt(GetWorld(), TEXT("/Game/LightWarrior/VFX/NS_LW_CircleExpansion.NS_LW_CircleExpansion"), GetActorLocation() + FVector(0.0f, 0.0f, 30.0f), 1.5f);
        if (ShadowLight)
        {
            ShadowLight->SetLightColor(FLinearColor(0.92f, 0.70f, 1.0f));
            ShadowLight->SetIntensity(0.14f * (34000.0f));
        }
        if (Player)
        {
            const float ShockwaveRange = 430.0f;
            if (FVector::Dist2D(Player->GetActorLocation(), GetActorLocation()) <= ShockwaveRange)
            {
                if (UGameplayStatics::ApplyDamage(Player, 14.0f, GetController(), this, UDamageType::StaticClass()) > 0.0f)
                {
                    const FVector Away = (Player->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
                    Player->LaunchCharacter(Away * 620.0f + FVector(0.0f, 0.0f, 160.0f), true, true);
                }
            }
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
    const float MaxTellIntensity = Archetype == EShadowEnemyArchetype::CorruptionSovereign ? 18800.0f : (Archetype == EShadowEnemyArchetype::Berserker ? 13200.0f : 9200.0f);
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
    const float BaseScale = Archetype == EShadowEnemyArchetype::CorruptionSovereign ? 5.2f : (Archetype == EShadowEnemyArchetype::Berserker ? 3.8f : 2.2f);
    const float TellPulseScale = Archetype == EShadowEnemyArchetype::CorruptionSovereign ? 1.85f : (Archetype == EShadowEnemyArchetype::Berserker ? 1.35f : 0.85f);
    const float TellScale = BaseScale + Pulse * TellPulseScale + Alpha * 0.65f;
    AttackTellMesh->SetHiddenInGame(false);
    AttackTellMesh->SetRelativeScale3D(FVector(TellScale, TellScale, 0.03f));
    ShadowLight->SetLightColor(TellColor);
    const float MaxPreviewIntensity = Archetype == EShadowEnemyArchetype::CorruptionSovereign ? 21500.0f : (Archetype == EShadowEnemyArchetype::Berserker ? 14500.0f : 9800.0f);
    ShadowLight->SetIntensity(0.14f * (FMath::Lerp(6200.0f, MaxPreviewIntensity, Pulse)));

    if (PressurePreviewRemaining <= 0.0f)
    {
        bPressurePreviewActive = false;
        AttackTellMesh->SetHiddenInGame(true);
        ShadowLight->SetLightColor(BaseShadowColor);
        ShadowLight->SetIntensity(0.14f * (Archetype == EShadowEnemyArchetype::CorruptionSovereign ? 3200.0f : (Archetype == EShadowEnemyArchetype::Berserker ? 2200.0f : 1600.0f)));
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
        ApplyShadowColor(ShadowMesh, BaseShadowColor, true);
        ShadowLight->SetLightColor(BaseShadowColor);
        ShadowLight->SetIntensity(0.14f * (Archetype == EShadowEnemyArchetype::CorruptionSovereign ? 3200.0f : (Archetype == EShadowEnemyArchetype::Berserker ? 2200.0f : 1600.0f)));
    }
}

void AShadowEnemy::SpawnDeathBurst() const
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    // Niagara death burst replaces the scaled-mesh ring/core; the flash light
    // below stays either way.
    const float BurstScale = Archetype == EShadowEnemyArchetype::CorruptionSovereign ? 2.4f : (Archetype == EShadowEnemyArchetype::Berserker ? 1.7f : 1.2f);
    const bool bNiagaraBurst = FLightWarriorVfx::SpawnAt(World, TEXT("/Game/LightWarrior/VFX/NS_LW_DeathBurst.NS_LW_DeathBurst"), GetActorLocation(), BurstScale) != nullptr;
    if (bNiagaraBurst)
    {
        FActorSpawnParameters LightSpawnParams;
        LightSpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        APointLight* Burst = World->SpawnActor<APointLight>(GetActorLocation() + FVector(0.0f, 0.0f, 60.0f), FRotator::ZeroRotator, LightSpawnParams);
        if (Burst && Burst->PointLightComponent)
        {
            Burst->PointLightComponent->SetLightColor(BurstColor);
            Burst->PointLightComponent->SetIntensity(Archetype == EShadowEnemyArchetype::CorruptionSovereign ? 46000.0f : (Archetype == EShadowEnemyArchetype::Berserker ? 32000.0f : 22000.0f));
            Burst->PointLightComponent->SetAttenuationRadius(Archetype == EShadowEnemyArchetype::CorruptionSovereign ? 2900.0f : (Archetype == EShadowEnemyArchetype::Berserker ? 2100.0f : 1500.0f));
            Burst->SetLifeSpan(Archetype == EShadowEnemyArchetype::CorruptionSovereign ? 1.45f : (Archetype == EShadowEnemyArchetype::Berserker ? 1.15f : 0.95f));
        }
        return;
    }

    if (!World)
    {
        return;
    }

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    APointLight* Burst = World->SpawnActor<APointLight>(GetActorLocation() + FVector(0.0f, 0.0f, 120.0f), FRotator::ZeroRotator, SpawnParams);
    if (Burst && Burst->PointLightComponent)
    {
        Burst->PointLightComponent->SetLightColor(BurstColor);
        Burst->PointLightComponent->SetIntensity(Archetype == EShadowEnemyArchetype::CorruptionSovereign ? 46000.0f : (Archetype == EShadowEnemyArchetype::Berserker ? 32000.0f : 22000.0f));
        Burst->PointLightComponent->SetAttenuationRadius(Archetype == EShadowEnemyArchetype::CorruptionSovereign ? 2900.0f : (Archetype == EShadowEnemyArchetype::Berserker ? 2100.0f : 1500.0f));
        Burst->SetLifeSpan(Archetype == EShadowEnemyArchetype::CorruptionSovereign ? 1.45f : (Archetype == EShadowEnemyArchetype::Berserker ? 1.15f : 0.95f));
    }

    if (UStaticMesh* BurstRingMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/VFX/SM_SacredCircle_ExpansionPulse.SM_SacredCircle_ExpansionPulse")))
    {
        AStaticMeshActor* BurstRing = World->SpawnActor<AStaticMeshActor>(GetActorLocation() + FVector(0.0f, 0.0f, -72.0f), FRotator::ZeroRotator, SpawnParams);
        if (BurstRing)
        {
            BurstRing->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
            BurstRing->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            BurstRing->GetStaticMeshComponent()->SetCastShadow(false);
            BurstRing->GetStaticMeshComponent()->SetStaticMesh(BurstRingMesh);
            BurstRing->SetActorScale3D(FVector(Archetype == EShadowEnemyArchetype::CorruptionSovereign ? 8.8f : (Archetype == EShadowEnemyArchetype::Berserker ? 6.2f : 4.4f)));
#if WITH_EDITOR
            BurstRing->SetActorLabel(TEXT("LW_ShadowDeathBurstRing"));
#endif
            BurstRing->SetLifeSpan(Archetype == EShadowEnemyArchetype::CorruptionSovereign ? 1.45f : (Archetype == EShadowEnemyArchetype::Berserker ? 1.15f : 0.95f));
            ApplyShadowColor(BurstRing->GetStaticMeshComponent(), BurstColor, true);
        }
    }

    if (UStaticMesh* RuneNodeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/VFX/SM_SacredCircle_RuneNode_0.SM_SacredCircle_RuneNode_0")))
    {
        AStaticMeshActor* BurstCore = World->SpawnActor<AStaticMeshActor>(GetActorLocation() + FVector(0.0f, 0.0f, 62.0f), FRotator(0.0f, 0.0f, 25.0f), SpawnParams);
        if (BurstCore)
        {
            BurstCore->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
            BurstCore->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            BurstCore->GetStaticMeshComponent()->SetCastShadow(false);
            BurstCore->GetStaticMeshComponent()->SetStaticMesh(RuneNodeMesh);
            BurstCore->SetActorScale3D(FVector(Archetype == EShadowEnemyArchetype::CorruptionSovereign ? 18.0f : (Archetype == EShadowEnemyArchetype::Berserker ? 13.0f : 8.5f)));
#if WITH_EDITOR
            BurstCore->SetActorLabel(TEXT("LW_ShadowDeathBurstCore"));
#endif
            BurstCore->SetLifeSpan(Archetype == EShadowEnemyArchetype::CorruptionSovereign ? 1.28f : (Archetype == EShadowEnemyArchetype::Berserker ? 1.0f : 0.82f));
            ApplyShadowColor(BurstCore->GetStaticMeshComponent(), BurstColor, true);
        }
    }
}

void AShadowEnemy::ApplyArchetypeVisuals()
{
    for (UStaticMeshComponent* DetailMesh : ShadowDetailMeshes)
    {
        if (DetailMesh)
        {
            DetailMesh->SetHiddenInGame(true);
            DetailMesh->SetVisibility(false, true);
        }
    }

    if (Archetype == EShadowEnemyArchetype::CorruptionSovereign)
    {
        UStaticMesh* SovereignMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_CorruptionSovereign_Torso.SM_LW_CorruptionSovereign_Torso"));
        if (SovereignMesh)
        {
            const FVector SovereignPartLocation(0.0f, 0.0f, -12.0f);
            const FRotator SovereignPartRotation(0.0f, -90.0f, 0.0f);
            const FVector SovereignPartScale(1.35f, 1.35f, 1.35f);

            ShadowMesh->SetStaticMesh(SovereignMesh);
            ShadowMesh->SetRelativeLocation(SovereignPartLocation);
            ShadowMesh->SetRelativeRotation(SovereignPartRotation);
            ShadowMesh->SetRelativeScale3D(SovereignPartScale);
            ConfigureMeshPart(
                ShadowHeadMesh,
                LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_CorruptionSovereign_Head.SM_LW_CorruptionSovereign_Head")),
                FVector(0.0f, 0.0f, 38.0f),
                SovereignPartRotation,
                SovereignPartScale,
                FLinearColor(0.075f, 0.0f, 0.14f));
            ConfigureMeshPart(
                ShadowAccentMesh,
                LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_CorruptionSovereign_EyeCenter.SM_LW_CorruptionSovereign_EyeCenter")),
                SovereignPartLocation,
                SovereignPartRotation,
                SovereignPartScale,
                TellColor);

            const FLinearColor ArmorColor(0.105f, 0.005f, 0.12f);
            const FLinearColor RuneColor(1.0f, 0.05f, 0.35f);
            const FLinearColor EyeColor(1.0f, 0.18f, 0.72f);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(0) ? ShadowDetailMeshes[0].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_CorruptionSovereign_ChestPlate.SM_LW_CorruptionSovereign_ChestPlate")), SovereignPartLocation, SovereignPartRotation, SovereignPartScale, ArmorColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(1) ? ShadowDetailMeshes[1].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_CorruptionSovereign_Belt.SM_LW_CorruptionSovereign_Belt")), SovereignPartLocation, SovereignPartRotation, SovereignPartScale, ArmorColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(2) ? ShadowDetailMeshes[2].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_CorruptionSovereign_CrownCenter.SM_LW_CorruptionSovereign_CrownCenter")), SovereignPartLocation, SovereignPartRotation, SovereignPartScale, ArmorColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(3) ? ShadowDetailMeshes[3].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_CorruptionSovereign_CrownRing.SM_LW_CorruptionSovereign_CrownRing")), SovereignPartLocation, SovereignPartRotation, SovereignPartScale, ArmorColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(4) ? ShadowDetailMeshes[4].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_CorruptionSovereign_CrownTine_0.SM_LW_CorruptionSovereign_CrownTine_0")), SovereignPartLocation, SovereignPartRotation, SovereignPartScale, ArmorColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(5) ? ShadowDetailMeshes[5].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_CorruptionSovereign_CrownTine_3.SM_LW_CorruptionSovereign_CrownTine_3")), SovereignPartLocation, SovereignPartRotation, SovereignPartScale, ArmorColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(6) ? ShadowDetailMeshes[6].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_CorruptionSovereign_Pauldron_L.SM_LW_CorruptionSovereign_Pauldron_L")), SovereignPartLocation, SovereignPartRotation, SovereignPartScale, ArmorColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(7) ? ShadowDetailMeshes[7].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_CorruptionSovereign_Pauldron_R.SM_LW_CorruptionSovereign_Pauldron_R")), SovereignPartLocation, SovereignPartRotation, SovereignPartScale, ArmorColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(8) ? ShadowDetailMeshes[8].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_CorruptionSovereign_Eye_L.SM_LW_CorruptionSovereign_Eye_L")), SovereignPartLocation, SovereignPartRotation, SovereignPartScale, EyeColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(9) ? ShadowDetailMeshes[9].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_CorruptionSovereign_Eye_R.SM_LW_CorruptionSovereign_Eye_R")), SovereignPartLocation, SovereignPartRotation, SovereignPartScale, EyeColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(10) ? ShadowDetailMeshes[10].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_CorruptionSovereign_ChestRune.SM_LW_CorruptionSovereign_ChestRune")), SovereignPartLocation, SovereignPartRotation, SovereignPartScale, RuneColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(11) ? ShadowDetailMeshes[11].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_CorruptionSovereign_PhaseOrb_0.SM_LW_CorruptionSovereign_PhaseOrb_0")), SovereignPartLocation, SovereignPartRotation, SovereignPartScale, RuneColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(12) ? ShadowDetailMeshes[12].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_CorruptionSovereign_Gauntlet_L.SM_LW_CorruptionSovereign_Gauntlet_L")), SovereignPartLocation, SovereignPartRotation, SovereignPartScale, RuneColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(13) ? ShadowDetailMeshes[13].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_CorruptionSovereign_Gauntlet_R.SM_LW_CorruptionSovereign_Gauntlet_R")), SovereignPartLocation, SovereignPartRotation, SovereignPartScale, RuneColor);
        }
        else
        {
            ShadowMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -20.0f));
            ShadowMesh->SetRelativeScale3D(FVector(1.7f, 1.35f, 2.25f));
            ShadowHeadMesh->SetHiddenInGame(true);
            ShadowAccentMesh->SetHiddenInGame(true);
        }
        AttackTellMesh->SetRelativeScale3D(FVector(0.01f, 0.01f, 0.02f));
        ShadowLight->SetAttenuationRadius(1080.0f);
        ShadowLabel->SetText(FText::FromString(TEXT("SOVEREIGN")));
        ShadowLabel->SetTextRenderColor(FColor(255, 58, 160));
        ShadowLabel->SetWorldSize(76.0f);
        ShadowLabel->SetRelativeLocation(FVector(0.0f, 0.0f, 122.0f));
    }
    else if (Archetype == EShadowEnemyArchetype::Berserker)
    {
        UStaticMesh* BerserkerMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_Berserker_Torso.SM_LW_Berserker_Torso"));
        if (!BerserkerMesh)
        {
            BerserkerMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_Berserker_Torso.SM_Berserker_Torso"));
        }
        if (!BerserkerMesh)
        {
            BerserkerMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_Berserker_ChestPlate.SM_Berserker_ChestPlate"));
        }
        if (BerserkerMesh)
        {
            ShadowMesh->SetStaticMesh(BerserkerMesh);
            ShadowMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -58.0f));
            ShadowMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
            ShadowMesh->SetRelativeScale3D(FVector(58.0f, 58.0f, 58.0f));
            ConfigureMeshPart(
                ShadowHeadMesh,
                LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_Berserker_Head.SM_LW_Berserker_Head")),
                FVector(0.0f, 0.0f, 72.0f),
                FRotator(0.0f, -90.0f, 0.0f),
                FVector(58.0f, 58.0f, 58.0f),
                FLinearColor(0.10f, 0.005f, 0.12f));
            ConfigureMeshPart(
                ShadowAccentMesh,
                LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_Berserker_ChargeCore.SM_LW_Berserker_ChargeCore")),
                FVector(0.0f, 0.0f, -58.0f),
                FRotator(0.0f, -90.0f, 0.0f),
                FVector(58.0f, 58.0f, 58.0f),
                TellColor);

            const FVector BerserkerPartLocation(0.0f, 0.0f, -58.0f);
            const FRotator BerserkerPartRotation(0.0f, -90.0f, 0.0f);
            const FVector BerserkerPartScale(58.0f, 58.0f, 58.0f);
            const FLinearColor ArmorColor(0.17f, 0.015f, 0.10f);
            const FLinearColor EyeColor(1.0f, 0.08f, 0.22f);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(0) ? ShadowDetailMeshes[0].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_Berserker_Pauldron_L.SM_LW_Berserker_Pauldron_L")), BerserkerPartLocation, BerserkerPartRotation, BerserkerPartScale, ArmorColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(1) ? ShadowDetailMeshes[1].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_Berserker_Pauldron_R.SM_LW_Berserker_Pauldron_R")), BerserkerPartLocation, BerserkerPartRotation, BerserkerPartScale, ArmorColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(2) ? ShadowDetailMeshes[2].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_Berserker_Fist_L.SM_LW_Berserker_Fist_L")), BerserkerPartLocation, BerserkerPartRotation, BerserkerPartScale, TellColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(3) ? ShadowDetailMeshes[3].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_Berserker_Fist_R.SM_LW_Berserker_Fist_R")), BerserkerPartLocation, BerserkerPartRotation, BerserkerPartScale, TellColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(4) ? ShadowDetailMeshes[4].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_Berserker_Horn_L.SM_LW_Berserker_Horn_L")), BerserkerPartLocation, BerserkerPartRotation, BerserkerPartScale, ArmorColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(5) ? ShadowDetailMeshes[5].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_Berserker_Horn_R.SM_LW_Berserker_Horn_R")), BerserkerPartLocation, BerserkerPartRotation, BerserkerPartScale, ArmorColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(6) ? ShadowDetailMeshes[6].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_Berserker_Eye_L.SM_LW_Berserker_Eye_L")), BerserkerPartLocation, BerserkerPartRotation, BerserkerPartScale, EyeColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(7) ? ShadowDetailMeshes[7].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_Berserker_Eye_R.SM_LW_Berserker_Eye_R")), BerserkerPartLocation, BerserkerPartRotation, BerserkerPartScale, EyeColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(8) ? ShadowDetailMeshes[8].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_Berserker_BackSpike_0.SM_LW_Berserker_BackSpike_0")), BerserkerPartLocation, BerserkerPartRotation, BerserkerPartScale, ArmorColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(9) ? ShadowDetailMeshes[9].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_Berserker_BackSpike_1.SM_LW_Berserker_BackSpike_1")), BerserkerPartLocation, BerserkerPartRotation, BerserkerPartScale, ArmorColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(10) ? ShadowDetailMeshes[10].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_Berserker_ShoulderSpike_L.SM_LW_Berserker_ShoulderSpike_L")), BerserkerPartLocation, BerserkerPartRotation, BerserkerPartScale, ArmorColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(11) ? ShadowDetailMeshes[11].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_Berserker_ShoulderSpike_R.SM_LW_Berserker_ShoulderSpike_R")), BerserkerPartLocation, BerserkerPartRotation, BerserkerPartScale, ArmorColor);
        }
        else
        {
            ShadowMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -10.0f));
            ShadowMesh->SetRelativeScale3D(FVector(1.35f, 1.05f, 1.85f));
            ShadowHeadMesh->SetHiddenInGame(true);
            ShadowAccentMesh->SetHiddenInGame(true);
        }
        AttackTellMesh->SetRelativeScale3D(FVector(0.01f, 0.01f, 0.02f));
        ShadowLight->SetAttenuationRadius(780.0f);
        ShadowLabel->SetText(FText::FromString(TEXT("BERSERKER")));
        ShadowLabel->SetTextRenderColor(FColor(255, 90, 130));
        ShadowLabel->SetWorldSize(68.0f);
        ShadowLabel->SetRelativeLocation(FVector(0.0f, 0.0f, 150.0f));
    }
    else
    {
        UStaticMesh* ImpMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_ShadowImp_Torso.SM_LW_ShadowImp_Torso"));
        if (!ImpMesh)
        {
            ImpMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_ShadowImp_Hyper3D.SM_LW_ShadowImp_Hyper3D"));
        }
        if (ImpMesh)
        {
            ShadowMesh->SetStaticMesh(ImpMesh);
            ShadowMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -42.0f));
            ShadowMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
            ShadowMesh->SetRelativeScale3D(FVector(42.0f, 42.0f, 42.0f));
            ConfigureMeshPart(
                ShadowHeadMesh,
                LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_ShadowImp_Head.SM_LW_ShadowImp_Head")),
                FVector(0.0f, 0.0f, 42.0f),
                FRotator(0.0f, -90.0f, 0.0f),
                FVector(42.0f, 42.0f, 42.0f),
                FLinearColor(0.10f, 0.02f, 0.18f));
            ConfigureMeshPart(
                ShadowAccentMesh,
                LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_ShadowImp_TellOrb.SM_LW_ShadowImp_TellOrb")),
                FVector(0.0f, 0.0f, -42.0f),
                FRotator(0.0f, -90.0f, 0.0f),
                FVector(42.0f, 42.0f, 42.0f),
                TellColor);

            const FVector ImpPartLocation(0.0f, 0.0f, -42.0f);
            const FRotator ImpPartRotation(0.0f, -90.0f, 0.0f);
            const FVector ImpPartScale(42.0f, 42.0f, 42.0f);
            const FLinearColor DetailColor(0.13f, 0.025f, 0.22f);
            const FLinearColor EyeColor(0.90f, 0.16f, 1.0f);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(0) ? ShadowDetailMeshes[0].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_ShadowImp_Arm_L.SM_LW_ShadowImp_Arm_L")), ImpPartLocation, ImpPartRotation, ImpPartScale, DetailColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(1) ? ShadowDetailMeshes[1].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_ShadowImp_Arm_R.SM_LW_ShadowImp_Arm_R")), ImpPartLocation, ImpPartRotation, ImpPartScale, DetailColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(2) ? ShadowDetailMeshes[2].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_ShadowImp_Claw_L.SM_LW_ShadowImp_Claw_L")), ImpPartLocation, ImpPartRotation, ImpPartScale, TellColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(3) ? ShadowDetailMeshes[3].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_ShadowImp_Claw_R.SM_LW_ShadowImp_Claw_R")), ImpPartLocation, ImpPartRotation, ImpPartScale, TellColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(4) ? ShadowDetailMeshes[4].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_ShadowImp_Foot_L.SM_LW_ShadowImp_Foot_L")), ImpPartLocation, ImpPartRotation, ImpPartScale, DetailColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(5) ? ShadowDetailMeshes[5].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_ShadowImp_Foot_R.SM_LW_ShadowImp_Foot_R")), ImpPartLocation, ImpPartRotation, ImpPartScale, DetailColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(6) ? ShadowDetailMeshes[6].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_ShadowImp_Horn_L.SM_LW_ShadowImp_Horn_L")), ImpPartLocation, ImpPartRotation, ImpPartScale, DetailColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(7) ? ShadowDetailMeshes[7].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_ShadowImp_Horn_R.SM_LW_ShadowImp_Horn_R")), ImpPartLocation, ImpPartRotation, ImpPartScale, DetailColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(8) ? ShadowDetailMeshes[8].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_ShadowImp_Eye_L.SM_LW_ShadowImp_Eye_L")), ImpPartLocation, ImpPartRotation, ImpPartScale, EyeColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(9) ? ShadowDetailMeshes[9].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_ShadowImp_Eye_R.SM_LW_ShadowImp_Eye_R")), ImpPartLocation, ImpPartRotation, ImpPartScale, EyeColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(10) ? ShadowDetailMeshes[10].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_ShadowImp_Tail.SM_LW_ShadowImp_Tail")), ImpPartLocation, ImpPartRotation, ImpPartScale, DetailColor);
            ConfigureMeshPart(ShadowDetailMeshes.IsValidIndex(11) ? ShadowDetailMeshes[11].Get() : nullptr, LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Enemies/SM_LW_ShadowImp_ChestSpike.SM_LW_ShadowImp_ChestSpike")), ImpPartLocation, ImpPartRotation, ImpPartScale, TellColor);
        }
        else
        {
            ShadowMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -36.0f));
            ShadowMesh->SetRelativeScale3D(FVector(0.66f, 0.66f, 0.92f));
            ShadowHeadMesh->SetHiddenInGame(true);
            ShadowAccentMesh->SetHiddenInGame(true);
        }
        AttackTellMesh->SetRelativeScale3D(FVector(0.01f, 0.01f, 0.02f));
        ShadowLight->SetAttenuationRadius(520.0f);
        ShadowLabel->SetText(FText::FromString(TEXT("IMP")));
        ShadowLabel->SetTextRenderColor(FColor(206, 92, 255));
        ShadowLabel->SetWorldSize(58.0f);
        ShadowLabel->SetRelativeLocation(FVector(0.0f, 0.0f, 130.0f));
    }

    ApplyShadowColor(ShadowMesh, BaseShadowColor, true);
    ApplyShadowColor(AttackTellMesh, TellColor, true);
    ShadowLight->SetLightColor(BaseShadowColor);
    ShadowLight->SetIntensity(0.14f * (Archetype == EShadowEnemyArchetype::CorruptionSovereign ? 3200.0f : (Archetype == EShadowEnemyArchetype::Berserker ? 2200.0f : 1600.0f)));
}

void AShadowEnemy::ApplySkeletalArchetype()
{
    // The Corruption Sovereign has no rig yet and keeps its blockout build.
    const TCHAR* CharacterName = nullptr;
    switch (Archetype)
    {
    case EShadowEnemyArchetype::ShadowImp:
        CharacterName = TEXT("ShadowImp");
        break;
    case EShadowEnemyArchetype::Berserker:
        CharacterName = TEXT("Berserker");
        break;
    default:
        return;
    }

    const FString Folder = FString::Printf(TEXT("/Game/LightWarrior/CharactersDimensionRepair/%s"), CharacterName);
    USkeletalMesh* SkelMesh = LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("%s/SK_LW_%s.SK_LW_%s"), *Folder, CharacterName, CharacterName));
    if (!SkelMesh || !GetMesh())
    {
        return;
    }

    bUsingSkeletalEnemy = true;
    GetMesh()->SetSkeletalMesh(SkelMesh);
    GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -88.0f));
    GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
    GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);

    auto LoadAnim = [&Folder, CharacterName](const TCHAR* AnimName) -> UAnimSequence*
    {
        return LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%s/A_LW_%s_%s.A_LW_%s_%s"), *Folder, CharacterName, AnimName, CharacterName, AnimName));
    };
    EnemyIdleAnim = LoadAnim(TEXT("Idle"));
    EnemyRunAnim = LoadAnim(TEXT("Run"));
    EnemyAttackAnim = LoadAnim(TEXT("Attack"));
    EnemyDeathAnim = LoadAnim(TEXT("Death"));

    // The skeletal body replaces the blockout part assembly; keep the attack
    // tell, light, and label.
    const TArray<UStaticMeshComponent*> LegacyParts = { ShadowMesh, ShadowHeadMesh, ShadowAccentMesh };
    for (UStaticMeshComponent* Part : LegacyParts)
    {
        if (Part)
        {
            Part->SetHiddenInGame(true);
            Part->SetVisibility(false, true);
        }
    }
    for (UStaticMeshComponent* Detail : ShadowDetailMeshes)
    {
        if (Detail)
        {
            Detail->SetHiddenInGame(true);
            Detail->SetVisibility(false, true);
        }
    }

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
