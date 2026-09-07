#include "LightShardPickup.h"
#include "Engine/StaticMesh.h"

#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "LightWarriorCharacter.h"
#include "LightWarriorAudio.h"
#include "LightWarriorProgressionComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "SacredCircle.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
void ApplyShardColor(UStaticMeshComponent* MeshComponent, const FLinearColor& Color, bool bEmissive)
{
    if (!MeshComponent)
    {
        return;
    }

    const TCHAR* MaterialPath = bEmissive
        ? TEXT("/Game/LightWarrior/Materials/M_LW_EmissiveTint.M_LW_EmissiveTint")
        : TEXT("/Game/LightWarrior/Materials/M_LW_SolidTint.M_LW_SolidTint");

    UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, MaterialPath);
    if (!Material)
    {
        Material = MeshComponent->GetMaterial(0);
    }

    if (Material)
    {
        UMaterialInstanceDynamic* DynamicMaterial = UMaterialInstanceDynamic::Create(Material, MeshComponent);
        if (DynamicMaterial)
        {
            DynamicMaterial->SetVectorParameterValue(TEXT("Color"), Color);
            DynamicMaterial->SetVectorParameterValue(TEXT("BaseColor"), Color);
            DynamicMaterial->SetVectorParameterValue(TEXT("EmissiveColor"), Color);
            MeshComponent->SetMaterial(0, DynamicMaterial);
        }
    }
}
}

ALightShardPickup::ALightShardPickup()
{
    PrimaryActorTick.bCanEverTick = true;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    SetRootComponent(SceneRoot);

    ShardMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShardMesh"));
    ShardMesh->SetupAttachment(SceneRoot);
    ShardMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ShardMesh->SetRelativeScale3D(FVector(0.78f));
    ShardMesh->SetCastShadow(false);

    if (UStaticMesh* GeneratedShardMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Pickups/SM_LW_LightShard.SM_LW_LightShard")))
    {
        ShardMesh->SetStaticMesh(GeneratedShardMesh);
    }
    else
    {
        static ConstructorHelpers::FObjectFinder<UStaticMesh> FallbackMeshAsset(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
        if (FallbackMeshAsset.Succeeded())
        {
            ShardMesh->SetStaticMesh(FallbackMeshAsset.Object);
        }
    }
    PickupHaloMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PickupHaloMesh"));
    PickupHaloMesh->SetupAttachment(SceneRoot);
    PickupHaloMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 8.0f));
    PickupHaloMesh->SetRelativeScale3D(FVector(1.65f, 1.65f, 0.055f));
    PickupHaloMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    PickupHaloMesh->SetCastShadow(false);
    if (UStaticMesh* HaloMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/VFX/SM_SacredCircle_MainRing.SM_SacredCircle_MainRing")))
    {
        PickupHaloMesh->SetStaticMesh(HaloMesh);
    }
    else if (UStaticMesh* HaloFallbackMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/VFX/SM_SacredCircle_InnerRing_250.SM_SacredCircle_InnerRing_250")))
    {
        PickupHaloMesh->SetStaticMesh(HaloFallbackMesh);
    }
    CollectBurstMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CollectBurstMesh"));
    CollectBurstMesh->SetupAttachment(SceneRoot);
    CollectBurstMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 18.0f));
    CollectBurstMesh->SetRelativeScale3D(FVector(0.25f, 0.25f, 0.06f));
    CollectBurstMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    CollectBurstMesh->SetCastShadow(false);
    CollectBurstMesh->SetHiddenInGame(true);
    if (UStaticMesh* BurstMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/VFX/SM_SacredCircle_ExpansionPulse.SM_SacredCircle_ExpansionPulse")))
    {
        CollectBurstMesh->SetStaticMesh(BurstMesh);
    }
    PickupSphere = CreateDefaultSubobject<USphereComponent>(TEXT("PickupSphere"));
    PickupSphere->SetupAttachment(SceneRoot);
    PickupSphere->SetSphereRadius(120.0f);
    PickupSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    PickupSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
    PickupSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

    ShardLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("ShardLight"));
    ShardLight->SetupAttachment(SceneRoot);
    ShardLight->SetLightColor(FLinearColor(1.0f, 0.88f, 0.28f));
    ShardLight->SetIntensity(2600.0f);
    ShardLight->SetAttenuationRadius(620.0f);
}

void ALightShardPickup::BeginPlay()
{
    Super::BeginPlay();
    // Dynamic material tinting must run at play time; doing it in the constructor
    // taints the CDO and makes placed instances unserializable into a .umap.
    ApplyShardColor(ShardMesh, FLinearColor(0.88f, 0.98f, 1.0f), true);
    ApplyShardColor(PickupHaloMesh, FLinearColor(0.96f, 0.78f, 0.24f), true);
    ApplyShardColor(CollectBurstMesh, FLinearColor(1.0f, 0.92f, 0.36f), true);
    PickupSphere->OnComponentBeginOverlap.AddDynamic(this, &ALightShardPickup::OnPickupOverlap);
}

void ALightShardPickup::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    LifeTimeSeconds += DeltaSeconds;

    if (bCollected)
    {
        CollectBurstAge += DeltaSeconds;
        const float BurstAlpha = FMath::Clamp(CollectBurstAge / 0.36f, 0.0f, 1.0f);
        CollectBurstMesh->SetHiddenInGame(false);
        const float MeshRadius = CollectBurstMesh->GetStaticMesh() ? FMath::Max(1.0f, CollectBurstMesh->GetStaticMesh()->GetBounds().BoxExtent.X) : 50.0f;
        const float BurstScale = FMath::Lerp(60.0f, 260.0f, BurstAlpha) / MeshRadius;
        CollectBurstMesh->SetRelativeScale3D(FVector(BurstScale, BurstScale, 0.08f));
        CollectBurstMesh->AddLocalRotation(FRotator(0.0f, 220.0f * DeltaSeconds, 0.0f));
        ShardLight->SetIntensity(FMath::Lerp(18000.0f, 0.0f, BurstAlpha));
        if (BurstAlpha >= 1.0f)
        {
            Destroy();
        }
        return;
    }

    if (ALightWarriorCharacter* PlayerCharacter = Cast<ALightWarriorCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
    {
        const FVector TargetLocation = PlayerCharacter->GetActorLocation() + FVector(0.0f, 0.0f, 74.0f);
        const float DistanceToPlayer = FVector::Dist(GetActorLocation(), TargetLocation);
        if (DistanceToPlayer < MagnetRadius)
        {
            const float PullAlpha = 1.0f - FMath::Clamp(DistanceToPlayer / MagnetRadius, 0.0f, 1.0f);
            const float PullSpeed = MagnetSpeed * FMath::Lerp(0.25f, 1.0f, PullAlpha);
            SetActorLocation(FMath::VInterpConstantTo(GetActorLocation(), TargetLocation, DeltaSeconds, PullSpeed));
            if (DistanceToPlayer < 150.0f)
            {
                Collect(PlayerCharacter);
                return;
            }
        }
    }

    const float Bob = FMath::Sin(LifeTimeSeconds * 3.0f) * 18.0f;
    const float Pulse = 0.5f + 0.5f * FMath::Sin(LifeTimeSeconds * 6.0f);
    ShardMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 82.0f + Bob));
    ShardMesh->AddLocalRotation(FRotator(0.0f, 96.0f * DeltaSeconds, 0.0f));
    PickupHaloMesh->SetRelativeRotation(FRotator(0.0f, LifeTimeSeconds * 38.0f, 0.0f));
    const float HaloMeshRadius = PickupHaloMesh->GetStaticMesh() ? FMath::Max(1.0f, PickupHaloMesh->GetStaticMesh()->GetBounds().BoxExtent.X) : 50.0f;
    const float HaloScale = (45.0f + Pulse * 10.0f) / HaloMeshRadius;
    PickupHaloMesh->SetRelativeScale3D(FVector(HaloScale, HaloScale, 0.055f));

    ShardLight->SetIntensity(FMath::Lerp(1800.0f, 4400.0f, Pulse));
}

void ALightShardPickup::OnPickupOverlap(
    UPrimitiveComponent* OverlappedComponent,
    AActor* OtherActor,
    UPrimitiveComponent* OtherComp,
    int32 OtherBodyIndex,
    bool bFromSweep,
    const FHitResult& SweepResult)
{
    Collect(Cast<ALightWarriorCharacter>(OtherActor));
}

void ALightShardPickup::Collect(ALightWarriorCharacter* Character)
{
    if (!Character || bCollected)
    {
        return;
    }

    bCollected = true;
    CollectBurstAge = 0.0f;
    PickupSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ShardMesh->SetHiddenInGame(true);
    PickupHaloMesh->SetHiddenInGame(true);
    CollectBurstMesh->SetHiddenInGame(false);
    ULightWarriorAudio::PlaySfx(this, ELightWarriorSfx::CircleExpand, GetActorLocation(), 0.48f);

    if (ULightWarriorProgressionComponent* Progression = Character->GetProgressionComponent())
    {
        Progression->AddResource(ELightWarriorResource::Light, LightReward);
        Progression->AddResource(ELightWarriorResource::Courage, CourageReward);
        Progression->AddResource(ELightWarriorResource::ResonanceShards, ResonanceShardReward);
        UE_LOG(
            LogTemp,
            Display,
            TEXT("LW_SHARD_PICKUP light=%.0f courage=%.0f shards=%.0f total_shards=%.0f"),
            LightReward,
            CourageReward,
            ResonanceShardReward,
            Progression->GetResource(ELightWarriorResource::ResonanceShards));
    }

    for (TActorIterator<ASacredCircle> It(GetWorld()); It; ++It)
    {
        It->ExpandFromCombat(CircleExpansionReward);
        break;
    }
}
