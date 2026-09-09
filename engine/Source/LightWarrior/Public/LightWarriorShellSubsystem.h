#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LightWarriorGameMode.h"
#include "LightWarriorShellWidget.h"
#include "LightWarriorShellSubsystem.generated.h"

// Drives the menu shell: title screen before a run, pause menu during a run,
// and win/lose result screens with retry - all without leaving the map or
// restarting the editor. Inactive during -LWAutoCapture automation except for
// the dedicated ui-shell-proof scenario.
UCLASS()
class LIGHTWARRIOR_API ULightWarriorShellSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

    // True when the shell owns the menu flow for this session (suppresses the
    // legacy auto-restart after failure).
    bool HandlesResultFlow() const { return bShellFlowActive; }

    void HandleShellAction(FName Action);
    void TogglePauseMenu();

    // Settings screen data flow (widget <-> persistence).
    void GetSettings(float& OutMusicVolume, float& OutSfxVolume, float& OutSensitivity) const;
    void HandleSettingsChanged(float MusicVolume, float SfxVolume, float Sensitivity);

    // Automation entry points for the ui-shell-proof capture.
    void AutomationClickPlay() { HandleShellAction(TEXT("Play")); }
    void AutomationClickRetry() { HandleShellAction(TEXT("Retry")); }

private:
    UFUNCTION()
    void HandleRunStateChanged(ELightWarriorRunState NewState);

    void ShowScreen(ELightWarriorShellScreen Screen);
    void ShowTitleIfWaiting();
    void ShowResultScreen();
    void CloseScreen(bool bRestoreGameInput);
    void StartRunFromShell();
    void RetryRun();
    void TravelToArena(int32 Index);
    void QuitToTitle();
    FString BuildStatsLine() const;
    ALightWarriorGameMode* GetLightWarriorGameMode() const;

    UPROPERTY()
    TObjectPtr<ULightWarriorShellWidget> ActiveWidget;

    FTimerHandle ResultDelayHandle;
    bool bShellFlowActive = false;
    bool bPauseMenuOpen = false;
    ELightWarriorShellScreen SettingsReturnScreen = ELightWarriorShellScreen::Title;
    float PendingMusicVolume = 0.8f;
    float PendingSfxVolume = 1.0f;
    float PendingSensitivity = 1.0f;
};
