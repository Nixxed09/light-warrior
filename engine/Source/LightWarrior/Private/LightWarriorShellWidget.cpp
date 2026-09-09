#include "LightWarriorShellWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "LightWarriorShellSubsystem.h"
#include "LightWarriorCampaign.h"
#include "Kismet/GameplayStatics.h"

namespace
{
const FLinearColor GoldText(1.0f, 0.85f, 0.35f, 1.0f);
const FLinearColor CyanText(0.55f, 0.93f, 1.0f, 1.0f);
const FLinearColor BodyText(0.92f, 0.95f, 0.97f, 1.0f);
const FLinearColor FailureText(1.0f, 0.42f, 0.32f, 1.0f);

UTextBlock* MakeText(UWidgetTree* Tree, const FString& Value, int32 Size, const FLinearColor& Color, bool bBold)
{
    UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
    Text->SetText(FText::FromString(Value));
    Text->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size));
    Text->SetColorAndOpacity(FSlateColor(Color));
    Text->SetJustification(ETextJustify::Center);
    return Text;
}
}

void ULightWarriorShellWidget::ConfigureScreen(ELightWarriorShellScreen InScreen, ULightWarriorShellSubsystem* InShell, const FString& InStatsLine)
{
    Screen = InScreen;
    Shell = InShell;
    StatsLine = InStatsLine;

    if (bContentBuilt)
    {
        bContentBuilt = false;
        BuildContent();
    }
}

TSharedRef<SWidget> ULightWarriorShellWidget::RebuildWidget()
{
    if (!RootBorder && WidgetTree)
    {
        RootBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ShellRoot"));
        WidgetTree->RootWidget = RootBorder;
    }

    TSharedRef<SWidget> Built = Super::RebuildWidget();
    BuildContent();
    return Built;
}

void ULightWarriorShellWidget::BuildContent()
{
    if (bContentBuilt || !RootBorder || !WidgetTree)
    {
        return;
    }
    bContentBuilt = true;

    RootBorder->SetBrushColor(FLinearColor(0.008f, 0.012f, 0.02f, Screen == ELightWarriorShellScreen::Title ? 0.82f : 0.66f));
    RootBorder->SetHorizontalAlignment(HAlign_Center);
    RootBorder->SetVerticalAlignment(VAlign_Center);
    RootBorder->ClearChildren();

    UVerticalBox* Menu = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ShellMenu"));
    RootBorder->AddChild(Menu);

    auto AddText = [this, Menu](const FString& Value, int32 Size, const FLinearColor& Color, bool bBold, float TopPad)
    {
        UTextBlock* Text = MakeText(WidgetTree, Value, Size, Color, bBold);
        if (UVerticalBoxSlot* TextSlot = Menu->AddChildToVerticalBox(Text))
        {
            TextSlot->SetPadding(FMargin(24.0f, TopPad, 24.0f, 0.0f));
            TextSlot->SetHorizontalAlignment(HAlign_Center);
        }
    };

    switch (Screen)
    {
    case ELightWarriorShellScreen::Title:
        AddText(TEXT("LIGHT WARRIOR"), 52, GoldText, true, 0.0f);
        AddText(TEXT("Bravery expands the light."), 20, CyanText, false, 10.0f);
        AddText(LightWarriorCampaign::Name(LightWarriorCampaign::IndexForMap(UGameplayStatics::GetCurrentLevelName(this))), 22, GoldText, false, 16.0f);
        AddText(TEXT("Clear three contested wells. Claim the Thunder Hammer. Defeat the Sovereign."), 15, BodyText, false, 12.0f);
        AddText(TEXT("Shadows inside a well stop restoration. Dodge the boss's slam, then strike while it is exposed."), 14, BodyText, false, 10.0f);
        PrimaryAction = TEXT("Play");
        SecondaryAction = TEXT("Settings");
        TertiaryAction = TEXT("Quit");
        QuaternaryAction = TEXT("LevelSelect");
        AddMenuButton(Menu, TEXT("BEGIN THE RUN"), PrimaryAction);
        AddMenuButton(Menu, TEXT("CHOOSE ARENA"), QuaternaryAction);
        AddMenuButton(Menu, TEXT("SETTINGS"), SecondaryAction);
        AddMenuButton(Menu, TEXT("QUIT"), TertiaryAction);
        break;

    case ELightWarriorShellScreen::LevelSelect:
        AddText(TEXT("CHOOSE YOUR BATTLE"), 40, GoldText, true, 0.0f);
        AddText(TEXT("Three wells. One hammer. A Sovereign in every arena."), 17, BodyText, false, 12.0f);
        AddText(TEXT("Walk over crystals to heal: green +25 / teal +60 / gold +120."), 16, CyanText, false, 12.0f);
        AddText(TEXT("Full health? Supplies stay on the field until you need them."), 15, BodyText, false, 8.0f);
        PrimaryAction = TEXT("Arena0");
        SecondaryAction = TEXT("Arena1");
        TertiaryAction = TEXT("Arena2");
        QuaternaryAction = TEXT("SelectBack");
        AddMenuButton(Menu, TEXT("1  SANCTUARY - FIRST STAND"), PrimaryAction);
        AddMenuButton(Menu, TEXT("2  ASHEN CAUSEWAY - HARD"), SecondaryAction);
        AddMenuButton(Menu, TEXT("3  CROWN BASTION - HARDEST"), TertiaryAction);
        AddMenuButton(Menu, TEXT("BACK"), QuaternaryAction);
        break;

    case ELightWarriorShellScreen::Pause:
        AddText(TEXT("PAUSED"), 44, CyanText, true, 0.0f);
        AddText(TEXT("The field holds its breath."), 16, BodyText, false, 8.0f);
        PrimaryAction = TEXT("Resume");
        SecondaryAction = TEXT("Retry");
        TertiaryAction = TEXT("Settings");
        QuaternaryAction = TEXT("Title");
        AddMenuButton(Menu, TEXT("RESUME"), PrimaryAction);
        AddMenuButton(Menu, TEXT("RESTART RUN"), SecondaryAction);
        AddMenuButton(Menu, TEXT("SETTINGS"), TertiaryAction);
        AddMenuButton(Menu, TEXT("QUIT TO TITLE"), QuaternaryAction);
        break;

    case ELightWarriorShellScreen::Settings:
    {
        AddText(TEXT("SETTINGS"), 44, CyanText, true, 0.0f);
        float MusicVolume = 0.8f;
        float SfxVolume = 1.0f;
        float Sensitivity = 1.0f;
        if (Shell.IsValid())
        {
            Shell->GetSettings(MusicVolume, SfxVolume, Sensitivity);
        }
        MusicSlider = AddSettingsSlider(Menu, TEXT("Music Volume"), 0.0f, 1.0f, MusicVolume);
        MusicSlider->OnValueChanged.AddDynamic(this, &ULightWarriorShellWidget::HandleMusicVolumeChanged);
        SfxSlider = AddSettingsSlider(Menu, TEXT("SFX Volume"), 0.0f, 1.0f, SfxVolume);
        SfxSlider->OnValueChanged.AddDynamic(this, &ULightWarriorShellWidget::HandleSfxVolumeChanged);
        SensitivitySlider = AddSettingsSlider(Menu, TEXT("Mouse Sensitivity"), 0.2f, 3.0f, Sensitivity);
        SensitivitySlider->OnValueChanged.AddDynamic(this, &ULightWarriorShellWidget::HandleSensitivityChanged);
        PrimaryAction = TEXT("SettingsBack");
        AddMenuButton(Menu, TEXT("BACK"), PrimaryAction);
        break;
    }

    case ELightWarriorShellScreen::ResultVictory:
    {
        const int32 Level = LightWarriorCampaign::IndexForMap(UGameplayStatics::GetCurrentLevelName(this));
        const bool bHasNext = Level + 1 < LightWarriorCampaign::LevelCount;
        AddText(FString::Printf(TEXT("%s RECLAIMED"), LightWarriorCampaign::Name(Level)), 36, GoldText, true, 0.0f);
        AddText(TEXT("The Sovereign has fallen. Light flows through the node again."), 18, CyanText, false, 10.0f);
        if (!StatsLine.IsEmpty())
        {
            AddText(StatsLine, 16, BodyText, false, 14.0f);
        }
        PrimaryAction = bHasNext ? TEXT("NextLevel") : TEXT("Retry");
        SecondaryAction = bHasNext ? TEXT("Retry") : TEXT("Title");
        TertiaryAction = TEXT("Title");
        AddMenuButton(Menu, bHasNext ? FString::Printf(TEXT("NEXT: %s"), LightWarriorCampaign::Name(Level + 1)) : TEXT("RUN IT AGAIN"), PrimaryAction);
        AddMenuButton(Menu, bHasNext ? TEXT("REPLAY THIS ARENA") : TEXT("BACK TO TITLE"), SecondaryAction);
        if (bHasNext) AddMenuButton(Menu, TEXT("BACK TO TITLE"), TertiaryAction);
        break;
    }

    case ELightWarriorShellScreen::ResultFailure:
        AddText(TEXT("THE FIELD COLLAPSED"), 48, FailureText, true, 0.0f);
        AddText(TEXT("The shadows held the node - this time."), 18, BodyText, false, 10.0f);
        if (!StatsLine.IsEmpty())
        {
            AddText(StatsLine, 16, BodyText, false, 14.0f);
        }
        PrimaryAction = TEXT("Retry");
        SecondaryAction = TEXT("Title");
        AddMenuButton(Menu, TEXT("TRY AGAIN"), PrimaryAction);
        AddMenuButton(Menu, TEXT("BACK TO TITLE"), SecondaryAction);
        break;
    }
}

UButton* ULightWarriorShellWidget::AddMenuButton(UVerticalBox* Container, const FString& Label, FName Action)
{
    UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
    Button->SetBackgroundColor(FLinearColor(0.06f, 0.10f, 0.14f, 0.95f));

    UTextBlock* Text = MakeText(WidgetTree, Label, 20, GoldText, true);
    Button->AddChild(Text);
    if (UButtonSlot* TextSlot = Cast<UButtonSlot>(Text->Slot))
    {
        TextSlot->SetPadding(FMargin(38.0f, 12.0f));
        TextSlot->SetHorizontalAlignment(HAlign_Center);
        TextSlot->SetVerticalAlignment(VAlign_Center);
    }

    if (UVerticalBoxSlot* ButtonSlotInBox = Container->AddChildToVerticalBox(Button))
    {
        ButtonSlotInBox->SetPadding(FMargin(24.0f, Action == PrimaryAction ? 30.0f : 12.0f, 24.0f, 0.0f));
        ButtonSlotInBox->SetHorizontalAlignment(HAlign_Center);
    }

    if (Action == PrimaryAction)
    {
        Button->OnClicked.AddDynamic(this, &ULightWarriorShellWidget::HandlePrimaryClicked);
    }
    else if (Action == SecondaryAction)
    {
        Button->OnClicked.AddDynamic(this, &ULightWarriorShellWidget::HandleSecondaryClicked);
    }
    else if (Action == TertiaryAction)
    {
        Button->OnClicked.AddDynamic(this, &ULightWarriorShellWidget::HandleTertiaryClicked);
    }
    else
    {
        Button->OnClicked.AddDynamic(this, &ULightWarriorShellWidget::HandleQuaternaryClicked);
    }

    return Button;
}

USlider* ULightWarriorShellWidget::AddSettingsSlider(UVerticalBox* Container, const FString& Label, float MinValue, float MaxValue, float Value)
{
    UTextBlock* Text = MakeText(WidgetTree, Label, 16, BodyText, false);
    if (UVerticalBoxSlot* TextSlot = Container->AddChildToVerticalBox(Text))
    {
        TextSlot->SetPadding(FMargin(24.0f, 22.0f, 24.0f, 4.0f));
        TextSlot->SetHorizontalAlignment(HAlign_Center);
    }

    USlider* SliderWidget = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass());
    SliderWidget->SetMinValue(MinValue);
    SliderWidget->SetMaxValue(MaxValue);
    SliderWidget->SetValue(Value);
    SliderWidget->SetSliderBarColor(FLinearColor(0.25f, 0.45f, 0.6f, 1.0f));
    SliderWidget->SetSliderHandleColor(GoldText);

    // The menu VerticalBox sizes to its widest child, so force a usable slider
    // track width instead of collapsing to the handle's desired size.
    USizeBox* SliderSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
    SliderSize->SetWidthOverride(420.0f);
    SliderSize->SetHeightOverride(26.0f);
    SliderSize->AddChild(SliderWidget);
    if (UVerticalBoxSlot* SliderSlot = Container->AddChildToVerticalBox(SliderSize))
    {
        SliderSlot->SetPadding(FMargin(24.0f, 0.0f, 24.0f, 0.0f));
        SliderSlot->SetHorizontalAlignment(HAlign_Center);
    }
    return SliderWidget;
}

void ULightWarriorShellWidget::NotifySettingsChanged()
{
    if (Shell.IsValid() && MusicSlider && SfxSlider && SensitivitySlider)
    {
        Shell->HandleSettingsChanged(MusicSlider->GetValue(), SfxSlider->GetValue(), SensitivitySlider->GetValue());
    }
}

void ULightWarriorShellWidget::HandleMusicVolumeChanged(float Value)
{
    NotifySettingsChanged();
}

void ULightWarriorShellWidget::HandleSfxVolumeChanged(float Value)
{
    NotifySettingsChanged();
}

void ULightWarriorShellWidget::HandleSensitivityChanged(float Value)
{
    NotifySettingsChanged();
}

void ULightWarriorShellWidget::HandleQuaternaryClicked()
{
    if (Shell.IsValid())
    {
        Shell->HandleShellAction(QuaternaryAction);
    }
}

void ULightWarriorShellWidget::HandlePrimaryClicked()
{
    if (Shell.IsValid())
    {
        Shell->HandleShellAction(PrimaryAction);
    }
}

void ULightWarriorShellWidget::HandleSecondaryClicked()
{
    if (Shell.IsValid())
    {
        Shell->HandleShellAction(SecondaryAction);
    }
}

void ULightWarriorShellWidget::HandleTertiaryClicked()
{
    if (Shell.IsValid())
    {
        Shell->HandleShellAction(TertiaryAction);
    }
}
