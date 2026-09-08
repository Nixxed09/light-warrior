#include "ThunderHammerTemple.h"

#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "EngineUtils.h"
#include "Engine/OverlapResult.h"
#include "LightWarriorCharacter.h"
#include "LightWarriorAudio.h"
#include "LightWarriorVfx.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Kismet/GameplayStatics.h"
#include "SacredCircle.h"
#include "ShadowEnemy.h"

namespace
{
void ApplyTempleMeshColor(UStaticMeshComponent* MeshComponent, const FLinearColor& Color, bool bEmissive)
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

AThunderHammerTemple::AThunderHammerTemple()
{
    PrimaryActorTick.bCanEverTick = true;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    SetRootComponent(SceneRoot);

    TempleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TempleMesh"));
    TempleMesh->SetupAttachment(SceneRoot);
    TempleMesh->SetRelativeScale3D(FVector(2.0f, 2.0f, 2.6f));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> GeneratedPedestalAsset(TEXT("/Game/LightWarrior/Meshes/Arena/SM_LW_TemplePedestal.SM_LW_TemplePedestal"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> TempleMeshAsset(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (GeneratedPedestalAsset.Succeeded())
    {
        bUsingGeneratedTempleMesh = true;
        TempleMesh->SetStaticMesh(GeneratedPedestalAsset.Object);
        TempleMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -48.0f));
        TempleMesh->SetRelativeScale3D(FVector(0.54f));
    }
    else if (TempleMeshAsset.Succeeded())
    {
        TempleMesh->SetStaticMesh(TempleMeshAsset.Object);
    }

    TemplePillarMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TemplePillarMesh"));
    TemplePillarMesh->SetupAttachment(SceneRoot);
    TemplePillarMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if (UStaticMesh* PillarMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Arena/SM_LW_TemplePillar.SM_LW_TemplePillar")))
    {
        TemplePillarMesh->SetStaticMesh(PillarMesh);
        TemplePillarMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -8.0f));
        TemplePillarMesh->SetRelativeScale3D(FVector(0.50f));
    }
    else
    {
        TemplePillarMesh->SetHiddenInGame(true);
    }

    TempleRingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TempleRingMesh"));
    TempleRingMesh->SetupAttachment(SceneRoot);
    TempleRingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if (UStaticMesh* RingMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Arena/SM_LW_TempleRing_North.SM_LW_TempleRing_North")))
    {
        TempleRingMesh->SetStaticMesh(RingMesh);
        TempleRingMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 148.0f));
        TempleRingMesh->SetRelativeScale3D(FVector(0.50f));
    }
    else
    {
        TempleRingMesh->SetHiddenInGame(true);
    }

    const TCHAR* ColumnAssetPaths[] = {
        TEXT("/Game/LightWarrior/Meshes/Arena/SM_LW_TempleColumn_North_-1.SM_LW_TempleColumn_North_-1"),
        TEXT("/Game/LightWarrior/Meshes/Arena/SM_LW_TempleColumn_North_1.SM_LW_TempleColumn_North_1"),
        TEXT("/Game/LightWarrior/Meshes/Arena/SM_LW_TempleColumn_South_-1.SM_LW_TempleColumn_South_-1"),
        TEXT("/Game/LightWarrior/Meshes/Arena/SM_LW_TempleColumn_South_1.SM_LW_TempleColumn_South_1")
    };
    const FVector ColumnOffsets[] = {
        FVector(-150.0f, 150.0f, -8.0f),
        FVector(150.0f, 150.0f, -8.0f),
        FVector(-150.0f, -150.0f, -8.0f),
        FVector(150.0f, -150.0f, -8.0f)
    };

    for (int32 Index = 0; Index < 4; ++Index)
    {
        UStaticMeshComponent* ColumnMesh = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("TempleColumnMesh_%d"), Index));
        ColumnMesh->SetupAttachment(SceneRoot);
        ColumnMesh->SetRelativeLocation(ColumnOffsets[Index]);
        ColumnMesh->SetRelativeScale3D(FVector(0.38f));
        ColumnMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        if (UStaticMesh* ColumnAsset = LoadObject<UStaticMesh>(nullptr, ColumnAssetPaths[Index]))
        {
            ColumnMesh->SetStaticMesh(ColumnAsset);
        }
        else if (UStaticMesh* FallbackPillarMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Arena/SM_LW_TemplePillar.SM_LW_TemplePillar")))
        {
            ColumnMesh->SetStaticMesh(FallbackPillarMesh);
        }
        else
        {
            ColumnMesh->SetHiddenInGame(true);
        }
        TempleColumnMeshes.Add(ColumnMesh);
    }

    const TCHAR* RingAssetPaths[] = {
        TEXT("/Game/LightWarrior/Meshes/Arena/SM_LW_TempleRing_North.SM_LW_TempleRing_North"),
        TEXT("/Game/LightWarrior/Meshes/Arena/SM_LW_TempleRing_South.SM_LW_TempleRing_South"),
        TEXT("/Game/LightWarrior/Meshes/Arena/SM_LW_TempleRing_East.SM_LW_TempleRing_East"),
        TEXT("/Game/LightWarrior/Meshes/Arena/SM_LW_TempleRing_West.SM_LW_TempleRing_West")
    };

    for (int32 Index = 0; Index < 4; ++Index)
    {
        UStaticMeshComponent* RingSegmentMesh = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("TempleRingSegmentMesh_%d"), Index));
        RingSegmentMesh->SetupAttachment(SceneRoot);
        RingSegmentMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 148.0f));
        RingSegmentMesh->SetRelativeScale3D(FVector(0.48f));
        RingSegmentMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        RingSegmentMesh->SetHiddenInGame(true);
        if (UStaticMesh* RingAsset = LoadObject<UStaticMesh>(nullptr, RingAssetPaths[Index]))
        {
            RingSegmentMesh->SetStaticMesh(RingAsset);
        }
        TempleRingSegmentMeshes.Add(RingSegmentMesh);
    }

    TempleCrownMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TempleCrownMesh"));
    TempleCrownMesh->SetupAttachment(SceneRoot);
    TempleCrownMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TempleCrownMesh->SetCastShadow(false);
    if (UStaticMesh* HammerMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Pickups/SM_LW_LightShard.SM_LW_LightShard")))
    {
        TempleCrownMesh->SetStaticMesh(HammerMesh);
        TempleCrownMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 245.0f));
        TempleCrownMesh->SetRelativeRotation(FRotator(0.0f, 0.0f, 18.0f));
        TempleCrownMesh->SetRelativeScale3D(FVector(3.2f, 3.2f, 3.2f));
    }
    else if (UStaticMesh* HammerHeadMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Weapons/SM_LW_ThunderHammer_Head.SM_LW_ThunderHammer_Head")))
    {
        TempleCrownMesh->SetStaticMesh(HammerHeadMesh);
        TempleCrownMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 245.0f));
        TempleCrownMesh->SetRelativeRotation(FRotator(0.0f, 0.0f, 18.0f));
        TempleCrownMesh->SetRelativeScale3D(FVector(16.0f, 16.0f, 16.0f));
    }
    else
    {
        TempleCrownMesh->SetHiddenInGame(true);
    }

    ActivationPulseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ActivationPulseMesh"));
    ActivationPulseMesh->SetupAttachment(SceneRoot);
    ActivationPulseMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -18.0f));
    ActivationPulseMesh->SetRelativeScale3D(FVector(0.01f, 0.01f, 0.035f));
    ActivationPulseMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ActivationPulseMesh->SetHiddenInGame(true);
    if (UStaticMesh* GeneratedPulseMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/VFX/SM_SacredCircle_ExpansionPulse.SM_SacredCircle_ExpansionPulse")))
    {
        ActivationPulseMesh->SetStaticMesh(GeneratedPulseMesh);
    }
    else if (UStaticMesh* GeneratedRingPulseMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/VFX/SM_SacredCircle_MainRing.SM_SacredCircle_MainRing")))
    {
        ActivationPulseMesh->SetStaticMesh(GeneratedRingPulseMesh);
    }

    ActivationSphere = CreateDefaultSubobject<USphereComponent>(TEXT("ActivationSphere"));
    ActivationSphere->SetupAttachment(SceneRoot);
    ActivationSphere->SetSphereRadius(260.0f);

    TempleLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("TempleLight"));
    TempleLight->SetupAttachment(SceneRoot);
    TempleLight->SetLightColor(FLinearColor(0.55f, 0.82f, 1.0f));
    TempleLight->SetIntensity(0.15f * (4500.0f));
    TempleLight->SetAttenuationRadius(1600.0f);

    TempleLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("TempleLabel"));
    TempleLabel->SetupAttachment(SceneRoot);
    TempleLabel->SetRelativeLocation(FVector(0.0f, 0.0f, 260.0f));
    TempleLabel->SetHorizontalAlignment(EHTA_Center);
    TempleLabel->SetTextRenderColor(FColor(255, 218, 96));
    TempleLabel->SetWorldSize(92.0f);
    TempleLabel->SetText(FText::FromString(TEXT("THUNDER HAMMER")));
    TempleLabel->SetHiddenInGame(true);
}

void AThunderHammerTemple::BeginPlay()
{
    Super::BeginPlay();
    // Dynamic material tinting must run at play time; doing it in the constructor
    // taints the CDO and makes placed instances unserializable into a .umap.
    if (TempleCrownMesh && TempleCrownMesh->GetStaticMesh())
    {
        ApplyTempleMeshColor(TempleCrownMesh, FLinearColor(1.0f, 0.82f, 0.22f), true);
    }
    ActivationSphere->OnComponentBeginOverlap.AddDynamic(this, &AThunderHammerTemple::OnTempleOverlap);
    SetTempleUnlocked(bUnlocked);
}

void AThunderHammerTemple::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (LockedPulseTimer > 0.0f)
    {
        LockedPulseTimer = FMath::Max(0.0f, LockedPulseTimer - DeltaSeconds);
        const float Pulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 18.0f);
        TempleLight->SetLightColor(FLinearColor(0.34f, 0.72f, 1.0f));
        TempleLight->SetIntensity(0.15f * (FMath::Lerp(6200.0f, 11500.0f, Pulse)));

        if (LockedPulseTimer <= 0.0f && !bUnlocked)
        {
            TempleLight->SetLightColor(FLinearColor(0.25f, 0.46f, 0.68f));
            TempleLight->SetIntensity(0.15f * (2600.0f));
        }
    }

    if (bUnlocked && TempleCrownMesh)
    {
        const float CrownPulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * (bActivated ? 8.0f : 3.5f));
        TempleCrownMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 245.0f + CrownPulse * (bActivated ? 34.0f : 20.0f)));
        TempleCrownMesh->AddLocalRotation(FRotator(0.0f, bActivated ? 2.0f : 1.15f, 0.0f));
    }

    if (ActivationPulseTimer <= 0.0f || !ActivationPulseMesh)
    {
        return;
    }

    ActivationPulseTimer = FMath::Max(0.0f, ActivationPulseTimer - DeltaSeconds);
    const float Alpha = 1.0f - ActivationPulseTimer / FMath::Max(0.01f, ActivationPulseDuration);
    const float RingScale = FMath::Lerp(2.6f, 24.0f, Alpha);
    const float Flash = FMath::Square(1.0f - Alpha);
    ActivationPulseMesh->SetRelativeScale3D(FVector(RingScale, RingScale, 0.035f));
    TempleLight->SetIntensity(0.15f * (FMath::Lerp(34000.0f, 12000.0f, Alpha) + 8000.0f * Flash));

    if (ActivationPulseTimer <= 0.0f)
    {
        ActivationPulseMesh->SetHiddenInGame(true);
        TempleLight->SetIntensity(0.15f * (12000.0f));
    }
}

void AThunderHammerTemple::SetTempleUnlocked(bool bNewUnlocked)
{
    bUnlocked = bNewUnlocked;

    if (bUnlocked)
    {
        TempleLight->SetLightColor(FLinearColor(1.0f, 0.72f, 0.18f));
        TempleLight->SetIntensity(0.15f * (12000.0f));
        TempleLight->SetAttenuationRadius(2600.0f);
        TempleMesh->SetRelativeScale3D(bUsingGeneratedTempleMesh ? FVector(0.60f) : FVector(2.18f, 2.18f, 2.82f));
        if (TemplePillarMesh)
        {
            TemplePillarMesh->SetHiddenInGame(false);
        }
        if (TempleRingMesh)
        {
            TempleRingMesh->SetHiddenInGame(false);
        }
        for (UStaticMeshComponent* RingSegmentMesh : TempleRingSegmentMeshes)
        {
            if (RingSegmentMesh)
            {
                RingSegmentMesh->SetHiddenInGame(false);
            }
        }
        if (TempleCrownMesh)
        {
            TempleCrownMesh->SetHiddenInGame(false);
        }
        TempleLabel->SetText(FText::FromString(TEXT("THUNDER HAMMER")));
        return;
    }

    TempleLight->SetLightColor(FLinearColor(0.25f, 0.46f, 0.68f));
    TempleLight->SetIntensity(0.15f * (2600.0f));
    TempleLight->SetAttenuationRadius(1250.0f);
    TempleMesh->SetRelativeScale3D(bUsingGeneratedTempleMesh ? FVector(0.52f) : FVector(1.92f, 1.92f, 2.42f));
    if (TemplePillarMesh)
    {
        TemplePillarMesh->SetHiddenInGame(false);
    }
    if (TempleRingMesh)
    {
        TempleRingMesh->SetHiddenInGame(true);
    }
    for (UStaticMeshComponent* RingSegmentMesh : TempleRingSegmentMeshes)
    {
        if (RingSegmentMesh)
        {
            RingSegmentMesh->SetHiddenInGame(true);
        }
    }
    if (TempleCrownMesh)
    {
        TempleCrownMesh->SetHiddenInGame(true);
    }
    TempleLabel->SetText(FText::FromString(TEXT("RESTORE WELLS")));
}

void AThunderHammerTemple::OnTempleOverlap(
    UPrimitiveComponent* OverlappedComponent,
    AActor* OtherActor,
    UPrimitiveComponent* OtherComp,
    int32 OtherBodyIndex,
    bool bFromSweep,
    const FHitResult& SweepResult)
{
    ALightWarriorCharacter* Character = Cast<ALightWarriorCharacter>(OtherActor);
    if (!Character)
    {
        return;
    }

    ActivateTemple(Character);
}

void AThunderHammerTemple::ActivateTemple(ALightWarriorCharacter* Character)
{
    if (!Character || bActivated)
    {
        return;
    }

    if (!bUnlocked)
    {
        LockedPulseTimer = 0.55f;
        return;
    }

    bActivated = true;
    Character->GrantThunderHammer(HammerDuration);
    TempleLight->SetLightColor(FLinearColor(1.0f, 0.72f, 0.18f));
    TempleLight->SetIntensity(0.15f * (16000.0f));
    TempleLight->SetAttenuationRadius(2600.0f);
    TempleMesh->SetRelativeScale3D(bUsingGeneratedTempleMesh ? FVector(0.64f) : FVector(2.35f, 2.35f, 3.05f));
    if (TempleRingMesh)
    {
        TempleRingMesh->SetHiddenInGame(false);
    }
    for (UStaticMeshComponent* RingSegmentMesh : TempleRingSegmentMeshes)
    {
        if (RingSegmentMesh)
        {
            RingSegmentMesh->SetHiddenInGame(false);
        }
    }
    if (TempleCrownMesh)
    {
        TempleCrownMesh->SetHiddenInGame(false);
    }
    TempleLabel->SetText(FText::FromString(TEXT("HAMMER AWAKENED")));
    ActivationPulseTimer = ActivationPulseDuration;
    // Niagara activation surge; the scaled-mesh pulse only as a fallback (the
    // pulse timer still drives the temple light flash either way).
    if (!FLightWarriorVfx::SpawnAt(GetWorld(), TEXT("/Game/LightWarrior/VFX/NS_LW_TempleActivation.NS_LW_TempleActivation"), GetActorLocation() + FVector(0.0f, 0.0f, 60.0f), 2.4f))
    {
        ActivationPulseMesh->SetHiddenInGame(false);
    }
    ULightWarriorAudio::PlaySfx(this, ELightWarriorSfx::TempleActivate, GetActorLocation(), 1.05f);

    for (TActorIterator<ASacredCircle> It(GetWorld()); It; ++It)
    {
        It->ExpandFromCombat(ActivationExpansionAmount);
        break;
    }

    TArray<FOverlapResult> Overlaps;
    const FCollisionShape Sphere = FCollisionShape::MakeSphere(ActivationDamageRadius);
    FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ThunderHammerActivation), false, this);
    if (GetWorld()->OverlapMultiByObjectType(
        Overlaps,
        GetActorLocation(),
        FQuat::Identity,
        FCollisionObjectQueryParams(ECC_Pawn),
        Sphere,
        QueryParams))
    {
        for (const FOverlapResult& Result : Overlaps)
        {
            AShadowEnemy* Enemy = Cast<AShadowEnemy>(Result.GetActor());
            if (Enemy)
            {
                UGameplayStatics::ApplyDamage(Enemy, ActivationDamage, Character->GetController(), Character, UDamageType::StaticClass());
            }
        }
    }
}
