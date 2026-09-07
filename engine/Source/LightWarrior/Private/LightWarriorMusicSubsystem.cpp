#include "LightWarriorMusicSubsystem.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "LightWarriorPersistenceSubsystem.h"
#include "Sound/SoundBase.h"

bool ULightWarriorMusicSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void ULightWarriorMusicSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);

    if (!InWorld.IsGameWorld())
    {
        return;
    }

    float MusicVolume = 0.8f;
    if (UGameInstance* GameInstance = InWorld.GetGameInstance())
    {
        if (const ULightWarriorPersistenceSubsystem* Persistence = GameInstance->GetSubsystem<ULightWarriorPersistenceSubsystem>())
        {
            MusicVolume = Persistence->GetMusicVolume();
        }
    }

    USoundBase* Music = LoadObject<USoundBase>(nullptr, TEXT("/Game/LightWarrior/Audio/Music/lw_music_loop.lw_music_loop"));
    USoundBase* Ambience = LoadObject<USoundBase>(nullptr, TEXT("/Game/LightWarrior/Audio/Music/lw_ambience_loop.lw_ambience_loop"));

    if (Music)
    {
        MusicComponent = UGameplayStatics::SpawnSound2D(&InWorld, Music, MusicVolume * 0.9f, 1.0f, 0.0f, nullptr, false, false);
    }
    if (Ambience)
    {
        AmbienceComponent = UGameplayStatics::SpawnSound2D(&InWorld, Ambience, MusicVolume * 0.7f, 1.0f, 0.0f, nullptr, false, false);
    }

    UE_LOG(
        LogTemp,
        Display,
        TEXT("LW_MUSIC_STARTED music=%d ambience=%d volume=%.2f"),
        (MusicComponent && MusicComponent->IsPlaying()) ? 1 : 0,
        (AmbienceComponent && AmbienceComponent->IsPlaying()) ? 1 : 0,
        MusicVolume);
}

void ULightWarriorMusicSubsystem::ApplyMusicVolume(float Volume01)
{
    if (MusicComponent)
    {
        MusicComponent->SetVolumeMultiplier(Volume01 * 0.9f);
    }
    if (AmbienceComponent)
    {
        AmbienceComponent->SetVolumeMultiplier(Volume01 * 0.7f);
    }
}
