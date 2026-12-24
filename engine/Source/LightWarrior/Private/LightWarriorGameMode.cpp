#include "LightWarriorGameMode.h"
#include "LightWarriorCombatRules.h"
#include "LightWarriorCampaign.h"
#include "HealingPickup.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "Kismet/GameplayStatics.h"
#include "LightWarriorAutomationDriver.h"
#include "LightWarriorCharacter.h"
#include "LightWarriorFieldDressing.h"
#include "LightWarriorHUD.h"
#include "LightWarriorPersistenceSubsystem.h"
#include "LightWarriorProgressionComponent.h"
#include "LightWarriorRunFlowSubsystem.h"
#include "LightWarriorShellSubsystem.h"
#include "LightWell.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ThunderHammerTemple.h"
#include "TimerManager.h"

ALightWarriorGameMode::ALightWarriorGameMode()
{
    PrimaryActorTick.bCanEverTick = true;
    DefaultPawnClass = ALightWarriorCharacter::StaticClass();
    HUDClass = ALightWarriorHUD::StaticClass();
    RemainingRunSeconds = RunDurationSeconds;
}

void ALightWarriorGameMode::BeginPlay()
{
    Super::BeginPlay();

    CampaignLevel = LightWarriorCampaign::IndexForMap(UGameplayStatics::GetCurrentLevelName(this, true));
    AutoSpawnEnemyCount += CampaignLevel * 2;
    FinalWaveImpCount += CampaignLevel;
    FinalWaveBerserkerCount += CampaignLevel;
    RunDurationSeconds += CampaignLevel * 30.0f;
    SpawnHealingSupplies();
    UE_LOG(LogTemp, Display, TEXT("LW_CAMPAIGN_LEVEL index=%d name=%s"), CampaignLevel, LightWarriorCampaign::Name(CampaignLevel));

    SpawnOpeningEnemies();
    BindLightWellObjectives();
    RemainingRunSeconds = RunDurationSeconds;

    // Automation scenarios (except the UI-shell proof) start the run at once;
    // human play waits on the title screen; a retry reload skips the title.
    const TCHAR* CommandLine = FCommandLine::Get();
    const bool bAutomation = FParse::Param(CommandLine, TEXT("LWAutoCapture"));
    FString Scenario;
    FParse::Value(CommandLine, TEXT("LWScenario="), Scenario);
    const bool bShellDrivenScenario = Scenario.Equals(TEXT("ui-shell-proof"), ESearchCase::IgnoreCase)
        || Scenario.Equals(TEXT("campaign-shell-proof"), ESearchCase::IgnoreCase)
        || Scenario.Equals(TEXT("settings-proof"), ESearchCase::IgnoreCase)
        || Scenario.Equals(TEXT("vertical-slice"), ESearchCase::IgnoreCase);

    bool bSkipTitle = false;
    if (UGameInstance* GameInstance = GetGameInstance())
    {
        if (ULightWarriorRunFlowSubsystem* RunFlow = GameInstance->GetSubsystem<ULightWarriorRunFlowSubsystem>())
        {
            bSkipTitle = RunFlow->ConsumeSkipTitleOnNextLoad();
        }
    }

    if (bAutoStartRun || bSkipTitle || (bAutomation && !bShellDrivenScenario))
    {
        StartRun();
    }
}

void ALightWarriorGameMode::RestartPlayer(AController* NewPlayer)
{
    if (!NewPlayer || NewPlayer->GetPawn())
    {
        return;
    }

    const FTransform SpawnTransform(FRotator(0.0f, 90.0f, 0.0f), FVector(-420.0f, 0.0f, 140.0f));
    if (APawn* NewPawn = SpawnDefaultPawnAtTransform(NewPlayer, SpawnTransform))
    {
        NewPlayer->SetPawn(NewPawn);
        NewPlayer->Possess(NewPawn);
        return;
    }

    Super::RestartPlayer(NewPlayer);
}

void ALightWarriorGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (RunState != ELightWarriorRunState::Running)
    {
        return;
    }

    if (IsPlayerDefeated())
    {
        CompleteRun(false);
        return;
    }

    TryStartFinalWave();
    UpdateFinalWave(DeltaSeconds);

    RemainingRunSeconds = FMath::Max(0.0f, RemainingRunSeconds - DeltaSeconds);
    OnRunTimeChanged.Broadcast(RemainingRunSeconds);

    if (RemainingRunSeconds <= 0.0f)
    {
        CompleteRun(false);
    }
}

void ALightWarriorGameMode::StartRun()
{
    PurifiedLightWells = 0;
    bTempleUnlocked = false;
    bFinalWaveStarted = false;
    bFinalWaveCleared = false;
    FinalWaveRemainingSeconds = 0.0f;
    ActiveFinalWaveEnemies.Empty();
    if (AThunderHammerTemple* Temple = FindThunderHammerTemple())
    {
        Temple->SetTempleUnlocked(false);
    }
    RemainingRunSeconds = RunDurationSeconds;
    OnObjectiveProgressChanged.Broadcast(PurifiedLightWells, RequiredLightWells);
    OnRunTimeChanged.Broadcast(RemainingRunSeconds);
    SetRunState(ELightWarriorRunState::Running);
}

void ALightWarriorGameMode::CompleteRun(bool bVictory)
{
    SetRunState(bVictory ? ELightWarriorRunState::Victory : ELightWarriorRunState::Failure);

    // Persist the run's resource totals so Light/Courage/Resonance Shards
    // carry into the next run and the next session.
    if (const ALightWarriorCharacter* Character = Cast<ALightWarriorCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
    {
        if (const ULightWarriorProgressionComponent* Progression = Character->GetProgressionComponent())
        {
            if (UGameInstance* GameInstance = GetGameInstance())
            {
                if (ULightWarriorPersistenceSubsystem* Persistence = GameInstance->GetSubsystem<ULightWarriorPersistenceSubsystem>())
                {
                    Persistence->SaveRunSnapshot(
                        Progression->GetResource(ELightWarriorResource::Light),
                        Progression->GetResource(ELightWarriorResource::Courage),
                        Progression->GetResource(ELightWarriorResource::ResonanceShards),
                        bVictory);
                }
            }
        }
    }

    if (bVictory)
    {
        ClearVictoryField();
        return;
    }

    UWorld* World = GetWorld();
    if (!World || !bRestartAfterFailure)
    {
        return;
    }

    const ULightWarriorAutomationDriver* Automation = World->GetSubsystem<ULightWarriorAutomationDriver>();
    if (Automation && Automation->ShouldSuppressFailureRestart())
    {
        return;
    }

    // When the menu shell owns the flow, the result screen offers Retry
    // instead of the legacy timed auto-restart.
    const ULightWarriorShellSubsystem* Shell = World->GetSubsystem<ULightWarriorShellSubsystem>();
    if (Shell && Shell->HandlesResultFlow())
    {
        return;
    }

    FTimerHandle RestartTimerHandle;
    World->GetTimerManager().SetTimer(
        RestartTimerHandle,
        this,
        &ALightWarriorGameMode::RestartLevelAfterFailure,
        FailureRestartDelaySeconds,
        false);
}

void ALightWarriorGameMode::ClearVictoryField()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    ActiveFinalWaveEnemies.Empty();

    TArray<AShadowEnemy*> RemainingShadows;
    for (TActorIterator<AShadowEnemy> It(World); It; ++It)
    {
        RemainingShadows.Add(*It);
    }

    for (AShadowEnemy* Enemy : RemainingShadows)
    {
        if (Enemy)
        {
            Enemy->Destroy();
        }
    }

    FLightWarriorFieldDressing::SpawnVictoryFieldPayoff(World, GetFinalWaveCenter());
}

void ALightWarriorGameMode::SpawnOpeningEnemies()
{
    UWorld* World = GetWorld();
    if (!bSpawnOpeningEnemies || !World)
    {
        return;
    }

    for (TActorIterator<AShadowEnemy> It(World); It; ++It)
    {
        return; // Shadows already present (map-placed or carried over); do not double-spawn.
    }

    SpawnPressureEnemy(FVector(910.0f, -260.0f, 90.0f), TEXT("LW_FirstWellSentinel"), 1, EShadowEnemyArchetype::ShadowImp);
    SpawnPressureEnemy(FVector(1030.0f, 300.0f, 90.0f), TEXT("LW_FirstWellSentinel"), 2, EShadowEnemyArchetype::Berserker);

    const float EnemyRingRadius = 2300.0f;
    for (int32 Index = 0; Index < AutoSpawnEnemyCount; ++Index)
    {
        const float AngleRadians = (2.0f * PI * Index) / FMath::Max(1, AutoSpawnEnemyCount);
        const FVector EnemyLocation(
            FMath::Cos(AngleRadians) * EnemyRingRadius,
            FMath::Sin(AngleRadians) * EnemyRingRadius,
            0.0f);

        SpawnPressureEnemy(
            EnemyLocation,
            TEXT("LW_ShadowEnemy"),
            Index + 1,
            Index % 3 == 0 ? EShadowEnemyArchetype::Berserker : EShadowEnemyArchetype::ShadowImp);
    }
}

void ALightWarriorGameMode::SpawnHealingSupplies()
{
    auto Supply = [this](FVector Location, int32 Tier)
    {
        FTransform Transform(FRotator::ZeroRotator, Location);
        AHealingPickup* Pickup = GetWorld()->SpawnActorDeferred<AHealingPickup>(AHealingPickup::StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if (Pickup) { Pickup->SetTier(Tier); Pickup->FinishSpawning(Transform); }
    };
    Supply(FVector(-420,220,0), 0);
    for (int32 Index = 0; Index < 3; ++Index)
    {
        const FVector Well = LightWarriorCampaign::WellPosition(CampaignLevel, Index);
        const FVector Inward = (-Well).GetSafeNormal2D();
        Supply(Well + Inward * 350.0f + FVector(-Inward.Y, Inward.X, 0) * 180.0f, Index);
    }
    Supply(FVector(500,1700,0), 2);
    Supply(FVector(-850,450,0), 1);
}

bool ALightWarriorGameMode::IsPlayerDefeated() const
{
    const ALightWarriorCharacter* Character = Cast<ALightWarriorCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
    return Character && Character->IsDefeated();
}

int32 ALightWarriorGameMode::GetActiveFinalWaveEnemies() const
{
    int32 ActiveCount = 0;
    for (const TWeakObjectPtr<AShadowEnemy>& Enemy : ActiveFinalWaveEnemies)
    {
        if (Enemy.IsValid())
        {
            ++ActiveCount;
        }
    }
    return ActiveCount;
}

void ALightWarriorGameMode::RestartLevelAfterFailure()
{
    if (GetWorld() && RunState == ELightWarriorRunState::Failure)
    {
        const FString CurrentLevelName = UGameplayStatics::GetCurrentLevelName(this, true);
        UGameplayStatics::OpenLevel(this, FName(*CurrentLevelName));
    }
}

void ALightWarriorGameMode::BindLightWellObjectives()
{
    int32 DiscoveredLightWells = 0;
    for (TActorIterator<ALightWell> It(GetWorld()); It; ++It)
    {
        ++DiscoveredLightWells;
        It->OnPurificationStarted.AddDynamic(this, &ALightWarriorGameMode::HandleLightWellPurificationStarted);
        It->OnPurified.AddDynamic(this, &ALightWarriorGameMode::HandleLightWellPurified);
    }

    if (DiscoveredLightWells > 0)
    {
        RequiredLightWells = FMath::Min(RequiredLightWells, DiscoveredLightWells);
    }

    RequiredLightWells = FMath::Max(1, RequiredLightWells);
    OnObjectiveProgressChanged.Broadcast(PurifiedLightWells, RequiredLightWells);
}

void ALightWarriorGameMode::HandleLightWellPurificationStarted(ALightWell* LightWell)
{
    if (!LightWell || RunState != ELightWarriorRunState::Running || LightWellsWithPressure.Contains(LightWell))
    {
        return;
    }

    LightWellsWithPressure.Add(LightWell);
    const int32 Stage = FMath::Clamp(LightWellsWithPressure.Num(), 1, 3);
    LightWell->SetEncounterStage(Stage);
    SpawnLightWellPressure(LightWell, 2 + Stage + CampaignLevel, 660.0f, TEXT("LW_LightWellPressure"));
    UE_LOG(LogTemp, Display, TEXT("LW_SANCTUARY_ENCOUNTER stage=%d defenders=%d well=%s"), Stage, 2 + Stage + CampaignLevel, *LightWell->GetName());
}

void ALightWarriorGameMode::HandleLightWellPurified(ALightWell* LightWell)
{
    if (RunState != ELightWarriorRunState::Running)
    {
        return;
    }

    ++PurifiedLightWells;
    OnObjectiveProgressChanged.Broadcast(PurifiedLightWells, RequiredLightWells);

    if (PurifiedLightWells >= RequiredLightWells)
    {
        bTempleUnlocked = true;
        if (AThunderHammerTemple* Temple = FindThunderHammerTemple())
        {
            Temple->SetTempleUnlocked(true);
        }
        FLightWarriorFieldDressing::SpawnTempleUnlockRewards(GetWorld(), FindThunderHammerTemple());
    }
}

void ALightWarriorGameMode::ForceObjectivesCompleteForAutomation()
{
    PurifiedLightWells = RequiredLightWells;
    bTempleUnlocked = true;
    OnObjectiveProgressChanged.Broadcast(PurifiedLightWells, RequiredLightWells);
    if (AThunderHammerTemple* Temple = FindThunderHammerTemple())
    {
        Temple->SetTempleUnlocked(true);
    }
    FLightWarriorFieldDressing::SpawnTempleUnlockRewards(GetWorld(), FindThunderHammerTemple());
}

void ALightWarriorGameMode::SpawnLightWellPressure(ALightWell* LightWell, int32 EnemyCount, float SpawnRadius, const TCHAR* LabelPrefix)
{
    if (!LightWell || !GetWorld())
    {
        return;
    }

    const FVector WellLocation = LightWell->GetActorLocation();
    const FVector TowardOrigin = (-FVector(WellLocation.X, WellLocation.Y, 0.0f)).GetSafeNormal();
    const FVector Tangent(-TowardOrigin.Y, TowardOrigin.X, 0.0f);

    for (int32 Index = 0; Index < EnemyCount; ++Index)
    {
        const float SideOffset = (Index - (EnemyCount - 1) * 0.5f) * 260.0f;
        const FVector SpawnLocation = WellLocation + TowardOrigin * SpawnRadius + Tangent * SideOffset + FVector(0.0f, 0.0f, 90.0f);
        const EShadowEnemyArchetype Archetype = Index >= EnemyCount - (EnemyCount >= 5 ? 2 : 1) ? EShadowEnemyArchetype::Berserker : EShadowEnemyArchetype::ShadowImp;
        SpawnPressureEnemy(SpawnLocation, LabelPrefix, Index + 1, Archetype);
    }
}

AShadowEnemy* ALightWarriorGameMode::SpawnPressureEnemy(const FVector& SpawnLocation, const TCHAR* LabelPrefix, int32 Index, EShadowEnemyArchetype Archetype)
{
    if (!GetWorld())
    {
        return nullptr;
    }

    // Deferred so the enemy knows its type before BeginPlay dresses it.
    const FTransform SpawnTransform(FRotator::ZeroRotator, SpawnLocation);
    AShadowEnemy* Enemy = GetWorld()->SpawnActorDeferred<AShadowEnemy>(AShadowEnemy::StaticClass(), SpawnTransform, nullptr, nullptr,
        ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
    if (Enemy)
    {
        Enemy->ConfigureArchetype(Archetype);
        Enemy->FinishSpawning(SpawnTransform);
#if WITH_EDITOR
        Enemy->SetActorLabel(FString::Printf(TEXT("%s_%02d"), LabelPrefix, Index));
#endif
    }

    return Enemy;
}

AThunderHammerTemple* ALightWarriorGameMode::FindThunderHammerTemple() const
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return nullptr;
    }

    for (TActorIterator<AThunderHammerTemple> It(World); It; ++It)
    {
        return *It;
    }

    return nullptr;
}

FVector ALightWarriorGameMode::GetFinalWaveCenter() const
{
    if (const AThunderHammerTemple* Temple = FindThunderHammerTemple())
    {
        return Temple->GetActorLocation() + FVector(0.0f, -660.0f, 0.0f);
    }

    return FVector(0.0f, 1540.0f, 0.0f);
}

void ALightWarriorGameMode::TryStartFinalWave()
{
    if (RunState != ELightWarriorRunState::Running || bFinalWaveStarted || PurifiedLightWells < RequiredLightWells)
    {
        return;
    }

    const ALightWarriorCharacter* Character = Cast<ALightWarriorCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
    if (Character && Character->HasThunderHammer())
    {
        StartFinalWave();
    }
}

void ALightWarriorGameMode::StartFinalWave()
{
    if (!GetWorld() || bFinalWaveStarted)
    {
        return;
    }

    bFinalWaveStarted = true;
    bBossSpawned = false;
    bPhaseTwoReinforcements = false;
    SanctuaryBoss.Reset();
    FinalWaveRemainingSeconds = FinalWaveDurationSeconds;
    ActiveFinalWaveEnemies.Empty();

    const FVector Center = GetFinalWaveCenter();
    int32 SpawnIndex = 1;

    for (int32 Index = 0; Index < FinalWaveImpCount; ++Index)
    {
        const float Angle = (-145.0f + 72.0f * Index) * PI / 180.0f;
        const FVector Offset(FMath::Cos(Angle) * 640.0f, FMath::Sin(Angle) * 420.0f, 90.0f);
        if (AShadowEnemy* Enemy = SpawnPressureEnemy(Center + Offset, TEXT("LW_FinalWaveImp"), SpawnIndex++, EShadowEnemyArchetype::ShadowImp))
        {
            Enemy->BeginPressurePreview(FinalWaveEntryPreviewSeconds);
            if (Index == 0)
            {
                Enemy->PulseHitFeedback(0.65f);
            }
            ActiveFinalWaveEnemies.Add(Enemy);
            Enemy->OnDestroyed.AddDynamic(this, &ALightWarriorGameMode::HandleFinalWaveEnemyDestroyed);
        }
    }

    for (int32 Index = 0; Index < FinalWaveBerserkerCount; ++Index)
    {
        const float Side = Index % 2 == 0 ? -1.0f : 1.0f;
        const FVector Offset(Side * 760.0f, -120.0f + Index * 320.0f, 90.0f);
        if (AShadowEnemy* Enemy = SpawnPressureEnemy(Center + Offset, TEXT("LW_FinalWaveBerserker"), Index + 1, EShadowEnemyArchetype::Berserker))
        {
            Enemy->BeginPressurePreview(FinalWaveEntryPreviewSeconds);
            if (Index == 0)
            {
                Enemy->PulseHitFeedback(0.65f);
            }
            ActiveFinalWaveEnemies.Add(Enemy);
            Enemy->OnDestroyed.AddDynamic(this, &ALightWarriorGameMode::HandleFinalWaveEnemyDestroyed);
        }
    }

    if (AShadowEnemy* Sovereign = SpawnPressureEnemy(Center + FVector(0.0f, 520.0f, 90.0f), TEXT("LW_FinalWaveSovereign"), 1, EShadowEnemyArchetype::CorruptionSovereign))
    {
        SanctuaryBoss = Sovereign;
        bBossSpawned = true;
        Sovereign->BeginPressurePreview(FinalWaveEntryPreviewSeconds + 1.4f);
        Sovereign->PulseHitFeedback(0.9f);
        ActiveFinalWaveEnemies.Add(Sovereign);
        Sovereign->OnDestroyed.AddDynamic(this, &ALightWarriorGameMode::HandleFinalWaveEnemyDestroyed);
        UE_LOG(LogTemp, Display, TEXT("LW_FINAL_WAVE_SOVEREIGN spawned=1 location=%s"), *Sovereign->GetActorLocation().ToCompactString());
    }
}

void ALightWarriorGameMode::UpdateFinalWave(float DeltaSeconds)
{
    if (!bFinalWaveStarted || bFinalWaveCleared || RunState != ELightWarriorRunState::Running)
    {
        return;
    }

    FinalWaveRemainingSeconds = FMath::Max(0.0f, FinalWaveRemainingSeconds - DeltaSeconds);

    TArray<TWeakObjectPtr<AShadowEnemy>> InvalidEnemies;
    for (const TWeakObjectPtr<AShadowEnemy>& Enemy : ActiveFinalWaveEnemies)
    {
        if (!Enemy.IsValid())
        {
            InvalidEnemies.Add(Enemy);
        }
    }
    for (const TWeakObjectPtr<AShadowEnemy>& Enemy : InvalidEnemies)
    {
        ActiveFinalWaveEnemies.Remove(Enemy);
    }

    if (SanctuaryBoss.IsValid() && !SanctuaryBoss->IsDying() && SanctuaryBoss->GetSovereignPhase() >= 2 && !bPhaseTwoReinforcements)
    {
        bPhaseTwoReinforcements = true;
        for (int32 Index = 0; Index < 2; ++Index)
        {
            const FVector Offset(Index == 0 ? -650.0f : 650.0f, -200.0f, 90.0f);
            if (AShadowEnemy* Guard = SpawnPressureEnemy(GetFinalWaveCenter() + Offset, TEXT("LW_SovereignGuard"), Index, EShadowEnemyArchetype::ShadowImp))
            {
                Guard->BeginPressurePreview(1.5f);
                ActiveFinalWaveEnemies.Add(Guard);
                Guard->OnDestroyed.AddDynamic(this, &ALightWarriorGameMode::HandleFinalWaveEnemyDestroyed);
            }
        }
        UE_LOG(LogTemp, Display, TEXT("LW_SANCTUARY_REINFORCEMENTS phase=2 count=2"));
    }
    if (LightWarriorCombat::SanctuaryCleared(GetActiveFinalWaveEnemies(), bBossSpawned))
    {
        bFinalWaveCleared = true;
        CompleteRun(true);
    }
    else if (FinalWaveRemainingSeconds <= 0.0f)
    {
        UE_LOG(LogTemp, Display, TEXT("LW_SANCTUARY_TIMEOUT defenders=%d boss_spawned=%d"), GetActiveFinalWaveEnemies(), bBossSpawned);
        CompleteRun(false);
    }
}

void ALightWarriorGameMode::HandleFinalWaveEnemyDestroyed(AActor* DestroyedActor)
{
    if (AShadowEnemy* Enemy = Cast<AShadowEnemy>(DestroyedActor))
    {
        ActiveFinalWaveEnemies.Remove(Enemy);
    }
}

void ALightWarriorGameMode::SetRunState(ELightWarriorRunState NewState)
{
    if (RunState == NewState)
    {
        return;
    }

    RunState = NewState;
    OnRunStateChanged.Broadcast(RunState);
}
