#include "LightWarriorShellSubsystem.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "LightWarriorCharacter.h"
#include "LightWarriorCampaign.h"
#include "LightWarriorMusicSubsystem.h"
#include "LightWarriorPersistenceSubsystem.h"
#include "LightWarriorProgressionComponent.h"
#include "LightWarriorRunFlowSubsystem.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"

namespace
{
bool ShouldShellDriveFlow()
{
    const TCHAR* CommandLine = FCommandLine::Get();
    if (!FParse::Param(CommandLine, TEXT("LWAutoCapture")))
    {
        return true;
    }

    FString Scenario;
    FParse::Value(CommandLine, TEXT("LWScenario="), Scenario);
    return Scenario.Equals(TEXT("ui-shell-proof"), ESearchCase::IgnoreCase)
        || Scenario.Equals(TEXT("campaign-shell-proof"), ESearchCase::IgnoreCase)
        || Scenario.Equals(TEXT("settings-proof"), ESearchCase::IgnoreCase)
        || Scenario.Equals(TEXT("vertical-slice"), ESearchCase::IgnoreCase);
}
}

bool ULightWarriorShellSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void ULightWarriorShellSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);

    if (!InWorld.IsGameWorld())
    {
        return;
    }

    bShellFlowActive = ShouldShellDriveFlow();
    if (!bShellFlowActive)
    {
        return;
    }

    ALightWarriorGameMode* GameMode = GetLightWarriorGameMode();
    if (!GameMode)
    {
        return;
    }

    GameMode->OnRunStateChanged.AddDynamic(this, &ULightWarriorShellSubsystem::HandleRunStateChanged);

    // World subsystems begin play before the game mode does, so the auto-start
    // decision (retry reload, forced start) has not run yet. Defer the title
    // check until after actor BeginPlay has dispatched.
    InWorld.GetTimerManager().SetTimer(
        ResultDelayHandle,
        FTimerDelegate::CreateUObject(this, &ULightWarriorShellSubsystem::ShowTitleIfWaiting),
        0.1f,
        false);
}

void ULightWarriorShellSubsystem::ShowTitleIfWaiting()
{
    const ALightWarriorGameMode* GameMode = GetLightWarriorGameMode();
    if (GameMode && GameMode->GetRunState() == ELightWarriorRunState::Waiting)
    {
        ShowScreen(ELightWarriorShellScreen::Title);
    }
}

ALightWarriorGameMode* ULightWarriorShellSubsystem::GetLightWarriorGameMode() const
{
    UWorld* World = GetWorld();
    return World ? Cast<ALightWarriorGameMode>(World->GetAuthGameMode()) : nullptr;
}

void ULightWarriorShellSubsystem::HandleRunStateChanged(ELightWarriorRunState NewState)
{
    if (NewState != ELightWarriorRunState::Victory && NewState != ELightWarriorRunState::Failure)
    {
        return;
    }

    if (bPauseMenuOpen)
    {
        CloseScreen(false);
        bPauseMenuOpen = false;
        UGameplayStatics::SetGamePaused(GetWorld(), false);
    }

    // Let the victory payoff or defeat moment read on screen before the modal.
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimer(
            ResultDelayHandle,
            FTimerDelegate::CreateUObject(this, &ULightWarriorShellSubsystem::ShowResultScreen),
            2.2f,
            false);
    }
}

void ULightWarriorShellSubsystem::ShowResultScreen()
{
    const ALightWarriorGameMode* GameMode = GetLightWarriorGameMode();
    if (!GameMode)
    {
        return;
    }

    if (GameMode->GetRunState() == ELightWarriorRunState::Victory)
    {
        ShowScreen(ELightWarriorShellScreen::ResultVictory);
    }
    else if (GameMode->GetRunState() == ELightWarriorRunState::Failure)
    {
        ShowScreen(ELightWarriorShellScreen::ResultFailure);
    }
}

FString ULightWarriorShellSubsystem::BuildStatsLine() const
{
    const ALightWarriorCharacter* Character = Cast<ALightWarriorCharacter>(UGameplayStatics::GetPlayerCharacter(GetWorld(), 0));
    const ULightWarriorProgressionComponent* Progression = Character ? Character->GetProgressionComponent() : nullptr;
    if (!Progression)
    {
        return FString();
    }

    return FString::Printf(
        TEXT("Light %.0f   |   Courage %.0f   |   Resonance Shards %.0f"),
        Progression->GetResource(ELightWarriorResource::Light),
        Progression->GetResource(ELightWarriorResource::Courage),
        Progression->GetResource(ELightWarriorResource::ResonanceShards));
}

void ULightWarriorShellSubsystem::ShowScreen(ELightWarriorShellScreen Screen)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    CloseScreen(false);

    ActiveWidget = CreateWidget<ULightWarriorShellWidget>(World, ULightWarriorShellWidget::StaticClass());
    if (!ActiveWidget)
    {
        return;
    }

    const bool bResultScreen = Screen == ELightWarriorShellScreen::ResultVictory || Screen == ELightWarriorShellScreen::ResultFailure;
    ActiveWidget->ConfigureScreen(Screen, this, bResultScreen ? BuildStatsLine() : FString());
    ActiveWidget->SetIsFocusable(true);
    ActiveWidget->AddToViewport(50);

    if (APlayerController* PlayerController = UGameplayStatics::GetPlayerController(World, 0))
    {
        if (Screen == ELightWarriorShellScreen::Pause)
        {
            // GameAndUI keeps the pause key able to close the menu again.
            FInputModeGameAndUI InputMode;
            InputMode.SetWidgetToFocus(ActiveWidget->TakeWidget());
            InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
            PlayerController->SetInputMode(InputMode);
        }
        else
        {
            FInputModeUIOnly InputMode;
            InputMode.SetWidgetToFocus(ActiveWidget->TakeWidget());
            InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
            PlayerController->SetInputMode(InputMode);
        }
        PlayerController->SetShowMouseCursor(true);
    }

    UE_LOG(LogTemp, Display, TEXT("LW_SHELL_SCREEN shown=%d"), static_cast<int32>(Screen));
}

void ULightWarriorShellSubsystem::CloseScreen(bool bRestoreGameInput)
{
    if (ActiveWidget)
    {
        ActiveWidget->RemoveFromParent();
        ActiveWidget = nullptr;
    }

    if (bRestoreGameInput)
    {
        if (APlayerController* PlayerController = UGameplayStatics::GetPlayerController(GetWorld(), 0))
        {
            PlayerController->SetInputMode(FInputModeGameOnly());
            PlayerController->SetShowMouseCursor(false);
        }
    }
}

void ULightWarriorShellSubsystem::GetSettings(float& OutMusicVolume, float& OutSfxVolume, float& OutSensitivity) const
{
    OutMusicVolume = 0.8f;
    OutSfxVolume = 1.0f;
    OutSensitivity = 1.0f;
    if (UWorld* World = GetWorld())
    {
        if (UGameInstance* GameInstance = World->GetGameInstance())
        {
            if (const ULightWarriorPersistenceSubsystem* Persistence = GameInstance->GetSubsystem<ULightWarriorPersistenceSubsystem>())
            {
                OutMusicVolume = Persistence->GetMusicVolume();
                OutSfxVolume = Persistence->GetSfxVolume();
                OutSensitivity = Persistence->GetMouseSensitivity();
            }
        }
    }
}

void ULightWarriorShellSubsystem::HandleSettingsChanged(float MusicVolume, float SfxVolume, float Sensitivity)
{
    PendingMusicVolume = MusicVolume;
    PendingSfxVolume = SfxVolume;
    PendingSensitivity = Sensitivity;

    // Live preview: music volume applies immediately.
    if (UWorld* World = GetWorld())
    {
        if (ULightWarriorMusicSubsystem* Music = World->GetSubsystem<ULightWarriorMusicSubsystem>())
        {
            Music->ApplyMusicVolume(MusicVolume);
        }
    }
}

void ULightWarriorShellSubsystem::HandleShellAction(FName Action)
{
    if (Action == TEXT("Play"))
    {
        StartRunFromShell();
    }
    else if (Action == TEXT("LevelSelect"))
    {
        ShowScreen(ELightWarriorShellScreen::LevelSelect);
    }
    else if (Action == TEXT("SelectBack"))
    {
        ShowScreen(ELightWarriorShellScreen::Title);
    }
    else if (Action == TEXT("Arena0") || Action == TEXT("Arena1") || Action == TEXT("Arena2"))
    {
        if (const auto* Mode = GetLightWarriorGameMode(); Mode && Mode->GetRunState() == ELightWarriorRunState::Waiting)
            TravelToArena(Action == TEXT("Arena0") ? 0 : Action == TEXT("Arena1") ? 1 : 2);
    }
    else if (Action == TEXT("NextLevel"))
    {
        if (const auto* Mode = GetLightWarriorGameMode(); Mode && Mode->GetRunState() == ELightWarriorRunState::Victory
            && Mode->GetCampaignLevel() + 1 < LightWarriorCampaign::LevelCount)
            TravelToArena(Mode->GetCampaignLevel() + 1);
    }
    else if (Action == TEXT("Settings"))
    {
        SettingsReturnScreen = bPauseMenuOpen ? ELightWarriorShellScreen::Pause : ELightWarriorShellScreen::Title;
        GetSettings(PendingMusicVolume, PendingSfxVolume, PendingSensitivity);
        ShowScreen(ELightWarriorShellScreen::Settings);
    }
    else if (Action == TEXT("SettingsBack"))
    {
        if (UWorld* World = GetWorld())
        {
            if (UGameInstance* GameInstance = World->GetGameInstance())
            {
                if (ULightWarriorPersistenceSubsystem* Persistence = GameInstance->GetSubsystem<ULightWarriorPersistenceSubsystem>())
                {
                    Persistence->SaveSettings(PendingMusicVolume, PendingSfxVolume, PendingSensitivity);
                }
            }
        }
        ShowScreen(SettingsReturnScreen);
    }
    else if (Action == TEXT("Resume"))
    {
        TogglePauseMenu();
    }
    else if (Action == TEXT("Retry"))
    {
        RetryRun();
    }
    else if (Action == TEXT("Title"))
    {
        QuitToTitle();
    }
    else if (Action == TEXT("Quit"))
    {
        UKismetSystemLibrary::QuitGame(GetWorld(), UGameplayStatics::GetPlayerController(GetWorld(), 0), EQuitPreference::Quit, false);
    }
}

void ULightWarriorShellSubsystem::StartRunFromShell()
{
    CloseScreen(true);
    if (ALightWarriorGameMode* GameMode = GetLightWarriorGameMode())
    {
        if (GameMode->GetRunState() == ELightWarriorRunState::Waiting)
        {
            GameMode->StartRun();
            UE_LOG(LogTemp, Display, TEXT("LW_SHELL_ACTION play=1"));
        }
    }
}

void ULightWarriorShellSubsystem::TogglePauseMenu()
{
    if (!bShellFlowActive)
    {
        return;
    }

    ALightWarriorGameMode* GameMode = GetLightWarriorGameMode();
    if (!GameMode || GameMode->GetRunState() != ELightWarriorRunState::Running)
    {
        return;
    }

    if (bPauseMenuOpen)
    {
        bPauseMenuOpen = false;
        CloseScreen(true);
        UGameplayStatics::SetGamePaused(GetWorld(), false);
        UE_LOG(LogTemp, Display, TEXT("LW_SHELL_ACTION resume=1"));
    }
    else
    {
        bPauseMenuOpen = true;
        UGameplayStatics::SetGamePaused(GetWorld(), true);
        ShowScreen(ELightWarriorShellScreen::Pause);
        UE_LOG(LogTemp, Display, TEXT("LW_SHELL_ACTION pause=1"));
    }
}

void ULightWarriorShellSubsystem::RetryRun()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    if (bPauseMenuOpen)
    {
        bPauseMenuOpen = false;
        UGameplayStatics::SetGamePaused(World, false);
    }

    if (UGameInstance* GameInstance = World->GetGameInstance())
    {
        if (ULightWarriorRunFlowSubsystem* RunFlow = GameInstance->GetSubsystem<ULightWarriorRunFlowSubsystem>())
        {
            RunFlow->RequestSkipTitleOnNextLoad();
            RunFlow->MarkUIShellRetryTriggered();
        }
    }

    UE_LOG(LogTemp, Display, TEXT("LW_SHELL_ACTION retry=1"));
    const FString CurrentLevelName = UGameplayStatics::GetCurrentLevelName(World, true);
    UGameplayStatics::OpenLevel(World, FName(*CurrentLevelName));
}

void ULightWarriorShellSubsystem::TravelToArena(int32 Index)
{
    UWorld* World = GetWorld();
    if (!World || Index < 0 || Index >= LightWarriorCampaign::LevelCount) return;
    bPauseMenuOpen = false;
    UGameplayStatics::SetGamePaused(World, false);
    if (UGameInstance* Instance = World->GetGameInstance())
        if (auto* Flow = Instance->GetSubsystem<ULightWarriorRunFlowSubsystem>())
            Flow->RequestSkipTitleOnNextLoad();
    UE_LOG(LogTemp, Display, TEXT("LW_SHELL_ACTION travel_arena=%d"), Index + 1);
    UGameplayStatics::OpenLevel(World, FName(LightWarriorCampaign::MapPath(Index)));
}

void ULightWarriorShellSubsystem::QuitToTitle()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    if (bPauseMenuOpen)
    {
        bPauseMenuOpen = false;
        UGameplayStatics::SetGamePaused(World, false);
    }

    UE_LOG(LogTemp, Display, TEXT("LW_SHELL_ACTION quit_to_title=1"));
    const FString CurrentLevelName = UGameplayStatics::GetCurrentLevelName(World, true);
    UGameplayStatics::OpenLevel(World, FName(*CurrentLevelName));
}
