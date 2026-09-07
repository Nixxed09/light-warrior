#include "LightWarriorPersistenceSubsystem.h"

#include "Kismet/GameplayStatics.h"
#include "LightWarriorSaveGame.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
constexpr int32 SaveUserIndex = 0;
}

FString ULightWarriorPersistenceSubsystem::GetSlotName() const
{
    // Automation captures write to their own slot so repeated loop runs stay
    // reproducible and never pollute the player's progression.
    return FParse::Param(FCommandLine::Get(), TEXT("LWAutoCapture"))
        ? TEXT("LightWarriorAutomationSave")
        : TEXT("LightWarriorSave");
}

bool ULightWarriorPersistenceSubsystem::IsPersistenceEnabled()
{
    const TCHAR* CommandLine = FCommandLine::Get();
    if (!FParse::Param(CommandLine, TEXT("LWAutoCapture")))
    {
        return true;
    }

    FString Scenario;
    FParse::Value(CommandLine, TEXT("LWScenario="), Scenario);
    return Scenario.Equals(TEXT("save-proof-write"), ESearchCase::IgnoreCase)
        || Scenario.Equals(TEXT("save-proof-read"), ESearchCase::IgnoreCase);
}

void ULightWarriorPersistenceSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    if (!IsPersistenceEnabled())
    {
        UE_LOG(LogTemp, Display, TEXT("LW_SAVE_DISABLED automation=1"));
        return;
    }

    const FString SlotName = GetSlotName();
    if (UGameplayStatics::DoesSaveGameExist(SlotName, SaveUserIndex))
    {
        LoadedSave = Cast<ULightWarriorSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, SaveUserIndex));
    }

    if (LoadedSave)
    {
        UE_LOG(
            LogTemp,
            Display,
            TEXT("LW_SAVE_LOADED slot=%s light=%.0f courage=%.0f shards=%.0f runs=%d victories=%d"),
            *SlotName,
            LoadedSave->Light,
            LoadedSave->Courage,
            LoadedSave->ResonanceShards,
            LoadedSave->RunsCompleted,
            LoadedSave->Victories);
    }
    else
    {
        UE_LOG(LogTemp, Display, TEXT("LW_SAVE_EMPTY slot=%s"), *SlotName);
    }
}

float ULightWarriorPersistenceSubsystem::GetSavedLight() const
{
    return LoadedSave ? LoadedSave->Light : 0.0f;
}

float ULightWarriorPersistenceSubsystem::GetSavedCourage() const
{
    return LoadedSave ? LoadedSave->Courage : 0.0f;
}

float ULightWarriorPersistenceSubsystem::GetSavedResonanceShards() const
{
    return LoadedSave ? LoadedSave->ResonanceShards : 0.0f;
}

void ULightWarriorPersistenceSubsystem::SaveRunSnapshot(float Light, float Courage, float ResonanceShards, bool bVictory)
{
    if (!IsPersistenceEnabled())
    {
        return;
    }

    if (!LoadedSave)
    {
        LoadedSave = Cast<ULightWarriorSaveGame>(UGameplayStatics::CreateSaveGameObject(ULightWarriorSaveGame::StaticClass()));
    }
    if (!LoadedSave)
    {
        return;
    }

    LoadedSave->Light = Light;
    LoadedSave->Courage = Courage;
    LoadedSave->ResonanceShards = ResonanceShards;
    LoadedSave->RunsCompleted += 1;
    if (bVictory)
    {
        LoadedSave->Victories += 1;
    }

    const FString SlotName = GetSlotName();
    const bool bSaved = UGameplayStatics::SaveGameToSlot(LoadedSave, SlotName, SaveUserIndex);
    UE_LOG(
        LogTemp,
        Display,
        TEXT("LW_SAVE_WRITTEN slot=%s ok=%d light=%.0f courage=%.0f shards=%.0f runs=%d victories=%d"),
        *SlotName,
        bSaved ? 1 : 0,
        LoadedSave->Light,
        LoadedSave->Courage,
        LoadedSave->ResonanceShards,
        LoadedSave->RunsCompleted,
        LoadedSave->Victories);
}

float ULightWarriorPersistenceSubsystem::GetMusicVolume() const
{
    return LoadedSave ? LoadedSave->MusicVolume : 0.8f;
}

float ULightWarriorPersistenceSubsystem::GetSfxVolume() const
{
    return LoadedSave ? LoadedSave->SfxVolume : 1.0f;
}

float ULightWarriorPersistenceSubsystem::GetMouseSensitivity() const
{
    return LoadedSave ? LoadedSave->MouseSensitivity : 1.0f;
}

void ULightWarriorPersistenceSubsystem::SaveSettings(float MusicVolume, float SfxVolume, float MouseSensitivity)
{
    if (!LoadedSave)
    {
        LoadedSave = Cast<ULightWarriorSaveGame>(UGameplayStatics::CreateSaveGameObject(ULightWarriorSaveGame::StaticClass()));
    }
    if (!LoadedSave)
    {
        return;
    }

    LoadedSave->MusicVolume = FMath::Clamp(MusicVolume, 0.0f, 1.0f);
    LoadedSave->SfxVolume = FMath::Clamp(SfxVolume, 0.0f, 1.0f);
    LoadedSave->MouseSensitivity = FMath::Clamp(MouseSensitivity, 0.2f, 3.0f);

    if (IsPersistenceEnabled())
    {
        UGameplayStatics::SaveGameToSlot(LoadedSave, GetSlotName(), SaveUserIndex);
    }
    UE_LOG(
        LogTemp,
        Display,
        TEXT("LW_SETTINGS_SAVED music=%.2f sfx=%.2f sensitivity=%.2f"),
        LoadedSave->MusicVolume,
        LoadedSave->SfxVolume,
        LoadedSave->MouseSensitivity);
}

void ULightWarriorPersistenceSubsystem::DeleteSave()
{
    const FString SlotName = GetSlotName();
    if (UGameplayStatics::DoesSaveGameExist(SlotName, SaveUserIndex))
    {
        UGameplayStatics::DeleteGameInSlot(SlotName, SaveUserIndex);
    }
    LoadedSave = nullptr;
    UE_LOG(LogTemp, Display, TEXT("LW_SAVE_DELETED slot=%s"), *SlotName);
}
