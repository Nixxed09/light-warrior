#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LightWarriorShellWidget.generated.h"

class UBorder;
class UButton;
class USlider;
class UTextBlock;
class UVerticalBox;
class ULightWarriorShellSubsystem;

UENUM()
enum class ELightWarriorShellScreen : uint8
{
    Title,
    Pause,
    ResultVictory,
    ResultFailure,
    Settings,
    LevelSelect
};

// Full-screen menu widget built entirely in C++ (no Blueprint asset needed).
// One class covers title, pause, and result screens; the shell subsystem owns
// the flow and receives button events.
UCLASS()
class LIGHTWARRIOR_API ULightWarriorShellWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void ConfigureScreen(ELightWarriorShellScreen InScreen, ULightWarriorShellSubsystem* InShell, const FString& InStatsLine);

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;

private:
    UFUNCTION()
    void HandlePrimaryClicked();

    UFUNCTION()
    void HandleSecondaryClicked();

    UFUNCTION()
    void HandleTertiaryClicked();

    UFUNCTION()
    void HandleQuaternaryClicked();

    UFUNCTION()
    void HandleMusicVolumeChanged(float Value);

    UFUNCTION()
    void HandleSfxVolumeChanged(float Value);

    UFUNCTION()
    void HandleSensitivityChanged(float Value);

    UButton* AddMenuButton(UVerticalBox* Container, const FString& Label, FName Action);
    USlider* AddSettingsSlider(UVerticalBox* Container, const FString& Label, float MinValue, float MaxValue, float Value);
    void BuildContent();
    void NotifySettingsChanged();

    UPROPERTY()
    TObjectPtr<UBorder> RootBorder;

    UPROPERTY()
    TWeakObjectPtr<ULightWarriorShellSubsystem> Shell;

    UPROPERTY()
    TObjectPtr<USlider> MusicSlider;

    UPROPERTY()
    TObjectPtr<USlider> SfxSlider;

    UPROPERTY()
    TObjectPtr<USlider> SensitivitySlider;

    ELightWarriorShellScreen Screen = ELightWarriorShellScreen::Title;
    FString StatsLine;
    FName PrimaryAction;
    FName SecondaryAction;
    FName TertiaryAction;
    FName QuaternaryAction;
    bool bContentBuilt = false;
};
