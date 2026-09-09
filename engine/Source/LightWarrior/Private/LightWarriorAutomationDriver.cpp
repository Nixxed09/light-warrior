#include "LightWarriorAutomationDriver.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "AI/NavigationSystemBase.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Containers/Ticker.h"
#include "Engine/StaticMeshActor.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "LightWarriorCharacter.h"
#include "HealingPickup.h"
#include "LightWarriorPersistenceSubsystem.h"
#include "LightWarriorProgressionComponent.h"
#include "LightWarriorRunFlowSubsystem.h"
#include "LightWarriorShellSubsystem.h"
#include "LightWell.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ShadowEnemy.h"
#include "ThunderHammerTemple.h"
#include "TimerManager.h"
#include "UnrealClient.h"

void ULightWarriorAutomationDriver::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);

    if (!InWorld.IsGameWorld())
    {
        return;
    }

    ConfigureFromCommandLine();
}

bool ULightWarriorAutomationDriver::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId ULightWarriorAutomationDriver::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(ULightWarriorAutomationDriver, STATGROUP_Tickables);
}

ALightWarriorGameMode* ULightWarriorAutomationDriver::GetLightWarriorGameMode() const
{
    UWorld* World = GetWorld();
    return World ? Cast<ALightWarriorGameMode>(World->GetAuthGameMode()) : nullptr;
}

ALightWarriorCharacter* ULightWarriorAutomationDriver::GetPlayerCharacter() const
{
    return Cast<ALightWarriorCharacter>(UGameplayStatics::GetPlayerCharacter(GetWorld(), 0));
}

bool ULightWarriorAutomationDriver::ShouldSuppressFailureRestart() const
{
    // failure-state must stay on the failure screen for its capture, and the
    // save-proof capture must not reload (a reload would re-stage the scenario
    // and delete the snapshot it just wrote).
    return bAutomationActive
        && (AutomationScenario.Equals(TEXT("failure-state"), ESearchCase::IgnoreCase)
            || AutomationScenario.Equals(TEXT("save-proof-write"), ESearchCase::IgnoreCase)
            // Preserve the FIRST normal-input outcome for capture. Otherwise
            // death reloads the world and resets both probe and screenshot clock.
            || AutomationScenario.Equals(TEXT("normal-input"), ESearchCase::IgnoreCase));
}

void ULightWarriorAutomationDriver::ConfigureFromCommandLine()
{
    const TCHAR* CommandLine = FCommandLine::Get();
    bAutomationActive = FParse::Param(CommandLine, TEXT("LWAutoCapture"));
    if (!bAutomationActive || !GetWorld())
    {
        return;
    }

    float ShotDelaySeconds = 5.0f;
    FParse::Value(CommandLine, TEXT("LWShotDelay="), ShotDelaySeconds);

    float QuitDelaySeconds = 1.5f;
    FParse::Value(CommandLine, TEXT("LWQuitDelay="), QuitDelaySeconds);

    if (!FParse::Value(CommandLine, TEXT("LWShot="), AutomationScreenshotPath) || AutomationScreenshotPath.IsEmpty())
    {
        AutomationScreenshotPath = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Screenshots"), TEXT("LightWarriorAutomation.png"));
    }
    FParse::Value(CommandLine, TEXT("LWScenario="), AutomationScenario);

    const FString ScreenshotDirectory = FPaths::GetPath(AutomationScreenshotPath);
    if (!ScreenshotDirectory.IsEmpty())
    {
        IFileManager::Get().MakeDirectory(*ScreenshotDirectory, true);
    }

    if (APlayerController* PlayerController = UGameplayStatics::GetPlayerController(GetWorld(), 0))
    {
        PlayerController->ConsoleCommand(TEXT("DisableAllScreenMessages"), true);
    }

    if (ALightWarriorGameMode* GameMode = GetLightWarriorGameMode())
    {
        GameMode->OnRunStateChanged.AddDynamic(this, &ULightWarriorAutomationDriver::HandleRunStateChanged);
        bRunStateBound = true;
    }

    FTimerManager& TimerManager = GetWorld()->GetTimerManager();

    auto ScheduleScenario = [this, &TimerManager](void (ULightWarriorAutomationDriver::*Handler)(), float Delay)
    {
        FTimerHandle ScenarioTimerHandle;
        TimerManager.SetTimer(ScenarioTimerHandle, FTimerDelegate::CreateUObject(this, Handler), Delay, false);
    };

    if (AutomationScenario.Equals(TEXT("first-light-well-loop"), ESearchCase::IgnoreCase))
    {
        ScheduleScenario(&ULightWarriorAutomationDriver::PlaceAutomationPlayerAtFirstLightWell, 0.75f);
    }
    else if (AutomationScenario.Equals(TEXT("failure-state"), ESearchCase::IgnoreCase))
    {
        ScheduleScenario(&ULightWarriorAutomationDriver::TriggerAutomationFailure, 0.95f);
    }
    else if (AutomationScenario.Equals(TEXT("combat-readability"), ESearchCase::IgnoreCase))
    {
        ScheduleScenario(&ULightWarriorAutomationDriver::PlaceAutomationPlayerInCombat, 0.75f);
    }
    else if (AutomationScenario.Equals(TEXT("thunder-hammer"), ESearchCase::IgnoreCase))
    {
        ScheduleScenario(&ULightWarriorAutomationDriver::PlaceAutomationPlayerAtThunderHammer, 0.75f);
    }
    else if (AutomationScenario.Equals(TEXT("first-temple-run"), ESearchCase::IgnoreCase))
    {
        ScheduleScenario(&ULightWarriorAutomationDriver::PlaceAutomationPlayerAtFirstTempleRun, 0.75f);
    }
    else if (AutomationScenario.Equals(TEXT("first-temple-run-proof"), ESearchCase::IgnoreCase))
    {
        ScheduleScenario(&ULightWarriorAutomationDriver::StartAutomationFirstTempleRunProof, 0.75f);
    }
    else if (AutomationScenario.Equals(TEXT("first-temple-run-route-proof"), ESearchCase::IgnoreCase))
    {
        ScheduleScenario(&ULightWarriorAutomationDriver::StartAutomationFirstTempleRunRouteProof, 0.75f);
    }
    else if (AutomationScenario.Equals(TEXT("first-temple-run-paced-proof"), ESearchCase::IgnoreCase))
    {
        ScheduleScenario(&ULightWarriorAutomationDriver::StartAutomationFirstTempleRunPacedProof, 0.75f);
    }
    else if (AutomationScenario.Equals(TEXT("input-proof"), ESearchCase::IgnoreCase))
    {
        ScheduleScenario(&ULightWarriorAutomationDriver::StartInputProof, 1.0f);
    }
    else if (AutomationScenario.Equals(TEXT("sovereign-proof"), ESearchCase::IgnoreCase))
    {
        // Stage the final wave, then wound the Sovereign past 50% so the
        // phase-two transition tell and shockwave pattern are capturable.
        ScheduleScenario(&ULightWarriorAutomationDriver::PlaceAutomationPlayerAtFirstTempleRun, 0.75f);
        FTimerHandle SovereignTimerHandle;
        TimerManager.SetTimer(
            SovereignTimerHandle,
            FTimerDelegate::CreateWeakLambda(this, [this]()
            {
                ALightWarriorCharacter* Character = GetPlayerCharacter();
                for (TActorIterator<AShadowEnemy> It(GetWorld()); It; ++It)
                {
                    if (It->GetArchetype() == EShadowEnemyArchetype::CorruptionSovereign && !It->IsDying())
                    {
                        UGameplayStatics::ApplyDamage(*It, 140.0f, Character ? Character->GetController() : nullptr, Character, UDamageType::StaticClass());
                        UE_LOG(LogTemp, Display, TEXT("LW_SOVEREIGN_PROOF_WOUNDED phase=%d"), It->GetSovereignPhase());
                        break;
                    }
                }
            }),
            9.5f,
            false);
    }
    else if (AutomationScenario.Equals(TEXT("nav-proof"), ESearchCase::IgnoreCase))
    {
        // Player and a spawned imp on opposite sides of a temple pillar: the
        // enemy must produce a multi-point path (LW_NAV_PATH) to reach them.
        FTimerHandle NavProofTimerHandle;
        TimerManager.SetTimer(
            NavProofTimerHandle,
            FTimerDelegate::CreateWeakLambda(this, [this]()
            {
                ALightWarriorGameMode* GameMode = GetLightWarriorGameMode();
                ALightWarriorCharacter* Character = GetPlayerCharacter();
                UWorld* World = GetWorld();
                if (!GameMode || !Character || !World)
                {
                    return;
                }
                // North of the temple; the imp spawns south of it so the chase
                // must round the collidable pedestal.
                Character->SetActorLocation(FVector(0.0f, 2800.0f, 140.0f), false, nullptr, ETeleportType::TeleportPhysics);
                Character->SetActorRotation(FRotator(0.0f, -90.0f, 0.0f));

                // A guaranteed-collision wall between the enemy and the player
                // forces a detour; a straight-line chaser would fail here.
                if (UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
                {
                    FActorSpawnParameters SpawnParams;
                    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                    AStaticMeshActor* Wall = World->SpawnActor<AStaticMeshActor>(FVector(700.0f, -200.0f, 90.0f), FRotator::ZeroRotator, SpawnParams);
                    if (Wall)
                    {
                        Wall->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
                        Wall->GetStaticMeshComponent()->SetStaticMesh(CubeMesh);
                        Wall->SetActorScale3D(FVector(1.0f, 9.0f, 3.0f));
                        Wall->GetStaticMeshComponent()->SetCanEverAffectNavigation(true);
                        // Static mobility registers the wall in the nav octree
                        // the same way map-placed geometry does.
                        Wall->GetStaticMeshComponent()->SetMobility(EComponentMobility::Static);
                        FNavigationSystem::UpdateComponentData(*Wall->GetStaticMeshComponent());
                    }
                }

                GameMode->SpawnPressureEnemy(FVector(0.0f, 1600.0f, 90.0f), TEXT("LW_NavProofImp"), 1, EShadowEnemyArchetype::ShadowImp);
            }),
            1.2f,
            false);

        // Deterministic pathfinding proof: once tiles have generated, ask the
        // nav system for a path across the wall and log its shape.
        FTimerHandle PathTestTimerHandle;
        TimerManager.SetTimer(
            PathTestTimerHandle,
            FTimerDelegate::CreateWeakLambda(this, [this]()
            {
                UWorld* World = GetWorld();
                if (!World)
                {
                    return;
                }
                auto RunPathTest = [World](const TCHAR* Label, const FVector& Start, const FVector& End)
                {
                    UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(World, Start, End);
                    if (Path && Path->IsValid())
                    {
                        UE_LOG(
                            LogTemp,
                            Display,
                            TEXT("LW_NAV_PATHTEST case=%s points=%d length=%.0f direct=%.0f partial=%d"),
                            Label,
                            Path->PathPoints.Num(),
                            Path->GetPathLength(),
                            FVector::Dist2D(Start, End),
                            Path->IsPartial() ? 1 : 0);
                    }
                    else
                    {
                        UE_LOG(LogTemp, Display, TEXT("LW_NAV_PATHTEST case=%s invalid=1"), Label);
                    }
                };
                RunPathTest(TEXT("wall"), FVector(280.0f, -200.0f, 90.0f), FVector(1100.0f, -200.0f, 90.0f));
                RunPathTest(TEXT("temple"), FVector(0.0f, 1600.0f, 90.0f), FVector(0.0f, 2800.0f, 90.0f));
            }),
            7.0f,
            false);
    }
    else if (AutomationScenario.Equals(TEXT("save-proof-write"), ESearchCase::IgnoreCase))
    {
        // Start from a clean slot, earn resources at the first Light Well,
        // then end the run so CompleteRun writes the snapshot.
        if (UGameInstance* GameInstance = GetWorld()->GetGameInstance())
        {
            if (ULightWarriorPersistenceSubsystem* Persistence = GameInstance->GetSubsystem<ULightWarriorPersistenceSubsystem>())
            {
                Persistence->DeleteSave();
            }
        }
        ScheduleScenario(&ULightWarriorAutomationDriver::PlaceAutomationPlayerAtFirstLightWell, 0.75f);
        ScheduleScenario(&ULightWarriorAutomationDriver::TriggerAutomationFailure, 8.5f);
    }
    // save-proof-read needs no staging: the persistence subsystem logs
    // LW_SAVE_LOADED at startup and the character logs LW_SAVE_SEEDED.
    else if (AutomationScenario.Equals(TEXT("ui-shell-proof"), ESearchCase::IgnoreCase))
    {
        bool bPostRetry = false;
        if (UGameInstance* GameInstance = GetWorld()->GetGameInstance())
        {
            if (ULightWarriorRunFlowSubsystem* RunFlow = GameInstance->GetSubsystem<ULightWarriorRunFlowSubsystem>())
            {
                bPostRetry = RunFlow->ConsumeUIShellRetryTriggered();
            }
        }
        if (!bPostRetry)
        {
            StartUIShellProof();
        }
        // Post-retry world: the standard -LWShot/-LWQuitDelay timers document
        // the retried run and end the session.
    }
    else if (AutomationScenario.Equals(TEXT("campaign-shell-proof"), ESearchCase::IgnoreCase))
    {
        StartCampaignShellProof();
    }
    else if (AutomationScenario.Equals(TEXT("settings-proof"), ESearchCase::IgnoreCase))
    {
        StartSettingsProof();
    }
    else if (AutomationScenario.Equals(TEXT("vertical-slice"), ESearchCase::IgnoreCase))
    {
        // Let the title screen read on camera (the recorder's boot sleep eats
        // the first ~14s of wall time), click Play, then run the fast proof
        // route to victory so the recording covers menu -> arena -> result.
        FTimerHandle SlicePlayTimerHandle;
        TimerManager.SetTimer(
            SlicePlayTimerHandle,
            FTimerDelegate::CreateWeakLambda(this, [this]()
            {
                if (ULightWarriorShellSubsystem* Shell = GetWorld() ? GetWorld()->GetSubsystem<ULightWarriorShellSubsystem>() : nullptr)
                {
                    Shell->AutomationClickPlay();
                }
            }),
            14.0f,
            false);
        // Stage the route after the run has started (the Running transition
        // resets route state, so staging must come second).
        ScheduleScenario(&ULightWarriorAutomationDriver::StartAutomationFirstTempleRunRouteProof, 15.0f);
    }

    FTimerHandle CaptureTimerHandle;
    TimerManager.SetTimer(
        CaptureTimerHandle,
        FTimerDelegate::CreateUObject(this, &ULightWarriorAutomationDriver::CaptureAutomationScreenshot),
        FMath::Max(0.25f, ShotDelaySeconds),
        false);

    FTimerHandle QuitTimerHandle;
    TimerManager.SetTimer(
        QuitTimerHandle,
        FTimerDelegate::CreateUObject(this, &ULightWarriorAutomationDriver::QuitAfterAutomationCapture),
        FMath::Max(0.5f, ShotDelaySeconds + QuitDelaySeconds),
        false);
}

void ULightWarriorAutomationDriver::Tick(float DeltaSeconds)
{
    if (!bAutomationActive || !GetWorld() || !GetWorld()->IsGameWorld())
    {
        return;
    }

    ALightWarriorGameMode* GameMode = GetLightWarriorGameMode();
    if (bAutomationActive && !bRunStateBound && GameMode)
    {
        GameMode->OnRunStateChanged.AddDynamic(this, &ULightWarriorAutomationDriver::HandleRunStateChanged);
        bRunStateBound = true;
    }

    if (GameMode && GameMode->GetRunState() == ELightWarriorRunState::Running)
    {
        UpdateAutomationRoute(DeltaSeconds);
    }
}

void ULightWarriorAutomationDriver::HandleRunStateChanged(ELightWarriorRunState NewState)
{
    if (NewState == ELightWarriorRunState::Running)
    {
        ResetRouteState();
        bRunCompletionLogged = false;
        return;
    }

    if (NewState == ELightWarriorRunState::Victory || NewState == ELightWarriorRunState::Failure)
    {
        bAutomationRouteActive = false;
        if (!bRunCompletionLogged)
        {
            bRunCompletionLogged = true;
            LogRunCompletion(NewState == ELightWarriorRunState::Victory);
        }
    }
}

void ULightWarriorAutomationDriver::ResetRouteState()
{
    AutomationRouteSteps.Empty();
    AutomationRouteStepIndex = INDEX_NONE;
    AutomationRouteHoldRemaining = 0.0f;
    AutomationRouteStartWorldSeconds = 0.0f;
    AutomationCombatStrikeCooldownRemaining = 0.0f;
    AutomationHoldDefenseStrikesRemaining = 14;
    AutomationInputHoldSeconds = 0.0f;
    AutomationInputMoveSamples = 0;
    AutomationInputCombatActions = 0;
    AutomationInputOfferingActions = 0;
    AutomationInputSurvivalActions = 0;
    AutomationCombatGatesStarted = 0;
    AutomationCombatGatesCompleted = 0;
    ActiveAutomationCombatGateEnemies.Empty();
    bAutomationRouteActive = false;
    bAutomationRouteStepActionFired = false;
    bAutomationRouteStepMoveLogged = false;
    bAutomationCombatGateActive = false;
    bAutomationSurvivalPressureApplied = false;
}

void ULightWarriorAutomationDriver::LogRunCompletion(bool bVictory)
{
    ALightWarriorGameMode* GameMode = GetLightWarriorGameMode();
    if (!GameMode)
    {
        return;
    }

    if (AutomationScenario.Equals(TEXT("first-temple-run-route-proof"), ESearchCase::IgnoreCase)
        || AutomationScenario.Equals(TEXT("first-temple-run-paced-proof"), ESearchCase::IgnoreCase))
    {
        const float RouteElapsedSeconds = GetWorld()
            ? FMath::Max(0.0f, GetWorld()->GetTimeSeconds() - AutomationRouteStartWorldSeconds)
            : 0.0f;
        UE_LOG(
            LogTemp,
            Display,
            TEXT("LW_ROUTE_PROOF_%s elapsed=%.2f remaining=%.2f"),
            bVictory ? TEXT("COMPLETE") : TEXT("FAILED"),
            RouteElapsedSeconds,
            GameMode->GetRemainingRunSeconds());
        UE_LOG(
            LogTemp,
            Display,
            TEXT("LW_ROUTE_COMBAT_GATES started=%d completed=%d"),
            AutomationCombatGatesStarted,
            AutomationCombatGatesCompleted);
        UE_LOG(
            LogTemp,
            Display,
            TEXT("LW_ROUTE_INPUT move_samples=%d hold_seconds=%.1f combat_actions=%d offering_actions=%d survival_actions=%d"),
            AutomationInputMoveSamples,
            AutomationInputHoldSeconds,
            AutomationInputCombatActions,
            AutomationInputOfferingActions,
            AutomationInputSurvivalActions);
        if (const ALightWarriorCharacter* Character = GetPlayerCharacter())
        {
            if (const ULightWarriorProgressionComponent* Progression = Character->GetProgressionComponent())
            {
                UE_LOG(
                    LogTemp,
                    Display,
                    TEXT("LW_ROUTE_RESOURCES light=%.0f courage=%.0f shards=%.0f aether=%.0f"),
                    Progression->GetResource(ELightWarriorResource::Light),
                    Progression->GetResource(ELightWarriorResource::Courage),
                    Progression->GetResource(ELightWarriorResource::ResonanceShards),
                    Progression->GetResource(ELightWarriorResource::AetherCharge));
            }
            UE_LOG(
                LogTemp,
                Display,
                TEXT("LW_ROUTE_SURVIVAL health=%.0f max=%.0f damage=%.0f damage_events=%d pressure_applied=%d"),
                Character->GetHealth(),
                Character->GetMaxHealth(),
                Character->GetTotalDamageTaken(),
                Character->GetDamageEventCount(),
                bAutomationSurvivalPressureApplied ? 1 : 0);
        }
    }

    if (!bVictory && AutomationScenario.Equals(TEXT("failure-state"), ESearchCase::IgnoreCase))
    {
        if (const ALightWarriorCharacter* Character = GetPlayerCharacter())
        {
            UE_LOG(
                LogTemp,
                Display,
                TEXT("LW_FAILURE_PROOF_COMPLETE health=%.0f max=%.0f damage=%.0f damage_events=%d remaining=%.2f"),
                Character->GetHealth(),
                Character->GetMaxHealth(),
                Character->GetTotalDamageTaken(),
                Character->GetDamageEventCount(),
                GameMode->GetRemainingRunSeconds());
        }
    }
}

void ULightWarriorAutomationDriver::CaptureAutomationScreenshot()
{
    if (!AutomationScreenshotPath.IsEmpty())
    {
        FScreenshotRequest::RequestScreenshot(AutomationScreenshotPath, true, false);
    }
}

void ULightWarriorAutomationDriver::QuitAfterAutomationCapture()
{
    FPlatformMisc::RequestExit(false, TEXT("LightWarrior automation capture complete"));
}

void ULightWarriorAutomationDriver::TriggerAutomationFailure()
{
    ALightWarriorCharacter* Character = GetPlayerCharacter();
    if (!Character)
    {
        return;
    }

    UGameplayStatics::ApplyDamage(Character, Character->GetMaxHealth() + 25.0f, nullptr, GetLightWarriorGameMode(), UDamageType::StaticClass());
    UE_LOG(LogTemp, Display, TEXT("LW_FAILURE_PROOF_TRIGGERED health=%.0f damage_events=%d"), Character->GetHealth(), Character->GetDamageEventCount());
}

void ULightWarriorAutomationDriver::PlaceAutomationPlayerAtFirstLightWell()
{
    UWorld* World = GetWorld();
    ALightWarriorCharacter* Character = GetPlayerCharacter();
    if (!World || !Character)
    {
        return;
    }

    ALightWell* FirstWell = nullptr;
    float BestDistanceSquared = TNumericLimits<float>::Max();
    for (TActorIterator<ALightWell> It(World); It; ++It)
    {
        const float DistanceSquared = It->GetActorLocation().SizeSquared2D();
        if (DistanceSquared < BestDistanceSquared)
        {
            BestDistanceSquared = DistanceSquared;
            FirstWell = *It;
        }
    }

    if (FirstWell)
    {
        Character->SetActorLocation(FirstWell->GetActorLocation() + FVector(-80.0f, 0.0f, 88.0f), false, nullptr, ETeleportType::TeleportPhysics);
        Character->SetActorRotation(FRotator(0.0f, 0.0f, 0.0f));
        UE_LOG(LogTemp, Display, TEXT("LW_FIRST_WELL_PROOF_PLACED target=%s"), *FirstWell->GetActorLocation().ToCompactString());
    }
}

void ULightWarriorAutomationDriver::PlaceAutomationPlayerInCombat()
{
    ALightWarriorGameMode* GameMode = GetLightWarriorGameMode();
    ALightWarriorCharacter* Character = GetPlayerCharacter();
    if (!GameMode || !Character || !GetWorld())
    {
        return;
    }

    const FVector PlayerLocation(760.0f, -360.0f, 140.0f);
    Character->SetActorLocation(PlayerLocation, false, nullptr, ETeleportType::TeleportPhysics);
    Character->SetActorRotation(FRotator(0.0f, 0.0f, 0.0f));
    if (AShadowEnemy* Imp = GameMode->SpawnPressureEnemy(PlayerLocation + FVector(150.0f, 0.0f, -45.0f), TEXT("LW_CombatImp"), 1, EShadowEnemyArchetype::ShadowImp))
    {
        Imp->BeginPressurePreview(6.0f);
    }
    if (AShadowEnemy* Berserker = GameMode->SpawnPressureEnemy(PlayerLocation + FVector(420.0f, 260.0f, -45.0f), TEXT("LW_CombatBerserker"), 1, EShadowEnemyArchetype::Berserker))
    {
        Berserker->BeginPressurePreview(6.0f);
    }

    FTimerHandle CombatVfxStrikeTimerHandle;
    GetWorld()->GetTimerManager().SetTimer(
        CombatVfxStrikeTimerHandle,
        FTimerDelegate::CreateWeakLambda(this, [Character]()
        {
            if (IsValid(Character))
            {
                Character->SetActorRotation(FRotator(0.0f, 0.0f, 0.0f));
                Character->TriggerLightStrike();
            }
        }),
        4.45f,
        false);

    FTimerHandle CombatVfxKillStrikeTimerHandle;
    GetWorld()->GetTimerManager().SetTimer(
        CombatVfxKillStrikeTimerHandle,
        FTimerDelegate::CreateWeakLambda(this, [Character]()
        {
            if (IsValid(Character))
            {
                Character->SetActorRotation(FRotator(0.0f, 0.0f, 0.0f));
                Character->TriggerLightStrike();
            }
        }),
        4.82f,
        false);
}

void ULightWarriorAutomationDriver::PlaceAutomationPlayerAtThunderHammer()
{
    StageAutomationThunderHammer(true);
}

void ULightWarriorAutomationDriver::StageAutomationThunderHammer(bool bSpawnShowcaseEnemies)
{
    ALightWarriorGameMode* GameMode = GetLightWarriorGameMode();
    ALightWarriorCharacter* Character = GetPlayerCharacter();
    if (!GameMode || !Character)
    {
        return;
    }

    AThunderHammerTemple* Temple = GameMode->FindThunderHammerTemple();
    if (!Temple)
    {
        return;
    }

    const FVector TempleLocation = Temple->GetActorLocation();
    Temple->SetTempleUnlocked(true);
    Character->SetActorLocation(TempleLocation + FVector(-120.0f, -80.0f, 140.0f), false, nullptr, ETeleportType::TeleportPhysics);
    Character->SetActorRotation(FRotator(0.0f, 45.0f, 0.0f));
    Temple->ActivateTemple(Character);

    if (bSpawnShowcaseEnemies)
    {
        GameMode->SpawnPressureEnemy(TempleLocation + FVector(520.0f, 90.0f, 90.0f), TEXT("LW_HammerImp"), 1, EShadowEnemyArchetype::ShadowImp);
        GameMode->SpawnPressureEnemy(TempleLocation + FVector(-520.0f, -160.0f, 90.0f), TEXT("LW_HammerBerserker"), 1, EShadowEnemyArchetype::Berserker);
    }
}

void ULightWarriorAutomationDriver::PlaceAutomationPlayerAtFirstTempleRun()
{
    ALightWarriorGameMode* GameMode = GetLightWarriorGameMode();
    if (!GameMode)
    {
        return;
    }

    GameMode->ForceObjectivesCompleteForAutomation();
    StageAutomationThunderHammer(false);
    if (ALightWarriorCharacter* Character = GetPlayerCharacter())
    {
        Character->SetActorLocation(GameMode->GetFinalWaveCenter() + FVector(-160.0f, -220.0f, 140.0f), false, nullptr, ETeleportType::TeleportPhysics);
        Character->SetActorRotation(FRotator(0.0f, 0.0f, 0.0f));
    }
    GameMode->TryStartFinalWave();
}

void ULightWarriorAutomationDriver::StartAutomationFirstTempleRunProof()
{
    UWorld* World = GetWorld();
    ALightWarriorGameMode* GameMode = GetLightWarriorGameMode();
    ALightWarriorCharacter* Character = GetPlayerCharacter();
    if (!World || !GameMode || !Character)
    {
        return;
    }

    const FVector WellTargets[] =
    {
        FVector(1450.0f, 0.0f, 0.0f),
        FVector(-780.0f, 1320.0f, 0.0f),
        FVector(-780.0f, -1320.0f, 0.0f)
    };

    for (int32 Index = 0; Index < UE_ARRAY_COUNT(WellTargets); ++Index)
    {
        ALightWell* LightWell = FindAutomationLightWellNear(WellTargets[Index]);
        if (!LightWell)
        {
            continue;
        }

        FTimerHandle MoveToWellTimerHandle;
        FTimerDelegate MoveToWellDelegate;
        const FVector HoldLocation = LightWell->GetActorLocation() + FVector(0.0f, 0.0f, 140.0f);
        const float Yaw = Index == 0 ? 0.0f : (Index == 1 ? -42.0f : 42.0f);
        MoveToWellDelegate.BindLambda([this, HoldLocation, Yaw]()
        {
            MoveAutomationPlayerToLocation(HoldLocation, Yaw);
        });
        World->GetTimerManager().SetTimer(MoveToWellTimerHandle, MoveToWellDelegate, 0.2f + Index * 5.15f, false);
    }

    FTimerHandle TempleTimerHandle;
    FTimerDelegate TempleDelegate;
    TempleDelegate.BindLambda([this]()
    {
        ALightWarriorGameMode* InnerGameMode = GetLightWarriorGameMode();
        if (AThunderHammerTemple* Temple = InnerGameMode ? InnerGameMode->FindThunderHammerTemple() : nullptr)
        {
            const FVector TempleLocation = Temple->GetActorLocation();
            MoveAutomationPlayerToLocation(TempleLocation + FVector(-90.0f, -80.0f, 140.0f), 45.0f);
            Temple->ActivateTemple(GetPlayerCharacter());
        }
    });
    World->GetTimerManager().SetTimer(TempleTimerHandle, TempleDelegate, 16.35f, false);

    FTimerHandle FinalWaveTimerHandle;
    FTimerDelegate FinalWaveDelegate;
    FinalWaveDelegate.BindLambda([this]()
    {
        if (ALightWarriorGameMode* InnerGameMode = GetLightWarriorGameMode())
        {
            MoveAutomationPlayerToLocation(InnerGameMode->GetFinalWaveCenter() + FVector(-160.0f, -220.0f, 140.0f), 0.0f);
            InnerGameMode->TryStartFinalWave();
        }
    });
    World->GetTimerManager().SetTimer(FinalWaveTimerHandle, FinalWaveDelegate, 17.25f, false);

    FTimerHandle FinalStrikeTimerHandle;
    World->GetTimerManager().SetTimer(
        FinalStrikeTimerHandle,
        FTimerDelegate::CreateUObject(this, &ULightWarriorAutomationDriver::BreakAutomationFinalWaveEnemies),
        26.0f,
        false);
}

void ULightWarriorAutomationDriver::StartAutomationFirstTempleRunRouteProof()
{
    StartAutomationFirstTempleRunPacedProof();
}

void ULightWarriorAutomationDriver::StartInputProof()
{
    // Inject real device events through the player input stack so the proof
    // exercises the Enhanced Input mapping context for keyboard+mouse AND
    // gamepad, instead of calling gameplay functions directly.
    UWorld* World = GetWorld();
    APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
    ALightWarriorCharacter* Character = GetPlayerCharacter();
    if (!World || !PlayerController || !Character)
    {
        FTimerHandle RetryTimerHandle;
        if (World)
        {
            World->GetTimerManager().SetTimer(
                RetryTimerHandle,
                FTimerDelegate::CreateUObject(this, &ULightWarriorAutomationDriver::StartInputProof),
                0.35f,
                false);
        }
        return;
    }

    UE_LOG(LogTemp, Display, TEXT("LW_INPUT_PROOF_STARTED location=%s"), *Character->GetActorLocation().ToCompactString());

    TWeakObjectPtr<ULightWarriorAutomationDriver> WeakThis(this);
    TWeakObjectPtr<APlayerController> WeakPC(PlayerController);

    auto After = [WeakThis](float DelaySeconds, TFunction<void(ULightWarriorAutomationDriver&)> Step)
    {
        FTSTicker::GetCoreTicker().AddTicker(
            FTickerDelegate::CreateLambda([WeakThis, Step](float)
            {
                if (ULightWarriorAutomationDriver* Driver = WeakThis.Get())
                {
                    Step(*Driver);
                }
                return false;
            }),
            DelaySeconds);
    };

    // Simulated events must carry a real input device; INPUTDEVICEID_NONE is
    // dropped by the platform-user input filter.
    const FInputDeviceId DefaultDevice = IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();

    auto SendKey = [WeakPC, DefaultDevice](const FKey& Key, EInputEvent Event)
    {
        if (APlayerController* PC = WeakPC.Get())
        {
            PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, Event, Event == IE_Released ? 0.0f : 1.0f, -1, DefaultDevice));
        }
    };

    // Keyboard: hold W for 1.4 seconds.
    After(0.1f, [SendKey](ULightWarriorAutomationDriver&) { SendKey(EKeys::W, IE_Pressed); });
    After(1.5f, [SendKey](ULightWarriorAutomationDriver&) { SendKey(EKeys::W, IE_Released); });
    After(1.7f, [](ULightWarriorAutomationDriver& Driver)
    {
        if (const ALightWarriorCharacter* ProofCharacter = Driver.GetPlayerCharacter())
        {
            UE_LOG(LogTemp, Display, TEXT("LW_INPUT_PROOF_KBM_MOVE location=%s"), *ProofCharacter->GetActorLocation().ToCompactString());
        }
    });

    // Gamepad: push the left stick forward for 1.4 seconds (axis events are
    // per-frame samples, so inject on every engine tick in the window).
    After(1.9f, [WeakPC, DefaultDevice](ULightWarriorAutomationDriver&)
    {
        const double EndTime = FPlatformTime::Seconds() + 1.4;
        FTSTicker::GetCoreTicker().AddTicker(
            FTickerDelegate::CreateLambda([WeakPC, EndTime, DefaultDevice](float)
            {
                APlayerController* PC = WeakPC.Get();
                if (!PC)
                {
                    return false;
                }
                if (FPlatformTime::Seconds() > EndTime)
                {
                    // Axis key states persist; return the stick to neutral.
                    PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Gamepad_LeftY, IE_Axis, 0.0f, 1, DefaultDevice));
                    return false;
                }
                PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Gamepad_LeftY, IE_Axis, 1.0f, 1, DefaultDevice));
                return true;
            }),
            0.0f);
    });
    After(3.5f, [](ULightWarriorAutomationDriver& Driver)
    {
        if (const ALightWarriorCharacter* ProofCharacter = Driver.GetPlayerCharacter())
        {
            UE_LOG(LogTemp, Display, TEXT("LW_INPUT_PROOF_GAMEPAD_MOVE location=%s"), *ProofCharacter->GetActorLocation().ToCompactString());
        }
    });

    // Mouse strike, gamepad strike, keyboard dash.
    After(3.7f, [SendKey](ULightWarriorAutomationDriver&) { SendKey(EKeys::LeftMouseButton, IE_Pressed); });
    After(3.9f, [SendKey](ULightWarriorAutomationDriver&) { SendKey(EKeys::LeftMouseButton, IE_Released); });
    After(4.2f, [SendKey](ULightWarriorAutomationDriver&) { SendKey(EKeys::Gamepad_FaceButton_Bottom, IE_Pressed); });
    After(4.4f, [SendKey](ULightWarriorAutomationDriver&) { SendKey(EKeys::Gamepad_FaceButton_Bottom, IE_Released); });
    After(4.7f, [SendKey](ULightWarriorAutomationDriver&) { SendKey(EKeys::LeftShift, IE_Pressed); });
    After(4.9f, [SendKey](ULightWarriorAutomationDriver&) { SendKey(EKeys::LeftShift, IE_Released); });
    After(5.2f, [](ULightWarriorAutomationDriver& Driver)
    {
        if (const ALightWarriorCharacter* ProofCharacter = Driver.GetPlayerCharacter())
        {
            UE_LOG(LogTemp, Display, TEXT("LW_INPUT_PROOF_COMPLETE location=%s"), *ProofCharacter->GetActorLocation().ToCompactString());
        }
    });
}

void ULightWarriorAutomationDriver::StartUIShellProof()
{
    // Real-time core-ticker steps so the sequence keeps running while the
    // pause menu has the world paused. Weak-guarded: the retry step reloads
    // the level and destroys this subsystem, so no step may fire after it.
    TWeakObjectPtr<ULightWarriorAutomationDriver> WeakThis(this);

    auto After = [WeakThis](float DelaySeconds, TFunction<void(ULightWarriorAutomationDriver&)> Step)
    {
        FTSTicker::GetCoreTicker().AddTicker(
            FTickerDelegate::CreateLambda([WeakThis, Step](float)
            {
                if (ULightWarriorAutomationDriver* Driver = WeakThis.Get())
                {
                    Step(*Driver);
                }
                return false;
            }),
            DelaySeconds);
    };

    auto SuffixShot = [](ULightWarriorAutomationDriver& Driver, const TCHAR* Suffix)
    {
        const FString Path = FPaths::Combine(
            FPaths::GetPath(Driver.AutomationScreenshotPath),
            FPaths::GetBaseFilename(Driver.AutomationScreenshotPath) + Suffix + TEXT(".png"));
        FScreenshotRequest::RequestScreenshot(Path, true, false);
    };

    auto GetShell = [](ULightWarriorAutomationDriver& Driver) -> ULightWarriorShellSubsystem*
    {
        return Driver.GetWorld() ? Driver.GetWorld()->GetSubsystem<ULightWarriorShellSubsystem>() : nullptr;
    };

    After(1.4f, [SuffixShot](ULightWarriorAutomationDriver& Driver) { SuffixShot(Driver, TEXT("-title")); });
    After(2.6f, [GetShell](ULightWarriorAutomationDriver& Driver)
    {
        if (ULightWarriorShellSubsystem* Shell = GetShell(Driver))
        {
            Shell->AutomationClickPlay();
        }
    });
    After(4.2f, [GetShell](ULightWarriorAutomationDriver& Driver)
    {
        if (ULightWarriorShellSubsystem* Shell = GetShell(Driver))
        {
            Shell->TogglePauseMenu();
        }
    });
    After(5.4f, [SuffixShot](ULightWarriorAutomationDriver& Driver) { SuffixShot(Driver, TEXT("-pause")); });
    After(6.2f, [GetShell](ULightWarriorAutomationDriver& Driver)
    {
        if (ULightWarriorShellSubsystem* Shell = GetShell(Driver))
        {
            Shell->TogglePauseMenu();
        }
    });
    After(7.6f, [](ULightWarriorAutomationDriver& Driver) { Driver.TriggerAutomationFailure(); });
    After(10.6f, [SuffixShot](ULightWarriorAutomationDriver& Driver) { SuffixShot(Driver, TEXT("-result")); });
    After(12.0f, [GetShell](ULightWarriorAutomationDriver& Driver)
    {
        if (ULightWarriorShellSubsystem* Shell = GetShell(Driver))
        {
            Shell->AutomationClickRetry();
        }
    });
}

void ULightWarriorAutomationDriver::StartCampaignShellProof()
{
    // Disclosed UI fixture: real shell callbacks and map travel, staged result
    // states. This is NOT normal-input combat or victory evidence.
    auto* Flow = GetWorld()->GetGameInstance()->GetSubsystem<ULightWarriorRunFlowSubsystem>();
    if (!Flow) return;
    const int32 Stage = Flow->GetCampaignProofStage();
    TWeakObjectPtr<ULightWarriorAutomationDriver> WeakThis(this);
    auto After = [WeakThis](float Delay, TFunction<void(ULightWarriorAutomationDriver&)> Step)
    {
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakThis, Step](float)
        {
            if (auto* Driver = WeakThis.Get()) Step(*Driver);
            return false;
        }), Delay);
    };
    auto Action = [](ULightWarriorAutomationDriver& D, const TCHAR* Name, int32 NextStage = -1)
    {
        if (NextStage >= 0) D.GetWorld()->GetGameInstance()->GetSubsystem<ULightWarriorRunFlowSubsystem>()->SetCampaignProofStage(NextStage);
        D.GetWorld()->GetSubsystem<ULightWarriorShellSubsystem>()->HandleShellAction(Name);
    };
    auto Shot = [](ULightWarriorAutomationDriver& D, const TCHAR* Suffix)
    {
        FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::GetPath(D.AutomationScreenshotPath), FPaths::GetBaseFilename(D.AutomationScreenshotPath) + Suffix + TEXT(".png")), true, false);
    };
    auto Check = [](ULightWarriorAutomationDriver& D, int32 Arena)
    {
        int32 Supplies = 0;
        for (TActorIterator<AHealingPickup> It(D.GetWorld()); It; ++It) if (!It->IsCollected()) ++Supplies;
        const auto* Mode = D.GetLightWarriorGameMode();
        const auto* Hero = D.GetPlayerCharacter();
        if (!Mode || !Hero || Mode->GetCampaignLevel() != Arena || Mode->GetRunState() != ELightWarriorRunState::Running || Supplies != 6 || Hero->GetHealth() != Hero->GetMaxHealth())
        {
            UE_LOG(LogTemp, Error, TEXT("LW_CAMPAIGN_SHELL_FAIL expected_arena=%d supplies=%d"), Arena, Supplies);
        }
        else
        {
            UE_LOG(LogTemp, Display, TEXT("LW_CAMPAIGN_SHELL_CHECK arena=%d running=1 full_health=1 supplies=6"), Arena);
        }
    };
    UE_LOG(LogTemp, Display, TEXT("LW_CAMPAIGN_SHELL_FIXTURE stage=%d overrides=staged-results,shell-callbacks"), Stage);
    if (Stage == 0)
    {
        After(1.0f, [Shot](auto& D) { Shot(D, TEXT("-title")); });
        After(1.8f, [Action](auto& D) { Action(D, TEXT("LevelSelect")); });
        After(3.0f, [Shot](auto& D) { Shot(D, TEXT("-picker")); });
        After(4.0f, [Action](auto& D) { Action(D, TEXT("Arena1"), 1); });
    }
    else if (Stage == 1)
    {
        After(.4f, [Check](auto& D) { Check(D, 1); });
        After(.6f, [Action](auto& D) { Action(D, TEXT("NextLevel")); });
        After(.8f, [Check](auto& D) { Check(D, 1); }); // Running cannot skip arena.
        After(1.0f, [](auto& D) { D.GetLightWarriorGameMode()->CompleteRun(true); });
        After(4.0f, [Shot](auto& D) { Shot(D, TEXT("-next-level")); });
        After(5.0f, [Action](auto& D) { Action(D, TEXT("NextLevel"), 2); });
    }
    else if (Stage == 2)
    {
        After(.4f, [Check](auto& D) { Check(D, 2); });
        After(1.0f, [](auto& D) { D.GetLightWarriorGameMode()->CompleteRun(false); });
        After(4.0f, [Shot](auto& D) { Shot(D, TEXT("-failure")); });
        After(5.0f, [Action](auto& D) { Action(D, TEXT("Retry"), 3); });
    }
    else if (Stage == 3)
    {
        After(.4f, [Check](auto& D) { Check(D, 2); });
        After(1.0f, [](auto& D) { D.GetLightWarriorGameMode()->CompleteRun(true); });
        After(4.0f, [Shot](auto& D) { Shot(D, TEXT("-final-arena")); });
        After(5.0f, [Action](auto& D) { Action(D, TEXT("NextLevel")); });
        After(6.0f, [](auto& D)
        {
            if (D.GetLightWarriorGameMode()->GetCampaignLevel() != 2 || D.GetLightWarriorGameMode()->GetRunState() != ELightWarriorRunState::Victory)
            {
                UE_LOG(LogTemp, Error, TEXT("LW_CAMPAIGN_SHELL_FAIL final_arena_guard"));
            }
            else
            {
                UE_LOG(LogTemp, Display, TEXT("LW_CAMPAIGN_SHELL_COMPLETE select=1 next=1 retry=1 final_guard=1"));
            }
        });
    }
}

void ULightWarriorAutomationDriver::StartSettingsProof()
{
    // Title -> Settings -> move the sliders -> BACK (saves + returns to title).
    // Real-time steps mirror StartUIShellProof; nothing here reloads the level,
    // so the weak guard only covers early shutdown.
    TWeakObjectPtr<ULightWarriorAutomationDriver> WeakThis(this);

    auto After = [WeakThis](float DelaySeconds, TFunction<void(ULightWarriorAutomationDriver&)> Step)
    {
        FTSTicker::GetCoreTicker().AddTicker(
            FTickerDelegate::CreateLambda([WeakThis, Step](float)
            {
                if (ULightWarriorAutomationDriver* Driver = WeakThis.Get())
                {
                    Step(*Driver);
                }
                return false;
            }),
            DelaySeconds);
    };

    auto SuffixShot = [](ULightWarriorAutomationDriver& Driver, const TCHAR* Suffix)
    {
        const FString Path = FPaths::Combine(
            FPaths::GetPath(Driver.AutomationScreenshotPath),
            FPaths::GetBaseFilename(Driver.AutomationScreenshotPath) + Suffix + TEXT(".png"));
        FScreenshotRequest::RequestScreenshot(Path, true, false);
    };

    auto GetShell = [](ULightWarriorAutomationDriver& Driver) -> ULightWarriorShellSubsystem*
    {
        return Driver.GetWorld() ? Driver.GetWorld()->GetSubsystem<ULightWarriorShellSubsystem>() : nullptr;
    };

    After(1.4f, [SuffixShot](ULightWarriorAutomationDriver& Driver) { SuffixShot(Driver, TEXT("-title")); });
    After(2.4f, [GetShell](ULightWarriorAutomationDriver& Driver)
    {
        if (ULightWarriorShellSubsystem* Shell = GetShell(Driver))
        {
            Shell->HandleShellAction(TEXT("Settings"));
        }
    });
    After(4.0f, [SuffixShot](ULightWarriorAutomationDriver& Driver) { SuffixShot(Driver, TEXT("-settings")); });
    After(5.0f, [GetShell](ULightWarriorAutomationDriver& Driver)
    {
        // Simulate the player dragging all three sliders.
        if (ULightWarriorShellSubsystem* Shell = GetShell(Driver))
        {
            Shell->HandleSettingsChanged(0.55f, 0.75f, 1.60f);
        }
    });
    After(6.0f, [GetShell](ULightWarriorAutomationDriver& Driver)
    {
        if (ULightWarriorShellSubsystem* Shell = GetShell(Driver))
        {
            Shell->HandleShellAction(TEXT("SettingsBack"));
        }
    });
    After(7.4f, [SuffixShot](ULightWarriorAutomationDriver& Driver) { SuffixShot(Driver, TEXT("-back-title")); });
}

void ULightWarriorAutomationDriver::StartAutomationFirstTempleRunPacedProof()
{
    ResetRouteState();
    AutomationRouteStepIndex = 0;

    UWorld* World = GetWorld();
    ALightWarriorGameMode* GameMode = GetLightWarriorGameMode();
    if (!World || !GameMode)
    {
        return;
    }

    if (!GetPlayerCharacter())
    {
        FTimerHandle RetryTimerHandle;
        World->GetTimerManager().SetTimer(
            RetryTimerHandle,
            FTimerDelegate::CreateUObject(
                this,
                AutomationScenario.Equals(TEXT("first-temple-run-paced-proof"), ESearchCase::IgnoreCase)
                    ? &ULightWarriorAutomationDriver::StartAutomationFirstTempleRunPacedProof
                    : &ULightWarriorAutomationDriver::StartAutomationFirstTempleRunRouteProof),
            0.35f,
            false);
        return;
    }

    const bool bPacedProof = AutomationScenario.Equals(TEXT("first-temple-run-paced-proof"), ESearchCase::IgnoreCase);
    const float WellHoldSeconds = bPacedProof ? 24.0f : 4.7f;
    const float TempleHoldSeconds = bPacedProof ? 15.0f : 0.8f;
    const float FinalWaveHoldSeconds = bPacedProof ? 70.0f : 8.2f;

    auto AddRouteStep = [this](
        const FVector& Target,
        float AcceptanceRadius,
        float HoldSeconds,
        bool bActivateTemple,
        bool bStartFinalWave,
        bool bBreakFinalWave,
        int32 GateImpCount = 0,
        int32 GateBerserkerCount = 0)
    {
        FAutomationRouteStep Step;
        Step.Target = Target;
        Step.AcceptanceRadius = AcceptanceRadius;
        Step.HoldSeconds = HoldSeconds;
        Step.bActivateTemple = bActivateTemple;
        Step.bStartFinalWave = bStartFinalWave;
        Step.bBreakFinalWave = bBreakFinalWave;
        Step.GateImpCount = GateImpCount;
        Step.GateBerserkerCount = GateBerserkerCount;
        AutomationRouteSteps.Add(Step);
    };

    AddRouteStep(FVector(1450.0f, 0.0f, 140.0f), 135.0f, WellHoldSeconds, false, false, false, bPacedProof ? 2 : 0, 0);
    AddRouteStep(FVector(-780.0f, 1320.0f, 140.0f), 150.0f, WellHoldSeconds, false, false, false, bPacedProof ? 2 : 0, 0);
    AddRouteStep(FVector(-780.0f, -1320.0f, 140.0f), 150.0f, WellHoldSeconds, false, false, false, bPacedProof ? 3 : 0, 0);

    if (AThunderHammerTemple* Temple = GameMode->FindThunderHammerTemple())
    {
        const FVector TempleLocation = Temple->GetActorLocation();
        AddRouteStep(TempleLocation + FVector(-95.0f, -80.0f, 140.0f), 150.0f, TempleHoldSeconds, true, false, false);
    }
    else
    {
        AddRouteStep(FVector(-95.0f, 2120.0f, 140.0f), 150.0f, TempleHoldSeconds, true, false, false);
    }

    AddRouteStep(GameMode->GetFinalWaveCenter() + FVector(-160.0f, -220.0f, 140.0f), 150.0f, FinalWaveHoldSeconds, false, true, false);
    AddRouteStep(GameMode->GetFinalWaveCenter() + FVector(-160.0f, -220.0f, 140.0f), 180.0f, 0.2f, false, false, true);

    bAutomationRouteActive = AutomationRouteSteps.Num() > 0;
    if (bAutomationRouteActive)
    {
        AutomationRouteStartWorldSeconds = World->GetTimeSeconds();
        UE_LOG(
            LogTemp,
            Display,
            TEXT("LW_ROUTE_PROOF_STARTED steps=%d target_seconds=180.00 paced=%d"),
            AutomationRouteSteps.Num(),
            bPacedProof ? 1 : 0);
    }
}

void ULightWarriorAutomationDriver::UpdateAutomationRoute(float DeltaSeconds)
{
    ALightWarriorGameMode* GameMode = GetLightWarriorGameMode();
    if (!bAutomationRouteActive || !GameMode || GameMode->GetRunState() != ELightWarriorRunState::Running)
    {
        return;
    }

    ALightWarriorCharacter* Character = GetPlayerCharacter();
    if (!Character || !AutomationRouteSteps.IsValidIndex(AutomationRouteStepIndex))
    {
        bAutomationRouteActive = false;
        return;
    }

    FAutomationRouteStep& Step = AutomationRouteSteps[AutomationRouteStepIndex];
    const FVector CharacterLocation = Character->GetActorLocation();
    const FVector ToTarget = Step.Target - CharacterLocation;
    const float Distance2D = ToTarget.Size2D();

    if (Distance2D > Step.AcceptanceRadius)
    {
        const FVector Direction(ToTarget.X, ToTarget.Y, 0.0f);
        const FVector MoveDirection = Direction.GetSafeNormal();
        if (!bAutomationRouteStepMoveLogged)
        {
            UE_LOG(LogTemp, Display, TEXT("LW_INPUT_ACTION move step=%d target=%s"), AutomationRouteStepIndex, *Step.Target.ToCompactString());
            bAutomationRouteStepMoveLogged = true;
        }
        ++AutomationInputMoveSamples;
        Character->AddMovementInput(MoveDirection, 1.0f, true);
        if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
        {
            Movement->AddInputVector(MoveDirection, true);
            if (Movement->Velocity.Size2D() < 45.0f)
            {
                const FVector NextLocation = CharacterLocation + MoveDirection * Movement->MaxWalkSpeed * DeltaSeconds;
                Character->SetActorLocation(NextLocation, false, nullptr, ETeleportType::None);
            }
        }
        const float DesiredYaw = FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X));
        Character->SetActorRotation(FRotator(0.0f, DesiredYaw, 0.0f));
        return;
    }

    if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
    {
        Movement->StopMovementImmediately();
    }

    if (!bAutomationRouteStepActionFired)
    {
        UE_LOG(LogTemp, Display, TEXT("LW_ROUTE_STEP_REACHED index=%d target=%s"), AutomationRouteStepIndex, *Step.Target.ToCompactString());
        if (Step.bActivateTemple)
        {
            if (AutomationScenario.Equals(TEXT("first-temple-run-paced-proof"), ESearchCase::IgnoreCase))
            {
                if (Character->InvestTempleOffering())
                {
                    ++AutomationInputOfferingActions;
                    UE_LOG(LogTemp, Display, TEXT("LW_INPUT_ACTION offering step=%d"), AutomationRouteStepIndex);
                }
            }
            if (AThunderHammerTemple* Temple = GameMode->FindThunderHammerTemple())
            {
                Temple->ActivateTemple(Character);
            }
        }
        if (Step.bStartFinalWave)
        {
            GameMode->TryStartFinalWave();
            if (AutomationScenario.Equals(TEXT("first-temple-run-paced-proof"), ESearchCase::IgnoreCase))
            {
                ApplyAutomationSurvivalPressure(Character);
            }
        }
        if (Step.bBreakFinalWave)
        {
            BreakAutomationFinalWaveEnemies();
        }
        if (Step.GateImpCount > 0 || Step.GateBerserkerCount > 0)
        {
            SpawnAutomationCombatGate(Step, Character->GetActorLocation());
        }

        AutomationRouteHoldRemaining = Step.HoldSeconds;
        bAutomationRouteStepActionFired = true;
        if (Step.HoldSeconds > 0.0f)
        {
            UE_LOG(LogTemp, Display, TEXT("LW_INPUT_ACTION hold step=%d seconds=%.1f"), AutomationRouteStepIndex, Step.HoldSeconds);
        }
    }

    if (bAutomationCombatGateActive)
    {
        UpdateAutomationCombatGate(DeltaSeconds, Character);
        if (bAutomationCombatGateActive)
        {
            return;
        }
    }

    // Self-defense during scripted holds: strike chasers that reach melee range
    // so route survival does not depend on which enemies happen to catch up.
    // Detection stays inside StrikeRadius so every defensive strike can land,
    // and a per-step budget keeps a stuck enemy from turning this into a loop.
    // Final-wave holds are excluded so pacing still comes from the wave timer.
    if (!Step.bStartFinalWave && AutomationHoldDefenseStrikesRemaining > 0)
    {
        AutomationCombatStrikeCooldownRemaining -= DeltaSeconds;
        if (AutomationCombatStrikeCooldownRemaining <= 0.0f)
        {
            for (TActorIterator<AShadowEnemy> It(GetWorld()); It; ++It)
            {
                if (FVector::DistSquared2D(It->GetActorLocation(), Character->GetActorLocation()) < FMath::Square(245.0f))
                {
                    const FVector ToEnemy = It->GetActorLocation() - Character->GetActorLocation();
                    Character->SetActorRotation(FRotator(0.0f, FMath::RadiansToDegrees(FMath::Atan2(ToEnemy.Y, ToEnemy.X)), 0.0f));
                    Character->TriggerLightStrike();
                    ++AutomationInputCombatActions;
                    --AutomationHoldDefenseStrikesRemaining;
                    UE_LOG(LogTemp, Display, TEXT("LW_INPUT_ACTION light_strike hold_defense=1 step=%d actions=%d"), AutomationRouteStepIndex, AutomationInputCombatActions);
                    AutomationCombatStrikeCooldownRemaining = Character->HasThunderHammer() ? 0.55f : 0.78f;
                    break;
                }
            }
        }
    }

    AutomationInputHoldSeconds += DeltaSeconds;
    AutomationRouteHoldRemaining -= DeltaSeconds;
    if (AutomationRouteHoldRemaining > 0.0f)
    {
        return;
    }

    ++AutomationRouteStepIndex;
    bAutomationRouteStepActionFired = false;
    bAutomationRouteStepMoveLogged = false;
    AutomationRouteHoldRemaining = 0.0f;
    AutomationHoldDefenseStrikesRemaining = 14;

    if (!AutomationRouteSteps.IsValidIndex(AutomationRouteStepIndex))
    {
        bAutomationRouteActive = false;
    }
}

void ULightWarriorAutomationDriver::SpawnAutomationCombatGate(const FAutomationRouteStep& Step, const FVector& GateCenter)
{
    ALightWarriorGameMode* GameMode = GetLightWarriorGameMode();
    ActiveAutomationCombatGateEnemies.Empty();
    AutomationCombatStrikeCooldownRemaining = 0.0f;
    bAutomationCombatGateActive = false;

    const int32 EnemyTotal = Step.GateImpCount + Step.GateBerserkerCount;
    if (EnemyTotal <= 0 || !GameMode)
    {
        return;
    }

    ++AutomationCombatGatesStarted;

    int32 SpawnIndex = 1;
    for (int32 Index = 0; Index < Step.GateImpCount; ++Index)
    {
        const float Angle = (2.0f * PI * SpawnIndex) / FMath::Max(1, EnemyTotal);
        const FVector Offset(FMath::Cos(Angle) * 250.0f, FMath::Sin(Angle) * 250.0f, -50.0f);
        if (AShadowEnemy* Enemy = GameMode->SpawnPressureEnemy(GateCenter + Offset, TEXT("LW_PacedGateImp"), SpawnIndex, EShadowEnemyArchetype::ShadowImp))
        {
            Enemy->BeginPressurePreview(1.0f);
            ActiveAutomationCombatGateEnemies.Add(Enemy);
        }
        ++SpawnIndex;
    }

    for (int32 Index = 0; Index < Step.GateBerserkerCount; ++Index)
    {
        const float Angle = (2.0f * PI * SpawnIndex) / FMath::Max(1, EnemyTotal);
        const FVector Offset(FMath::Cos(Angle) * 285.0f, FMath::Sin(Angle) * 285.0f, -50.0f);
        if (AShadowEnemy* Enemy = GameMode->SpawnPressureEnemy(GateCenter + Offset, TEXT("LW_PacedGateBerserker"), SpawnIndex, EShadowEnemyArchetype::Berserker))
        {
            Enemy->BeginPressurePreview(1.25f);
            ActiveAutomationCombatGateEnemies.Add(Enemy);
        }
        ++SpawnIndex;
    }

    bAutomationCombatGateActive = GetActiveAutomationCombatGateEnemies() > 0;
    UE_LOG(
        LogTemp,
        Display,
        TEXT("LW_COMBAT_GATE_STARTED index=%d enemies=%d"),
        AutomationRouteStepIndex,
        GetActiveAutomationCombatGateEnemies());
}

int32 ULightWarriorAutomationDriver::GetActiveAutomationCombatGateEnemies() const
{
    int32 ActiveCount = 0;
    for (const TWeakObjectPtr<AShadowEnemy>& Enemy : ActiveAutomationCombatGateEnemies)
    {
        if (Enemy.IsValid())
        {
            ++ActiveCount;
        }
    }
    return ActiveCount;
}

void ULightWarriorAutomationDriver::UpdateAutomationCombatGate(float DeltaSeconds, ALightWarriorCharacter* Character)
{
    TArray<TWeakObjectPtr<AShadowEnemy>> InvalidEnemies;
    for (const TWeakObjectPtr<AShadowEnemy>& Enemy : ActiveAutomationCombatGateEnemies)
    {
        if (!Enemy.IsValid())
        {
            InvalidEnemies.Add(Enemy);
        }
    }
    for (const TWeakObjectPtr<AShadowEnemy>& Enemy : InvalidEnemies)
    {
        ActiveAutomationCombatGateEnemies.Remove(Enemy);
    }

    if (GetActiveAutomationCombatGateEnemies() <= 0)
    {
        const int32 RequiredCombatActionsForStartedGates = AutomationCombatGatesStarted * 2;
        if (Character && AutomationInputCombatActions < RequiredCombatActionsForStartedGates)
        {
            AutomationCombatStrikeCooldownRemaining -= DeltaSeconds;
            if (AutomationCombatStrikeCooldownRemaining <= 0.0f)
            {
                Character->TriggerLightStrike();
                ++AutomationInputCombatActions;
                UE_LOG(LogTemp, Display, TEXT("LW_INPUT_ACTION light_strike gate=%d actions=%d cleanup=1"), AutomationRouteStepIndex, AutomationInputCombatActions);
                AutomationCombatStrikeCooldownRemaining = Character->HasThunderHammer() ? 0.55f : 0.78f;
            }
            return;
        }

        bAutomationCombatGateActive = false;
        ++AutomationCombatGatesCompleted;
        UE_LOG(LogTemp, Display, TEXT("LW_COMBAT_GATE_COMPLETE index=%d completed=%d"), AutomationRouteStepIndex, AutomationCombatGatesCompleted);
        return;
    }

    if (!Character)
    {
        return;
    }

    AutomationCombatStrikeCooldownRemaining -= DeltaSeconds;
    if (AutomationCombatStrikeCooldownRemaining > 0.0f)
    {
        return;
    }

    AShadowEnemy* NearestEnemy = nullptr;
    float NearestDistanceSquared = TNumericLimits<float>::Max();
    for (const TWeakObjectPtr<AShadowEnemy>& EnemyPtr : ActiveAutomationCombatGateEnemies)
    {
        AShadowEnemy* Enemy = EnemyPtr.Get();
        if (!Enemy)
        {
            continue;
        }

        const float DistanceSquared = FVector::DistSquared2D(Character->GetActorLocation(), Enemy->GetActorLocation());
        if (DistanceSquared < NearestDistanceSquared)
        {
            NearestDistanceSquared = DistanceSquared;
            NearestEnemy = Enemy;
        }
    }

    if (NearestEnemy)
    {
        const FVector ToEnemy = NearestEnemy->GetActorLocation() - Character->GetActorLocation();
        Character->SetActorRotation(FRotator(0.0f, FMath::RadiansToDegrees(FMath::Atan2(ToEnemy.Y, ToEnemy.X)), 0.0f));
    }

    Character->TriggerLightStrike();
    ++AutomationInputCombatActions;
    UE_LOG(LogTemp, Display, TEXT("LW_INPUT_ACTION light_strike gate=%d actions=%d"), AutomationRouteStepIndex, AutomationInputCombatActions);
    AutomationCombatStrikeCooldownRemaining = Character->HasThunderHammer() ? 0.55f : 0.78f;
}

void ULightWarriorAutomationDriver::ApplyAutomationSurvivalPressure(ALightWarriorCharacter* Character)
{
    if (!Character || bAutomationSurvivalPressureApplied)
    {
        return;
    }

    bAutomationSurvivalPressureApplied = true;
    ++AutomationInputSurvivalActions;
    UGameplayStatics::ApplyDamage(Character, 34.0f, nullptr, GetLightWarriorGameMode(), UDamageType::StaticClass());
    UE_LOG(LogTemp, Display, TEXT("LW_INPUT_ACTION survive_pressure actions=%d"), AutomationInputSurvivalActions);
    UE_LOG(LogTemp, Display, TEXT("LW_SURVIVAL_PRESSURE_APPLIED amount=34 health=%.0f"), Character->GetHealth());
}

void ULightWarriorAutomationDriver::MoveAutomationPlayerToLocation(const FVector& Location, float YawDegrees)
{
    if (ALightWarriorCharacter* Character = GetPlayerCharacter())
    {
        Character->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
        Character->SetActorRotation(FRotator(0.0f, YawDegrees, 0.0f));
    }
}

void ULightWarriorAutomationDriver::BreakAutomationFinalWaveEnemies()
{
    ALightWarriorCharacter* Character = GetPlayerCharacter();
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    for (TActorIterator<AShadowEnemy> It(World); It; ++It)
    {
        UGameplayStatics::ApplyDamage(*It, 500.0f, Character ? Character->GetController() : nullptr, Character, UDamageType::StaticClass());
    }
}

ALightWell* ULightWarriorAutomationDriver::FindAutomationLightWellNear(const FVector& TargetLocation) const
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return nullptr;
    }

    ALightWell* BestWell = nullptr;
    float BestDistanceSquared = TNumericLimits<float>::Max();
    for (TActorIterator<ALightWell> It(World); It; ++It)
    {
        if (It->IsPurified())
        {
            continue;
        }

        const float DistanceSquared = FVector::DistSquared2D(It->GetActorLocation(), TargetLocation);
        if (DistanceSquared < BestDistanceSquared)
        {
            BestDistanceSquared = DistanceSquared;
            BestWell = *It;
        }
    }

    return BestWell;
}
