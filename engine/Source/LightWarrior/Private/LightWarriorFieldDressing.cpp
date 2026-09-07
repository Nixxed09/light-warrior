#include "LightWarriorFieldDressing.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextRenderActor.h"
#include "Engine/World.h"
#include "LightShardPickup.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ThunderHammerTemple.h"

namespace
{
void ApplyDressingColor(UStaticMeshComponent* MeshComponent, const FLinearColor& Color, bool bEmissive)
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

void SetDressingActorLabel(AActor* Actor, const FString& Label)
{
#if WITH_EDITOR
    if (Actor)
    {
        Actor->SetActorLabel(Label);
    }
#endif
}

AStaticMeshActor* SpawnDressingMesh(
    UWorld* World,
    UStaticMesh* Mesh,
    const FVector& Location,
    const FRotator& Rotation,
    const FVector& Scale,
    const FLinearColor& Color,
    bool bEmissive,
    const FString& Label)
{
    if (!World || !Mesh)
    {
        return nullptr;
    }

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(Location, Rotation, SpawnParams);
    if (!Actor)
    {
        return nullptr;
    }

    Actor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
    Actor->GetStaticMeshComponent()->SetStaticMesh(Mesh);
    Actor->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Actor->GetStaticMeshComponent()->SetCastShadow(false);
    Actor->SetActorScale3D(Scale);
    SetDressingActorLabel(Actor, Label);
    ApplyDressingColor(Actor->GetStaticMeshComponent(), Color, bEmissive);
    return Actor;
}
}

void FLightWarriorFieldDressing::SpawnBeaconLight(UWorld* World, const FVector& Location, const FLinearColor& Color, float Intensity, float Radius, const TCHAR* Label)
{
    if (!World)
    {
        return;
    }

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    APointLight* Beacon = World->SpawnActor<APointLight>(Location, FRotator::ZeroRotator, SpawnParams);
    if (Beacon && Beacon->PointLightComponent)
    {
        Beacon->PointLightComponent->SetLightColor(Color);
        Beacon->PointLightComponent->SetIntensity(Intensity);
        Beacon->PointLightComponent->SetAttenuationRadius(Radius);
        SetDressingActorLabel(Beacon, Label);
    }
}

void FLightWarriorFieldDressing::SpawnLightShard(UWorld* World, const FVector& SpawnLocation, const TCHAR* LabelPrefix, int32 Index)
{
    if (!World)
    {
        return;
    }

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

    ALightShardPickup* Shard = World->SpawnActor<ALightShardPickup>(ALightShardPickup::StaticClass(), SpawnLocation, FRotator::ZeroRotator, SpawnParams);
    if (Shard)
    {
        SetDressingActorLabel(Shard, FString::Printf(TEXT("%s_%02d"), LabelPrefix, Index));
    }
}

void FLightWarriorFieldDressing::SpawnRouteSegment(UWorld* World, const FVector& Start, const FVector& End, const FLinearColor& Color, const TCHAR* Label)
{
    if (!World)
    {
        return;
    }

    UStaticMesh* PathMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Arena/SM_LW_GoldSeam_04.SM_LW_GoldSeam_04"));
    const bool bUsingGeneratedPathMesh = PathMesh != nullptr;
    if (!PathMesh)
    {
        PathMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    }
    if (!PathMesh)
    {
        return;
    }

    const FVector Delta = End - Start;
    const FVector Midpoint = Start + Delta * 0.5f + FVector(0.0f, 0.0f, bUsingGeneratedPathMesh ? -50.0f : -34.0f);
    const float Length = Delta.Size2D();
    const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X));
    const FVector Scale = bUsingGeneratedPathMesh
        ? FVector(FMath::Max(7.0f, Length / 78.0f), 3.4f, 3.4f)
        : FVector(FMath::Max(1.0f, Length / 100.0f), 0.46f, 0.035f);

    SpawnDressingMesh(
        World,
        PathMesh,
        Midpoint,
        FRotator(0.0f, Yaw, 0.0f),
        Scale,
        bUsingGeneratedPathMesh ? Color : Color * 0.62f,
        false,
        Label);
}

void FLightWarriorFieldDressing::SpawnTempleUnlockRewards(UWorld* World, AThunderHammerTemple* Temple)
{
    if (!World || !Temple)
    {
        return;
    }

    const FVector TempleLocation = Temple->GetActorLocation();
    const FVector RouteStart(0.0f, 420.0f, 0.0f);
    const FVector RouteMid(0.0f, 1320.0f, 0.0f);
    const FVector RouteEnd = TempleLocation + FVector(0.0f, -320.0f, 0.0f);

    SpawnRouteSegment(World, RouteStart, RouteMid, FLinearColor(0.30f, 0.95f, 1.0f), TEXT("LW_AwakenedTempleRoute_01"));
    SpawnRouteSegment(World, RouteMid, RouteEnd, FLinearColor(1.0f, 0.82f, 0.24f), TEXT("LW_AwakenedTempleRoute_02"));
    SpawnBeaconLight(World, RouteStart + FVector(0.0f, 0.0f, 190.0f), FLinearColor(0.30f, 0.82f, 0.92f), 1800.0f, 680.0f, TEXT("LW_TempleRouteBeacon_01"));
    SpawnBeaconLight(World, RouteMid + FVector(0.0f, 0.0f, 205.0f), FLinearColor(0.92f, 0.70f, 0.22f), 2400.0f, 760.0f, TEXT("LW_TempleRouteBeacon_02"));
    SpawnBeaconLight(World, TempleLocation + FVector(0.0f, -260.0f, 265.0f), FLinearColor(0.95f, 0.62f, 0.16f), 4200.0f, 980.0f, TEXT("LW_TempleAwakeBeacon"));

    SpawnLightShard(World, RouteStart + FVector(-130.0f, 260.0f, 90.0f), TEXT("LW_TempleUnlockShard"), 1);
    SpawnLightShard(World, RouteMid + FVector(150.0f, -140.0f, 90.0f), TEXT("LW_TempleUnlockShard"), 2);
    SpawnLightShard(World, TempleLocation + FVector(-260.0f, -360.0f, 90.0f), TEXT("LW_TempleUnlockShard"), 3);
    SpawnLightShard(World, TempleLocation + FVector(260.0f, -360.0f, 90.0f), TEXT("LW_TempleUnlockShard"), 4);
    SpawnLightShard(World, TempleLocation + FVector(0.0f, -680.0f, 90.0f), TEXT("LW_TempleUnlockShard"), 5);
}

void FLightWarriorFieldDressing::SpawnVictoryFieldPayoff(UWorld* World, const FVector& Center)
{
    if (!World)
    {
        return;
    }

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    UStaticMesh* ExpansionMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/VFX/SM_SacredCircle_ExpansionPulse.SM_SacredCircle_ExpansionPulse"));
    UStaticMesh* RingMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/VFX/SM_SacredCircle_MainRing.SM_SacredCircle_MainRing"));
    UStaticMesh* RuneNodeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/VFX/SM_SacredCircle_RuneNode_0.SM_SacredCircle_RuneNode_0"));
    UStaticMesh* ShardMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LightWarrior/Meshes/Pickups/SM_LW_LightShard.SM_LW_LightShard"));
    const FLinearColor Gold(1.0f, 0.78f, 0.20f);
    const FLinearColor Cyan(0.40f, 0.96f, 1.0f);

    SpawnDressingMesh(World, ExpansionMesh ? ExpansionMesh : RingMesh, Center + FVector(0.0f, 0.0f, -50.0f), FRotator::ZeroRotator, FVector(12.0f, 12.0f, 12.0f), Gold, true, TEXT("LW_VictoryFieldExpansion"));
    SpawnDressingMesh(World, RingMesh, Center + FVector(0.0f, 0.0f, -42.0f), FRotator(0.0f, 22.0f, 0.0f), FVector(8.5f, 8.5f, 8.5f), Cyan, true, TEXT("LW_VictoryFieldInnerRing"));

    for (int32 Index = 0; Index < 8; ++Index)
    {
        const float Angle = 2.0f * PI * static_cast<float>(Index) / 8.0f;
        const FVector Direction(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);
        SpawnDressingMesh(
            World,
            RuneNodeMesh,
            Center + Direction * 360.0f + FVector(0.0f, 0.0f, -24.0f),
            FRotator(0.0f, FMath::RadiansToDegrees(Angle), 0.0f),
            FVector(5.4f, 5.4f, 5.4f),
            Index % 2 == 0 ? Gold : Cyan,
            true,
            FString::Printf(TEXT("LW_VictoryRune_%02d"), Index + 1));
    }

    for (int32 Index = 0; Index < 5; ++Index)
    {
        const float Angle = 2.0f * PI * static_cast<float>(Index) / 5.0f + 0.35f;
        const FVector Direction(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);
        SpawnDressingMesh(
            World,
            ShardMesh,
            Center + Direction * 190.0f + FVector(0.0f, 0.0f, 62.0f + Index * 10.0f),
            FRotator(0.0f, FMath::RadiansToDegrees(Angle), 18.0f),
            FVector(0.65f, 0.65f, 0.65f),
            Gold,
            true,
            FString::Printf(TEXT("LW_VictoryLightShard_%02d"), Index + 1));
    }

    FActorSpawnParameters LabelSpawnParams;
    LabelSpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    ATextRenderActor* VictoryLabel = World->SpawnActor<ATextRenderActor>(Center + FVector(0.0f, -120.0f, 165.0f), FRotator(58.0f, 0.0f, 0.0f), LabelSpawnParams);
    if (VictoryLabel && VictoryLabel->GetTextRender())
    {
        VictoryLabel->GetTextRender()->SetHorizontalAlignment(EHTA_Center);
        VictoryLabel->GetTextRender()->SetText(FText::FromString(TEXT("NODE RESTORED")));
        VictoryLabel->GetTextRender()->SetTextRenderColor(FColor(255, 224, 96));
        VictoryLabel->GetTextRender()->SetWorldSize(42.0f);
        SetDressingActorLabel(VictoryLabel, TEXT("LW_VictoryFieldLabel"));
    }

    SpawnBeaconLight(World, Center + FVector(0.0f, 0.0f, 260.0f), Gold, 5600.0f, 1250.0f, TEXT("LW_VictoryFieldBeacon"));
    UE_LOG(LogTemp, Display, TEXT("LW_VICTORY_FIELD_PAYOFF spawned=1 center=%s"), *Center.ToCompactString());
}
