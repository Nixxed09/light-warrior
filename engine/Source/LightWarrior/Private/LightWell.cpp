#include "LightWell.h"

#include "LightWarriorVfx.h"
#include "NiagaraComponent.h"

#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/DamageEvents.h"
#include "EngineUtils.h"
#include "LightWarriorCharacter.h"
#include "LightWarriorAudio.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "SacredCircle.h"
#include "ShadowEnemy.h"

namespace
{
void ApplyLightWellMeshColor(UStaticMeshComponent* MeshComponent, const FLinearColor& Color, bool bEmissive)
{
    if (MeshComponent && MeshComponent->GetStaticMesh() && MeshComponent->GetStaticMesh()->GetName() == TEXT("SM_LW_StoneReliquary"))
    {
        return; // Preserve the baked stone/brass atlas through all well states.
    }
    if (MeshComponent && MeshComponent->GetStaticMesh() && MeshComponent->GetStaticMesh()->GetName() == TEXT("SM_LW_ReliquaryCrystal"))
    {
        UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(MeshComponent->GetMaterial(0));
        if (!Dynamic) Dynamic = MeshComponent->CreateAndSetMaterialInstanceDynamic(0);
        if (Dynamic) Dynamic->SetVectorParameterValue(TEXT("StateColor"), Color * 0.55f);
        return;
    }
    // The pedestal is stone; state colour belongs to the ring/beacon, not an
    // entire fluorescent boulder. Keep its new authored rough stone material.
    if (MeshComponent && MeshComponent->GetName() == TEXT("WellMesh"))
    {
        if (UMaterialInterface* Stone = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/LightWarrior/Materials/Sanctuary/M_SanctuaryLimestone.M_SanctuaryLimestone")))
        {
            for (int32 Index = 0; Index < MeshComponent->GetNumMaterials(); ++Index) MeshComponent->SetMaterial(Index, Stone);
            return;
        }
    }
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

ALightWell::ALightWell()
{
    PrimaryActorTick.bCanEverTick = true;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    SetRootComponent(SceneRoot);

    WellMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WellMesh"));
    WellMesh->SetupAttachment(SceneRoot);
    WellMesh->SetRelativeScale3D(FVector(1.35f, 1.35f, 0.45f));
    WellMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> GeneratedWellMeshAsset(TEXT("/Game/LightWarrior/Meshes/Arena/SM_LW_TemplePedestal.SM_LW_TemplePedestal"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> WellMeshAsset(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    if (GeneratedWellMeshAsset.Succeeded())
    {
        WellMesh->SetStaticMesh(GeneratedWellMeshAsset.Object);
        WellMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -48.0f));
        WellMesh->SetRelativeScale3D(FVector(0.34f));
    }
    else if (WellMeshAsset.Succeeded())
    {
        WellMesh->SetStaticMesh(WellMeshAsset.Object);
    }
    RestorationRingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RestorationRingMesh"));
    RestorationRingMesh->SetupAttachment(SceneRoot);
    RestorationRingMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -10.0f));
    RestorationRingMesh->SetRelativeScale3D(FVector(0.01f, 0.01f, 0.025f));
    RestorationRingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    RestorationRingMesh->SetHiddenInGame(true);
    if (UStaticMesh* GeneratedRingMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Arena/SM_LW_InnerRing_4m.SM_LW_InnerRing_4m")))
    {
        RestorationRingMesh->SetStaticMesh(GeneratedRingMesh);
        RestorationRingMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -42.0f));
        RestorationRingMesh->SetRelativeScale3D(FVector(0.42f));
    }
    else if (WellMeshAsset.Succeeded())
    {
        RestorationRingMesh->SetStaticMesh(WellMeshAsset.Object);
    }
    PurificationProgressRingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PurificationProgressRingMesh"));
    PurificationProgressRingMesh->SetupAttachment(SceneRoot);
    PurificationProgressRingMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 24.0f));
    PurificationProgressRingMesh->SetRelativeScale3D(FVector(0.01f, 0.01f, 0.01f));
    PurificationProgressRingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    PurificationProgressRingMesh->SetCastShadow(false);
    PurificationProgressRingMesh->SetHiddenInGame(false);
    if (UStaticMesh* ProgressRingMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/VFX/SM_SacredCircle_MainRing.SM_SacredCircle_MainRing")))
    {
        PurificationProgressRingMesh->SetStaticMesh(ProgressRingMesh);
    }
    else if (UStaticMesh* ArenaRingMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Arena/SM_LW_InnerRing_4m.SM_LW_InnerRing_4m")))
    {
        PurificationProgressRingMesh->SetStaticMesh(ArenaRingMesh);
    }
    BeaconCoreMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BeaconCoreMesh"));
    BeaconCoreMesh->SetupAttachment(SceneRoot);
    BeaconCoreMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 210.0f));
    BeaconCoreMesh->SetRelativeScale3D(FVector(1.35f, 1.35f, 1.35f));
    BeaconCoreMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BeaconCoreMesh->SetCastShadow(false);
    if (UStaticMesh* LightShardMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Pickups/SM_LW_LightShard.SM_LW_LightShard")))
    {
        BeaconCoreMesh->SetStaticMesh(LightShardMesh);
    }
    else if (UStaticMesh* RuneNodeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/VFX/SM_SacredCircle_RuneNode_0.SM_SacredCircle_RuneNode_0")))
    {
        BeaconCoreMesh->SetStaticMesh(RuneNodeMesh);
    }
    PurificationSphere = CreateDefaultSubobject<USphereComponent>(TEXT("PurificationSphere"));
    PurificationSphere->SetupAttachment(SceneRoot);
    PurificationSphere->SetSphereRadius(PurificationRadius);

    WellLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("WellLight"));
    WellLight->SetupAttachment(SceneRoot);
    WellLight->SetLightColor(FLinearColor(0.70f, 0.95f, 1.0f));
    WellLight->SetIntensity(0.16f * (900.0f));
    WellLight->SetAttenuationRadius(900.0f);

    BeaconLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BeaconLight"));
    BeaconLight->SetupAttachment(SceneRoot);
    BeaconLight->SetRelativeLocation(FVector(0.0f, 0.0f, 320.0f));
    BeaconLight->SetLightColor(FLinearColor(0.46f, 0.92f, 1.0f));
    BeaconLight->SetIntensity(0.16f * (2400.0f));
    BeaconLight->SetAttenuationRadius(1550.0f);

    WellLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("WellLabel"));
    WellLabel->SetupAttachment(SceneRoot);
    WellLabel->SetRelativeLocation(FVector(0.0f, 0.0f, 180.0f));
    WellLabel->SetHorizontalAlignment(EHTA_Center);
    WellLabel->SetTextRenderColor(FColor(150, 235, 255));
    WellLabel->SetWorldSize(88.0f);
    WellLabel->SetText(FText::FromString(TEXT("LIGHT WELL")));
    WellLabel->SetHiddenInGame(true);
}

void ALightWell::BeginPlay()
{
    Super::BeginPlay();

    // BeginPlay overrides serialized component visuals without relocating or
    // rewriting authored actors. Interaction sphere and collision remain intact.
    UStaticMesh* Reliquary = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/ForgedV1/SM_LW_StoneReliquary.SM_LW_StoneReliquary"));
    UStaticMesh* Crystal = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/ForgedV1/SM_LW_ReliquaryCrystal.SM_LW_ReliquaryCrystal"));
    if (Reliquary && Crystal)
    {
        bUsingForgedReliquary = true;
        WellMesh->SetStaticMesh(Reliquary);
        WellMesh->EmptyOverrideMaterials();
        WellMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -50.0f));
        WellMesh->SetRelativeScale3D(FVector::OneVector);
        BeaconCoreMesh->SetStaticMesh(Crystal);
        BeaconCoreMesh->EmptyOverrideMaterials();
        BeaconCoreMesh->SetRelativeScale3D(FVector::OneVector);
        BeaconCoreMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 66.0f));
        UE_LOG(LogTemp, Display, TEXT("LW_FORGED_RELIQUARY well=%s radius=%.0f collision_unchanged=true"), *GetName(), PurificationRadius);
    }

    // Dynamic material tinting must run at play time; doing it in the constructor
    // taints the CDO and makes placed instances unserializable into a .umap.
    ApplyLightWellMeshColor(WellMesh, FLinearColor(0.34f, 0.95f, 1.0f), true);
    ApplyLightWellMeshColor(RestorationRingMesh, FLinearColor(0.84f, 0.62f, 0.18f), false);
    ApplyLightWellMeshColor(PurificationProgressRingMesh, FLinearColor(0.35f, 0.92f, 1.0f), true);
    ApplyLightWellMeshColor(BeaconCoreMesh, FLinearColor(0.42f, 0.96f, 1.0f), true);

    PurificationSphere->SetSphereRadius(PurificationRadius);
    PurificationSphere->OnComponentBeginOverlap.AddDynamic(this, &ALightWell::OnPurificationBegin);
    PurificationSphere->OnComponentEndOverlap.AddDynamic(this, &ALightWell::OnPurificationEnd);
    OnPurificationChanged.Broadcast(GetPurification01(), IsBeingPurified());
}

void ALightWell::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (bPurified)
    {
        RefreshWellVisuals();
        return;
    }

    if (bPlayerInside)
    {
        if (GetWorld()->GetTimeSeconds() >= NextContestCheck)
        {
            NextContestCheck = GetWorld()->GetTimeSeconds() + 0.20f;
            const bool bPrevious = bContested;
            bContested = false;
            for (TActorIterator<AShadowEnemy> It(GetWorld()); It; ++It)
            {
                if (!It->IsDying() && FVector::DistSquared2D(It->GetActorLocation(), GetActorLocation()) < FMath::Square(PurificationRadius)
                    && FMath::Abs(It->GetActorLocation().Z - GetActorLocation().Z) < 240.0f)
                { bContested = true; break; }
            }
            if (bPrevious != bContested)
                UE_LOG(LogTemp, Display, TEXT("LW_WELL_CONTESTED well=%s contested=%d"), *GetName(), bContested);
        }
        TimeSincePlayerLeft = 0.0f;
        if (!bContested) SetPurificationProgress(PurificationProgress + DeltaSeconds);
        RefreshWellVisuals();

        if (PurificationProgress >= PurificationSeconds)
        {
            CompletePurification();
        }

        return;
    }

    TimeSincePlayerLeft += DeltaSeconds;
    if (TimeSincePlayerLeft >= DecayDelaySeconds && PurificationProgress > 0.0f)
    {
        const float DecayRate = PurificationSeconds / FMath::Max(0.01f, DecaySeconds);
        SetPurificationProgress(PurificationProgress - DecayRate * DeltaSeconds);
    }

    RefreshWellVisuals();
}

float ALightWell::GetPurification01() const
{
    return FMath::Clamp(PurificationProgress / FMath::Max(0.01f, PurificationSeconds), 0.0f, 1.0f);
}

void ALightWell::OnPurificationBegin(
    UPrimitiveComponent* OverlappedComponent,
    AActor* OtherActor,
    UPrimitiveComponent* OtherComp,
    int32 OtherBodyIndex,
    bool bFromSweep,
    const FHitResult& SweepResult)
{
    ALightWarriorCharacter* Character = Cast<ALightWarriorCharacter>(OtherActor);
    if (!Character || bPurified)
    {
        return;
    }

    PurifyingCharacter = Character;
    SetPlayerInside(true);

    if (!bHasStartedPurification)
    {
        bHasStartedPurification = true;
        OnPurificationStarted.Broadcast(this);
        WellLabel->SetText(FText::FromString(TEXT("HOLD THE WELL")));
        WellLabel->SetTextRenderColor(FColor(255, 232, 128));
    }
}

void ALightWell::OnPurificationEnd(
    UPrimitiveComponent* OverlappedComponent,
    AActor* OtherActor,
    UPrimitiveComponent* OtherComp,
    int32 OtherBodyIndex)
{
    if (OtherActor != PurifyingCharacter)
    {
        return;
    }

    PurifyingCharacter = nullptr;
    SetPlayerInside(false);
}

void ALightWell::SetPlayerInside(bool bNewPlayerInside)
{
    if (bPlayerInside == bNewPlayerInside)
    {
        return;
    }

    bPlayerInside = bNewPlayerInside;
    const FLinearColor ActiveColor = bPlayerInside ? FLinearColor(1.0f, 0.82f, 0.24f) : FLinearColor(0.42f, 0.96f, 1.0f);
    ApplyLightWellMeshColor(WellMesh, ActiveColor, true);
    ApplyLightWellMeshColor(PurificationProgressRingMesh, ActiveColor, true);
    ApplyLightWellMeshColor(BeaconCoreMesh, ActiveColor, true);

    // A Niagara fountain marks the well as actively purifying.
    if (bPlayerInside && !bPurified && !PurifyingVfx)
    {
        PurifyingVfx = FLightWarriorVfx::SpawnAttached(SceneRoot, TEXT("/Game/LightWarrior/VFX/NS_LW_WellBeacon.NS_LW_WellBeacon"), bUsingForgedReliquary ? 0.35f : 1.4f);
    }
    else if (!bPlayerInside && PurifyingVfx)
    {
        PurifyingVfx->Deactivate();
        PurifyingVfx->DestroyComponent();
        PurifyingVfx = nullptr;
    }

    OnPurificationChanged.Broadcast(GetPurification01(), IsBeingPurified());
}

void ALightWell::SetPurificationProgress(float NewProgress)
{
    const float ClampedProgress = FMath::Clamp(NewProgress, 0.0f, PurificationSeconds);
    if (FMath::IsNearlyEqual(PurificationProgress, ClampedProgress))
    {
        return;
    }

    PurificationProgress = ClampedProgress;
    OnPurificationChanged.Broadcast(GetPurification01(), IsBeingPurified());

    const float LightAlpha = GetPurification01();
    WellLight->SetIntensity(0.16f * (FMath::Lerp(650.0f, 3600.0f, LightAlpha)));
    WellLight->SetAttenuationRadius(FMath::Lerp(720.0f, 1250.0f, LightAlpha));
}

void ALightWell::CompletePurification()
{
    if (bPurified)
    {
        return;
    }

    bPurified = true;
    PurificationProgress = PurificationSeconds;
    if (bUsingForgedReliquary)
    {
        WellMesh->SetRelativeScale3D(FVector::OneVector);
    }
    else if (WellMesh && WellMesh->GetStaticMesh() && WellMesh->GetStaticMesh()->GetName().StartsWith(TEXT("SM_LW_")))
    {
        WellMesh->SetRelativeScale3D(FVector(0.42f));
    }
    else
    {
        WellMesh->SetRelativeScale3D(FVector(1.85f, 1.85f, 0.62f));
    }
    ApplyLightWellMeshColor(WellMesh, FLinearColor(0.94f, 0.68f, 0.20f), false);
    ApplyLightWellMeshColor(BeaconCoreMesh, FLinearColor(1.0f, 0.88f, 0.24f), true);
    BeaconCoreMesh->SetRelativeScale3D(FVector(bUsingForgedReliquary ? 1.0f : 2.0f));

    if (PurifyingVfx)
    {
        PurifyingVfx->Deactivate();
        PurifyingVfx->DestroyComponent();
        PurifyingVfx = nullptr;
    }

    // Niagara restoration burst; the scaled halo ring only as a fallback.
    if (!FLightWarriorVfx::SpawnAt(GetWorld(), TEXT("/Game/LightWarrior/VFX/NS_LW_WellBurst.NS_LW_WellBurst"), GetActorLocation() + FVector(0.0f, 0.0f, 40.0f), 1.6f))
    {
        RestorationRingMesh->SetHiddenInGame(false);
        RestorationRingMesh->SetRelativeScale3D(FVector(3.2f, 3.2f, 0.025f));
    }
    WellLight->SetLightColor(FLinearColor(1.0f, 0.92f, 0.45f));
    WellLight->SetIntensity(0.16f * (4200.0f));
    WellLight->SetAttenuationRadius(1450.0f);
    BeaconLight->SetLightColor(FLinearColor(1.0f, 0.82f, 0.22f));
    BeaconLight->SetIntensity(0.16f * (6200.0f));
    BeaconLight->SetAttenuationRadius(1850.0f);
    WellLabel->SetText(FText::FromString(TEXT("FIELD EXPANDS")));
    WellLabel->SetTextRenderColor(FColor(245, 245, 180));
    ULightWarriorAudio::PlaySfx(this, ELightWarriorSfx::CircleExpand, GetActorLocation(), 0.92f);

    ExpandSacredCircle();
    RepelNearbyShadows();
    OnPurificationChanged.Broadcast(1.0f, false);
    OnPurified.Broadcast(this);
}

void ALightWell::RefreshWellVisuals()
{
    const float Progress01 = GetPurification01();
    const float Pulse = GetWorld()
        ? 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * (bPlayerInside ? 9.0f : 3.2f))
        : 0.5f;

    if (PurificationProgressRingMesh)
    {
        const float RingScale = bPurified
            ? 52.0f
            : FMath::Lerp(24.0f, 46.0f, Progress01) + Pulse * (bPlayerInside ? 5.0f : 1.8f);
        PurificationProgressRingMesh->SetHiddenInGame(false);
        PurificationProgressRingMesh->SetRelativeScale3D(FVector(RingScale / 100.0f));
        PurificationProgressRingMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -50.0f + Pulse * 2.0f));
    }

    if (BeaconCoreMesh && bUsingForgedReliquary)
    {
        BeaconCoreMesh->SetRelativeScale3D(FVector::OneVector);
        BeaconCoreMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 66.0f + Pulse * 2.0f));
        BeaconCoreMesh->SetRelativeRotation(FRotator(0.0f, GetWorld()->GetTimeSeconds() * 12.0f, 0.0f));
    }
    else if (BeaconCoreMesh)
    {
        const float CoreScale = bPurified
            ? 2.0f
            : FMath::Lerp(bPlayerInside ? 1.45f : 1.05f, 1.9f, FMath::Max(Progress01, Pulse * 0.55f));
        BeaconCoreMesh->SetRelativeScale3D(FVector(CoreScale, CoreScale, CoreScale));
        BeaconCoreMesh->SetRelativeLocation(FVector(0.0f, 0.0f, bPurified ? 245.0f : 205.0f + Pulse * (bPlayerInside ? 42.0f : 22.0f)));
        // Rate is degrees per second, not per rendered frame. Refresh may also
        // be called by state transitions, so absolute time is idempotent.
        const float BeaconYaw = GetWorld() ? GetWorld()->GetTimeSeconds() * 60.0f : 0.0f;
        BeaconCoreMesh->SetRelativeRotation(FRotator(0.0f, FMath::Fmod(BeaconYaw, 360.0f), 0.0f));
    }

    if (WellLight && !bPurified)
    {
        const float BaseIntensity = bPlayerInside ? FMath::Lerp(2200.0f, 5200.0f, Pulse) : FMath::Lerp(900.0f, 1450.0f, Pulse);
        WellLight->SetIntensity(0.16f * (BaseIntensity + Progress01 * 1800.0f));
        WellLight->SetLightColor(FMath::Lerp(FLinearColor(0.46f, 0.92f, 1.0f), FLinearColor(1.0f, 0.82f, 0.24f), Progress01));
        WellLight->SetAttenuationRadius(FMath::Lerp(920.0f, 1480.0f, Progress01));
    }

    if (BeaconLight && !bPurified)
    {
        BeaconLight->SetIntensity(0.16f * (FMath::Lerp(1800.0f, bPlayerInside ? 7200.0f : 3200.0f, FMath::Max(Progress01, Pulse * 0.42f))));
        BeaconLight->SetLightColor(bPlayerInside ? FLinearColor(1.0f, 0.82f, 0.24f) : FLinearColor(0.46f, 0.92f, 1.0f));
    }
}

void ALightWell::ExpandSacredCircle() const
{
    for (TActorIterator<ASacredCircle> It(GetWorld()); It; ++It)
    {
        It->ExpandFromCombat(CircleExpansionOnPurified);
        return;
    }
}

void ALightWell::RepelNearbyShadows()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    const FVector BurstOrigin = GetActorLocation();
    for (TActorIterator<AShadowEnemy> It(World); It; ++It)
    {
        AShadowEnemy* Enemy = *It;
        if (!Enemy)
        {
            continue;
        }

        const FVector ToEnemy = Enemy->GetActorLocation() - BurstOrigin;
        if (ToEnemy.SizeSquared2D() > FMath::Square(RestorationBurstRadius))
        {
            continue;
        }

        const FVector PushDirection = FVector(ToEnemy.X, ToEnemy.Y, 0.0f).GetSafeNormal();
        Enemy->LaunchCharacter(PushDirection * 1250.0f + FVector(0.0f, 0.0f, 260.0f), true, true);
        Enemy->TakeDamage(RestorationBurstDamage, FDamageEvent(), nullptr, this);
    }
}
