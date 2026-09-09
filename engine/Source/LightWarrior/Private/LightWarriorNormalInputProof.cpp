#include "LightWarriorNormalInputProof.h"

#include "Engine/World.h"
#include "Components/CapsuleComponent.h"
#include "Engine/OverlapResult.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "Kismet/GameplayStatics.h"
#include "LightWarriorCharacter.h"
#include "LightWarriorGameMode.h"
#include "LightWell.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "ShadowEnemy.h"
#include "ThunderHammerTemple.h"

bool ULightWarriorNormalInputProof::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type == EWorldType::Game || Type == EWorldType::PIE;
}

TStatId ULightWarriorNormalInputProof::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(ULightWarriorNormalInputProof, STATGROUP_Tickables);
}

void ULightWarriorNormalInputProof::Tick(float DeltaSeconds)
{
    FString Scenario;
    FParse::Value(FCommandLine::Get(), TEXT("LWScenario="), Scenario);
    FString CombatProbe;
    FParse::Value(FCommandLine::Get(), TEXT("LWCombatProbe="), CombatProbe);
    if (!FParse::Param(FCommandLine::Get(), TEXT("LWAutoCapture")) || Scenario != TEXT("normal-input")) return;
    UWorld* World = GetWorld();
    APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
    ALightWarriorCharacter* Hero = World ? Cast<ALightWarriorCharacter>(UGameplayStatics::GetPlayerCharacter(World, 0)) : nullptr;
    ALightWarriorGameMode* Mode = World ? Cast<ALightWarriorGameMode>(World->GetAuthGameMode()) : nullptr;
    if (!PC || !Hero || !Mode || World->GetTimeSeconds() < 1.0f) return;
    if (!bHealingFeedbackCaptured && Hero->GetHealingFeedbackRemaining() > 0.0f)
    {
        FString Shot;
        if (FParse::Value(FCommandLine::Get(), TEXT("LWShot="), Shot) && !Shot.IsEmpty())
        {
            bHealingFeedbackCaptured = true;
            FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::GetPath(Shot), FPaths::GetBaseFilename(Shot) + TEXT("-healing.png")), true, false);
            UE_LOG(LogTemp, Display, TEXT("LW_HEALING_CAPTURE restored=%.0f health=%.0f"), Hero->GetLastHealingAmount(), Hero->GetHealth());
        }
    }
    // Capture an observed phase-two tell, not a guessed elapsed-time frame.
    // This observes the real fight and only writes an image, never gameplay state.
    if (!bBossTellCaptured)
    {
        const AShadowEnemy* Boss = Mode->GetSanctuaryBoss();
        if (Boss && !Boss->IsDying() && Boss->GetSovereignPhase() >= 2 && Boss->IsAttackWindingUp())
        {
            FString Shot;
            if (FParse::Value(FCommandLine::Get(), TEXT("LWShot="), Shot) && !Shot.IsEmpty())
            {
                bBossTellCaptured = true;
                const FString Path = FPaths::Combine(FPaths::GetPath(Shot), FPaths::GetBaseFilename(Shot) + TEXT("-boss-tell.png"));
                FScreenshotRequest::RequestScreenshot(Path, true, false);
                UE_LOG(LogTemp, Display, TEXT("LW_BOSS_TELL_CAPTURE phase=2 health=%.3f radius=%.0f path=%s"), Boss->GetHealthPercent(), Boss->GetAttackRadius(), *Path);
            }
        }
    }
    const auto Device = IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
    auto Move = [this, PC, Device](float Forward, float Right) {
        const FKey Keys[] = { EKeys::W, EKeys::S, EKeys::D, EKeys::A };
        const bool Held[] = {Forward > 0.35f, Forward < -0.35f, Right > 0.35f, Right < -0.35f};
        for (int32 Index = 0; Index < 4; ++Index)
        {
            if (Held[Index] != MoveHeld[Index])
            {
                PC->InputKey(FInputKeyEventArgs::CreateSimulated(Keys[Index], Held[Index] ? IE_Pressed : IE_Released, Held[Index] ? 1.0f : 0.0f, -1, Device));
                MoveHeld[Index] = Held[Index];
            }
        }
    };
    auto Attack = [PC, Device](bool Pressed) {
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton, Pressed ? IE_Pressed : IE_Released, Pressed ? 1.0f : 0.0f, -1, Device));
    };
    if (bAttackHeld && (CombatProbe != TEXT("hold") || World->GetTimeSeconds() >= 3.0f)) { Attack(false); bAttackHeld = false; }
    if (bDashHeld)
    {
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftShift, IE_Released, 0.0f, -1, Device));
        bDashHeld = false;
    }
    if (bFinished) { Move(0.0f, 0.0f); return; }

    const float Now = World->GetTimeSeconds();
    const FVector Location = Hero->GetActorLocation();
    if (!bStarted)
    {
        bStarted = true;
        LastLocation = Location;
        LastMotion = Now;
        if (const auto* Boom = Hero->FindComponentByClass<USpringArmComponent>())
            InitialCameraYaw = Boom->GetComponentRotation().Yaw;
        UE_LOG(LogTemp, Display, TEXT("LW_NORMAL_INPUT_START entry=gameplay persistence=disabled driver=device-events-only"));
        UE_LOG(LogTemp, Display, TEXT("LW_COMBAT_PROBE profile=%s"), *CombatProbe);
    }
    const float Movement = FVector::Dist2D(Location, LastLocation);
    DistanceTravelled += Movement;
    LastLocation = Location;
    if (Movement > 0.5f) LastMotion = Now;
    if (Mode->GetRunState() != ELightWarriorRunState::Running)
    {
        bFinished = true;
        Move(0.0f, 0.0f);
        UE_LOG(LogTemp, Display, TEXT("LW_NORMAL_INPUT_END state=%d distance=%.1f samples=%d health=%.1f"),
            static_cast<int32>(Mode->GetRunState()), DistanceTravelled, InputSamples, Hero->GetHealth());
        return;
    }

    if (CombatProbe == TEXT("hold"))
    {
        Move(0.0f, 0.0f);
        if (Now < 3.0f && !bAttackHeld)
        {
            Attack(true);
            bAttackHeld = true;
            UE_LOG(LogTemp, Display, TEXT("LW_HOLD_INPUT_BEGIN t=%.2f"), Now);
        }
        if (Now >= 4.0f)
        {
            bFinished = true;
            UE_LOG(LogTemp, Display, TEXT("LW_HOLD_INPUT_END held=2s released=1s; inspect strike timestamps"));
        }
        return;
    }

    if (CombatProbe == TEXT("straight"))
    {
        // Open-loop input: briefly move diagonally to turn the body, then hold W.
        // No camera corrections or nav steering can hide a camera/body feedback bug.
        if (const auto* Boom = Hero->FindComponentByClass<USpringArmComponent>())
            MaxCameraYawDrift = FMath::Max(MaxCameraYawDrift,
                FMath::Abs(FMath::FindDeltaAngleDegrees(InitialCameraYaw, Boom->GetComponentRotation().Yaw)));
        if (Now < 2.6f) { Move(1.0f, Now < 1.5f ? 1.0f : 0.0f); ++InputSamples; }
        else
        {
            Move(0.0f, 0.0f);
            bFinished = true;
            if (MaxCameraYawDrift > 0.1f || DistanceTravelled < 150.0f)
            {
                UE_LOG(LogTemp, Error, TEXT("LW_STRAIGHT_MOVEMENT_FAIL camera_drift=%.3f distance=%.1f"), MaxCameraYawDrift, DistanceTravelled);
            }
            else
            {
                UE_LOG(LogTemp, Display, TEXT("LW_STRAIGHT_MOVEMENT_PASS camera_drift=%.3f distance=%.1f samples=%d"), MaxCameraYawDrift, DistanceTravelled, InputSamples);
            }
        }
        return;
    }

    if (CombatProbe == TEXT("passive"))
    {
        Move(0.0f, 0.0f);
        return; // Natural enemy pressure only; no synthetic damage or staging.
    }

    // Select the nearest unfinished objective from observed world state.
    // Holding inside a well ends when the real purification does, never on a script timer.
    AActor* Target = nullptr;
    float Nearest = TNumericLimits<float>::Max();
    int32 Purified = 0;
    bool bInsideWell = false;
    bool bWellContested = false;
    for (TActorIterator<ALightWell> It(World); It; ++It)
    {
        if (It->IsPurified()) { ++Purified; continue; }
        const float Distance = FVector::Dist2D(Location, It->GetActorLocation());
        if (Distance < Nearest) { Nearest = Distance; Target = *It; bInsideWell = It->IsBeingPurified(); bWellContested = It->IsContested(); }
    }
    if (!Target)
    {
        for (TActorIterator<AThunderHammerTemple> It(World); It; ++It)
        {
            if (!It->IsActivated()) { Target = *It; break; }
        }
    }
    AShadowEnemy* Threat = nullptr;
    float ThreatDistance = TNumericLimits<float>::Max();
    for (TActorIterator<AShadowEnemy> It(World); It; ++It)
    {
        if (It->IsDying()) continue;
        const float Distance = FVector::Dist2D(Location, It->GetActorLocation());
        if (Distance < ThreatDistance) { Threat = *It; ThreatDistance = Distance; }
    }
    if (!Target && Threat) Target = Threat;
    // Contested wells require actual combat, not standing facing the entry route.
    // Observe a nearby defender and approach through WASD, which turns the hero.
    // No facing/position/health/objective assignment or forced attack result.
    if (bInsideWell && bWellContested && Threat)
    {
        Target = Threat;
        // Near does not mean facing the defender. Keep issuing directional
        // movement until real character rotation faces it; never assign yaw.
        const FVector ToThreat = (Threat->GetActorLocation() - Location).GetSafeNormal2D();
        bInsideWell = ThreatDistance < 125.0f && FVector::DotProduct(Hero->GetActorForwardVector(), ToThreat) > 0.7f;
    }
    if (Threat && ThreatDistance < 320.0f) LastMotion = Now; // contact combat is not a navigation stall
    if (CombatProbe == TEXT("dodge") && Now - LastDash >= 0.60f)
    {
        for (TActorIterator<AShadowEnemy> It(World); It; ++It)
        {
            if (It->IsDying() || !It->IsAttackWindingUp() || It->GetAttackWindupRemaining() > 0.10f) continue;
            if (FVector::Dist2D(Location, It->GetActorLocation()) > It->GetAttackRadius() + 60.0f) continue;
            PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftShift, IE_Pressed, 1.0f, -1, Device));
            bDashHeld = true;
            LastDash = Now;
            UE_LOG(LogTemp, Display, TEXT("LW_NORMAL_INPUT_DODGE t=%.2f"), Now);
            break;
        }
    }
    if (Threat && ThreatDistance < 320.0f && Now - LastAttack >= 0.6f)
    {
        Attack(true);
        bAttackHeld = true;
        LastAttack = Now;
        UE_LOG(LogTemp, Display, TEXT("LW_NORMAL_INPUT_ATTACK t=%.2f target_distance=%.1f"), Now, ThreatDistance);
    }
    if (Target && !bInsideWell)
    {
        // Navigation is observation/planning only. The resulting path still has
        // to be walked through player controls and character collision.
        if (Now - LastPathQuery >= 0.6f)
        {
            LastPathQuery = Now;
            PathPoints.Reset();
            PathIndex = 1;
            if (UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(World, Location, Target->GetActorLocation(), Hero))
            {
                if (Path->IsValid() && !Path->IsPartial()) PathPoints = Path->PathPoints;
            }
        }
        while (PathPoints.IsValidIndex(PathIndex) && FVector::Dist2D(Location, PathPoints[PathIndex]) < 65.0f) ++PathIndex;
        const FVector Aim = PathPoints.IsValidIndex(PathIndex) ? PathPoints[PathIndex] : Target->GetActorLocation();
        const FVector Direction = (Aim - Location).GetSafeNormal2D();
        const USpringArmComponent* Boom = Hero->FindComponentByClass<USpringArmComponent>();
        const FRotator Yaw(0.0f, Boom ? Boom->GetComponentRotation().Yaw : Hero->GetActorRotation().Yaw, 0.0f);
        Move(FVector::DotProduct(Direction, Yaw.Vector()), FVector::DotProduct(Direction, FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y)));
        ++InputSamples;
        if (Now - LastMotion > 5.0f)
        {
            bFinished = true;
            Move(0.0f, 0.0f);
            UE_LOG(LogTemp, Error, TEXT("LW_NORMAL_INPUT_STALLED target=%s distance=%.1f; no collision bypass attempted"), *Target->GetName(), FVector::Dist2D(Location, Target->GetActorLocation()));
            TArray<FOverlapResult> Overlaps;
            FCollisionQueryParams Query(SCENE_QUERY_STAT(NormalInputSpawnAudit), false, Hero);
            World->OverlapMultiByChannel(Overlaps, Location, FQuat::Identity, ECC_Pawn,
                FCollisionShape::MakeCapsule(Hero->GetCapsuleComponent()->GetScaledCapsuleRadius(), Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), Query);
            for (const FOverlapResult& Overlap : Overlaps)
            {
                if (Overlap.bBlockingHit && Overlap.GetActor())
                    UE_LOG(LogTemp, Error, TEXT("LW_NORMAL_INPUT_BLOCKER actor=%s component=%s bounds=%s"), *Overlap.GetActor()->GetName(), *GetNameSafe(Overlap.GetComponent()), *Overlap.GetActor()->GetComponentsBoundingBox().ToString());
            }
        }
    }
    else { LastMotion = Now; Move(0.0f, 0.0f); }
    if (Now - LastSample >= 1.0f)
    {
        LastSample = Now;
        UE_LOG(LogTemp, Display, TEXT("LW_NORMAL_INPUT_SAMPLE t=%.2f x=%.1f y=%.1f health=%.1f wells=%d input_samples=%d distance=%.1f inside_well=%d"),
            Now, Location.X, Location.Y, Hero->GetHealth(), Purified, InputSamples, DistanceTravelled, bInsideWell ? 1 : 0);
    }
}
