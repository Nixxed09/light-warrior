#include "HealingPickup.h"
#include "LightWarriorCampaign.h"
#include "LightWarriorCharacter.h"
#include "LightWarriorGameMode.h"
#include "LightWarriorAudio.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Engine/StaticMesh.h"

AHealingPickup::AHealingPickup()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = 0.1f;
    PickupSphere = CreateDefaultSubobject<USphereComponent>(TEXT("PickupSphere"));
    SetRootComponent(PickupSphere);
    PickupSphere->SetSphereRadius(95.0f);
    // OverlapOnlyPawn leaves other trace channels at Block by default. That
    // makes a full-health supply act like a wall to both sides' strike tests.
    PickupSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    PickupSphere->SetCollisionObjectType(ECC_WorldDynamic);
    PickupSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
    PickupSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    PickupSphere->SetGenerateOverlapEvents(true);
    PickupSphere->SetCanEverAffectNavigation(false);
    Crystal = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HealingCrystal"));
    Crystal->SetupAttachment(PickupSphere);
    Crystal->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Crystal->SetCanEverAffectNavigation(false);
    Crystal->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/ForgedV1/SM_LW_ReliquaryCrystal.SM_LW_ReliquaryCrystal")));
    Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("HealingLabel"));
    Label->SetupAttachment(PickupSphere);
    Label->SetRelativeLocation(FVector(0,0,65));
    Label->SetHorizontalAlignment(EHTA_Center);
    Label->SetWorldSize(22.0f);
    Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AHealingPickup::SetTier(int32 Value)
{
    Tier = FMath::Clamp(Value, 0, 2);
    if (HasActorBegunPlay()) RefreshVisuals();
}

float AHealingPickup::GetHealingAmount() const { return LightWarriorCampaign::HealingAmount(Tier); }

void AHealingPickup::BeginPlay()
{
    Super::BeginPlay();
    RefreshVisuals();
}

void AHealingPickup::RefreshVisuals()
{
    const FLinearColor Colors[] = {FLinearColor(.10f,.90f,.22f), FLinearColor(.08f,.75f,.90f), FLinearColor(1.0f,.70f,.12f)};
    const float Sizes[] = {0.70f, 1.0f, 1.35f};
    Crystal->SetRelativeScale3D(FVector(Sizes[Tier]));
    UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/LightWarrior/Materials/M_LW_EmissiveTint.M_LW_EmissiveTint"));
    if (Parent)
    {
        UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Parent, this);
        Material->SetVectorParameterValue(TEXT("Color"), Colors[Tier] * .35f);
        Material->SetVectorParameterValue(TEXT("BaseColor"), Colors[Tier]);
        Material->SetVectorParameterValue(TEXT("EmissiveColor"), Colors[Tier] * .35f);
        Crystal->SetMaterial(0, Material);
    }
    Label->SetText(FText::FromString(FString::Printf(TEXT("HEAL +%.0f"), GetHealingAmount())));
    Label->SetTextRenderColor(Colors[Tier].ToFColor(true));
}

bool AHealingPickup::TryCollect(ALightWarriorCharacter* Hero)
{
    if (bCollected || !Hero || Hero->IsDefeated() || GetWorld()->IsPaused()) return false;
    const auto* Mode = GetWorld()->GetAuthGameMode<ALightWarriorGameMode>();
    if (Mode && Mode->GetRunState() != ELightWarriorRunState::Running) return false;
    const float Restored = Hero->RestoreHealth(GetHealingAmount());
    if (Restored <= 0.0f) return false;
    bCollected = true;
    SetActorHiddenInGame(true);
    SetActorEnableCollision(false);
    SetActorTickEnabled(false);
    SetLifeSpan(0.2f);
    ULightWarriorAudio::PlaySfx(this, ELightWarriorSfx::TempleActivate, GetActorLocation(), .4f);
    UE_LOG(LogTemp, Display, TEXT("LW_HEAL_PICKUP tier=%d offered=%.0f restored=%.0f health=%.0f"), Tier, GetHealingAmount(), Restored, Hero->GetHealth());
    return true;
}

void AHealingPickup::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (auto* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
        Label->SetWorldRotation((Camera->GetCameraLocation() - Label->GetComponentLocation()).Rotation());
    Crystal->SetRelativeRotation(FRotator(0, GetWorld()->GetTimeSeconds() * 35.0f, 0));
    // Poll actual overlap so a full-health player can take damage while standing
    // here and then collect. Do not magnetise or consume unused healing.
    if (auto* Hero = Cast<ALightWarriorCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
    {
        Label->SetVisibility(FVector::DistSquared(GetActorLocation(), Hero->GetActorLocation()) < FMath::Square(1400.0f));
        if (PickupSphere->IsOverlappingActor(Hero)) TryCollect(Hero);
    }
}
