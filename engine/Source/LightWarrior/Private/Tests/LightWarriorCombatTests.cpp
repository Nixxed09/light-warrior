#include "LightWarriorCombatRules.h"
#include "Misc/AutomationTest.h"
#include "LightWarriorCharacter.h"
#include "Engine/World.h"
#include "GameFramework/SpringArmComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "EngineUtils.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/DamageEvents.h"
#include "Engine/GameInstance.h"
#include "HealingPickup.h"
#include "LightWarriorCampaign.h"
#include <limits>

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLWHealingTest, "LightWarrior.Combat.HealingSupplies",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLWHealingTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Healing test world"), World)) return false;
    // APawn refuses all damage without an authoritative GameMode. A plain
    // engine mode supplies that authority without mission/saving side effects.
    World->SetGameInstance(NewObject<UGameInstance>());
    FURL URL;
    URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
    if (!TestTrue(TEXT("Damage-authoritative fixture"), World->SetGameMode(URL)))
    { World->DestroyWorld(false); return false; }
    for (int32 Tier = 0; Tier < 3; ++Tier)
    {
        auto* Hero = World->SpawnActor<ALightWarriorCharacter>();
        auto* Pickup = World->SpawnActor<AHealingPickup>();
        if (!Hero || !Pickup) { AddError(TEXT("Cannot spawn healing test actors")); World->DestroyWorld(false); return false; }
        Pickup->SetTier(Tier);
        const auto* Sphere = Pickup->FindComponentByClass<USphereComponent>();
        if (TestNotNull(TEXT("Physical pickup detector"), Sphere))
        {
            TestEqual(TEXT("Pawn collection stays overlap-only"), Sphere->GetCollisionResponseToChannel(ECC_Pawn), ECR_Overlap);
            TestEqual(TEXT("Pickup cannot occlude combat"), Sphere->GetCollisionResponseToChannel(ECC_WorldStatic), ECR_Ignore);
            TestEqual(TEXT("Pickup cannot push camera"), Sphere->GetCollisionResponseToChannel(ECC_Camera), ECR_Ignore);
            TestEqual(TEXT("Pickup cannot block sight"), Sphere->GetCollisionResponseToChannel(ECC_Visibility), ECR_Ignore);
            FCollisionQueryParams Query;
            for (TActorIterator<ALightWarriorCharacter> It(World); It; ++It) Query.AddIgnoredActor(*It);
            FHitResult Hit;
            TestFalse(TEXT("Real combat-channel ray passes through full-health supply"), World->LineTraceSingleByChannel(Hit, FVector(-200,0,0), FVector(200,0,0), ECC_WorldStatic, Query));
        }
        TestFalse(TEXT("Full health does not waste a pickup"), Pickup->TryCollect(Hero));
        TestFalse(TEXT("Full-health pickup remains available"), Pickup->IsCollected());
        Hero->TakeDamage(190, FDamageEvent(), nullptr, nullptr);
        TestEqual(TEXT("Actual production damage applied"), Hero->GetHealth(), 10.0f);
        TestTrue(TEXT("Damaged player collects supply"), Pickup->TryCollect(Hero));
        TestEqual(TEXT("Tier restores its advertised amount"), Hero->GetHealth(), 10.0f + LightWarriorCampaign::HealingAmount(Tier));
        TestEqual(TEXT("HUD reports the actual gain"), Hero->GetLastHealingAmount(), LightWarriorCampaign::HealingAmount(Tier));
        TestTrue(TEXT("Healing feedback is visible"), Hero->GetHealingFeedbackRemaining() > 0);
        TestFalse(TEXT("Same pickup cannot heal twice"), Pickup->TryCollect(Hero));
        TestEqual(TEXT("Large heal clamps at max"), Hero->RestoreHealth(1000), Hero->GetMaxHealth() - (10.0f + LightWarriorCampaign::HealingAmount(Tier)));
        TestEqual(TEXT("No overheal"), Hero->GetHealth(), Hero->GetMaxHealth());
        TestEqual(TEXT("Negative amount rejected"), Hero->RestoreHealth(-25), 0.0f);
        TestEqual(TEXT("NaN rejected"), Hero->RestoreHealth(std::numeric_limits<float>::quiet_NaN()), 0.0f);
        TestEqual(TEXT("Infinity rejected"), Hero->RestoreHealth(std::numeric_limits<float>::infinity()), 0.0f);
        Hero->TakeDamage(1000, FDamageEvent(), nullptr, nullptr);
        TestEqual(TEXT("Healing cannot revive defeat"), Hero->RestoreHealth(120), 0.0f);
        auto* Unused = World->SpawnActor<AHealingPickup>();
        TestFalse(TEXT("Defeated hero cannot consume supply"), Unused->TryCollect(Hero));
    }
    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLWCampaignTest, "LightWarrior.Combat.CampaignDefinitions",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLWCampaignTest::RunTest(const FString& Parameters)
{
    using namespace LightWarriorCampaign;
    for (int32 Index = 0; Index < LevelCount; ++Index)
    {
        TestEqual(TEXT("Map resolves its arena index"), IndexForMap(MapPath(Index)), Index);
        TestEqual(TEXT("PIE prefix is supported"), IndexForMap(FString(TEXT("UEDPIE_0_")) + MapPath(Index)), Index);
        for (int32 Well = 0; Well < 3; ++Well)
            TestTrue(TEXT("Objective stays inside floor/nav bounds"), WellPosition(Index, Well).Size2D() < 2500);
    }
    TestTrue(TEXT("New arenas have distinct routes"), !WellPosition(1, 0).Equals(WellPosition(0, 0)) && !WellPosition(2, 2).Equals(WellPosition(1, 2)));
    TestEqual(TEXT("Invalid low tier clamps to small"), HealingAmount(-1), 25.0f);
    TestEqual(TEXT("Invalid high tier clamps to large"), HealingAmount(999), 120.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLWForgedWeaponTest, "LightWarrior.Combat.ForgedWeaponAttachment",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLWForgedWeaponTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Transient world"), World)) return false;
    ALightWarriorCharacter* Hero = World->SpawnActor<ALightWarriorCharacter>();
    if (!TestNotNull(TEXT("Production hero"), Hero)) { World->DestroyWorld(false); return false; }
    TArray<UStaticMeshComponent*> Components;
    Hero->GetComponents(Components);
    UStaticMeshComponent* Weapon = nullptr;
    for (auto* Component : Components) if (Component->GetFName() == TEXT("ForgedWeaponMesh")) Weapon = Component;
    if (TestNotNull(TEXT("Real hand weapon component"), Weapon))
    {
        TestTrue(TEXT("Attached to animated hero mesh"), Weapon->GetAttachParent() == Hero->GetMesh());
        TestEqual(TEXT("Actual right-hand bone"), Weapon->GetAttachSocketName(), FName(TEXT("hand_r")));
        TestTrue(TEXT("Bone exists in current rig"), Hero->GetMesh()->DoesSocketExist(TEXT("hand_r")));
        AddInfo(FString::Printf(TEXT("Hand component transform: %s"), *Hero->GetMesh()->GetSocketTransform(TEXT("hand_r"), RTS_Component).ToString()));
        TestTrue(TEXT("No arbitrary hundred-fold component scale"), Weapon->GetRelativeScale3D().Equals(FVector::OneVector));
        TestTrue(TEXT("Do not inherit the rig's 100x bone scale"), Weapon->IsUsingAbsoluteScale());
        TestTrue(TEXT("Actual world scale remains one after attachment"), Weapon->GetComponentScale().Equals(FVector::OneVector, .001f));
        TestTrue(TEXT("Grip remains within 10cm of hand, not 6m away"), FVector::Dist(Weapon->GetComponentLocation(), Hero->GetMesh()->GetSocketLocation(TEXT("hand_r"))) < 10.0f);
        TestEqual(TEXT("Art cannot block movement or attacks"), Weapon->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
        if (TestNotNull(TEXT("Sword asset loaded before power is earned"), Weapon->GetStaticMesh().Get()))
        {
            TestEqual(TEXT("Starts with the forged sword"), Weapon->GetStaticMesh()->GetFName(), FName(TEXT("SM_LW_ForgedSword")));
            TestTrue(TEXT("Sword is 1.245m, not 1.245cm or 124.5m"), FMath::IsNearlyEqual(Weapon->GetStaticMesh()->GetBounds().BoxExtent.Z * 2, 124.5f, 1.0f));
        }
    }
    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLWHudInputTest, "LightWarrior.Combat.HudBearingAndHeldStrike",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLWHudInputTest::RunTest(const FString& Parameters)
{
    using namespace LightWarriorCombat;
    TestTrue(TEXT("Camera north: north target is ahead"), CameraRelativeBearing(90, FVector(0, 100, 0)).Equals(FVector2D(0, 1), 0.001f));
    TestTrue(TEXT("Camera north: east target is left"), CameraRelativeBearing(90, FVector(100, 0, 0)).Equals(FVector2D(-1, 0), 0.001f));
    TestTrue(TEXT("Camera east: west target is behind"), CameraRelativeBearing(0, FVector(-100, 0, 0)).Equals(FVector2D(0, -1), 0.001f));
    FStrikeRhythm Rhythm;
    TestFalse(TEXT("Released with no buffer cannot repeat"), Rhythm.CanStart(false, false));
    TestTrue(TEXT("Held starts when ready"), Rhythm.CanStart(true, false));
    Rhythm.Begin(0.1f, 0.32f);
    Rhythm.Advance(0.20f);
    TestFalse(TEXT("Hold cannot bypass recovery"), Rhythm.CanStart(true, false));
    Rhythm.Advance(0.13f);
    TestTrue(TEXT("Hold repeats at recovery end"), Rhythm.CanStart(true, false));
    TestFalse(TEXT("Dash blocks held repeat"), Rhythm.CanStart(true, true));
    TestFalse(TEXT("Release stops repetition"), Rhythm.CanStart(false, false));
    Rhythm.Buffer = 0.1f;
    TestTrue(TEXT("Tap buffer still works"), Rhythm.CanStart(false, false));
    Rhythm.CancelForDodge();
    TestFalse(TEXT("Dash clears buffered strike"), Rhythm.CanStart(false, false));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLWCameraMovementTest, "LightWarrior.Combat.CameraRelativeMovementDoesNotSpiral",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLWCameraMovementTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Transient test world"), World)) return false;
    // CreateWorld already initializes the world; initializing twice duplicates
    // WorldSettings and fatally fails in UE 5.8.
    ALightWarriorCharacter* Hero = World->SpawnActor<ALightWarriorCharacter>();
    if (!TestNotNull(TEXT("Actual production character"), Hero)) { World->DestroyWorld(false); return false; }
    USpringArmComponent* Boom = Hero->FindComponentByClass<USpringArmComponent>();
    if (!TestNotNull(TEXT("Production camera boom"), Boom)) { World->DestroyWorld(false); return false; }
    TestTrue(TEXT("Camera rotation is independent of body rotation"), Boom->IsUsingAbsoluteRotation());
    Boom->SetRelativeRotation(FRotator(-30.0f, 35.0f, 0.0f));
    const FVector Forward = FRotator(0.0f, 35.0f, 0.0f).Vector();
    for (float BodyYaw : {0.0f, 90.0f, 180.0f, -90.0f, 35.0f})
    {
        Hero->SetActorRotation(FRotator(0.0f, BodyYaw, 0.0f));
        const FRotator CameraYaw(0.0f, Boom->GetComponentRotation().Yaw, 0.0f);
        TestTrue(TEXT("Turning/strafe/attack facing cannot steer held forward"), CameraYaw.Vector().Equals(Forward, 0.001f));
        Hero->AddMovementInput(CameraYaw.Vector(), 1.0f, true);
        TestTrue(TEXT("Forward input remains a straight world-space direction"), Hero->ConsumeMovementInputVector().Equals(Forward, 0.001f));
    }
    Boom->SetRelativeRotation(FRotator(-30.0f, 80.0f, 0.0f));
    Hero->SetActorRotation(FRotator(0.0f, -120.0f, 0.0f));
    TestTrue(TEXT("Mouse-style orbit changes heading and body still cannot rotate it"),
        FMath::Abs(FMath::FindDeltaAngleDegrees(Boom->GetComponentRotation().Yaw, 80.0f)) < 0.001f);
    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLWCombatRangeTest, "LightWarrior.Combat.PursuitAndMissRecovery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLWCombatRangeTest::RunTest(const FString& Parameters)
{
    using namespace LightWarriorCombat;
    for (float Range : {165.0f, 245.0f, 315.0f})
        TestTrue(TEXT("Nav stop including capsules is inside strike range"), PursuitAcceptance(Range, 42.0f, 42.0f) + 84.0f < Range);
    TestFalse(TEXT("Tell cannot resolve early"), WindupExpired(true, 0.01f));
    TestTrue(TEXT("Expired tell ALWAYS resolves even after target leaves"), WindupExpired(true, 0.0f));
    TestFalse(TEXT("No attack means no resolution"), WindupExpired(false, 0.0f));
    TestTrue(TEXT("Disc includes target capsule at edge"), InAttackDisc(FVector::ZeroVector, FVector(200, 0, 0), 165, 42));
    TestFalse(TEXT("Outside disc is a miss"), InAttackDisc(FVector::ZeroVector, FVector(220, 0, 0), 165, 42));
    TestFalse(TEXT("No hits through a floor"), InAttackDisc(FVector::ZeroVector, FVector(0, 0, 200), 165, 42));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLWStrikeRhythmTest, "LightWarrior.Combat.BufferedStrikeRhythm",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLWStrikeRhythmTest::RunTest(const FString& Parameters)
{
    using namespace LightWarriorCombat;
    FStrikeRhythm Strike;
    Strike.Begin(0.10f, 0.32f);
    TestFalse(TEXT("Damage waits for contact frame"), Strike.Advance(0.04f));
    TestTrue(TEXT("Damage resolves at windup end"), Strike.Advance(0.07f));
    TestFalse(TEXT("Same strike never hits twice"), Strike.Advance(0.01f));
    TestTrue(TEXT("Recovery still blocks next swing"), Strike.Recovery > 0.0f);
    Strike.Buffer = 0.18f;
    Strike.Advance(0.21f);
    TestEqual(TEXT("Early buffered input expires"), Strike.Buffer, 0.0f);
    Strike.Begin(0.20f, 0.56f);
    Strike.Advance(0.45f);
    Strike.Buffer = 0.18f;
    Strike.Advance(0.12f);
    TestTrue(TEXT("Late input remains at end of recovery"), Strike.Recovery == 0.0f && Strike.Buffer > 0.0f);
    Strike.Begin(0.20f, 0.56f);
    Strike.Buffer = 0.18f;
    Strike.CancelForDodge();
    TestFalse(TEXT("Dodge cancels pending hit"), Strike.Advance(0.25f));
    TestEqual(TEXT("Dodge clears queued attack"), Strike.Buffer, 0.0f);
    Strike.Begin(0.10f, 0.32f);
    TestTrue(TEXT("Large frame resolves exactly once"), Strike.Advance(0.5f));
    TestFalse(TEXT("No duplicate after large frame"), Strike.Advance(0.5f));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLWQuickstepTest, "LightWarrior.Combat.QuickstepAndEvadeWindow",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLWQuickstepTest::RunTest(const FString& Parameters)
{
    using namespace LightWarriorCombat;
    TestTrue(TEXT("Quickstep begins protected"), DodgeEvadesEnemyHit(0.20f, 0.20f));
    TestTrue(TEXT("Protected near end of first 160ms"), DodgeEvadesEnemyHit(0.05f, 0.20f));
    TestFalse(TEXT("Recovery tail is vulnerable"), DodgeEvadesEnemyHit(0.03f, 0.20f));
    TestFalse(TEXT("No protection outside quickstep"), DodgeEvadesEnemyHit(0.0f, 0.20f));
    TestEqual(TEXT("Initial speed"), QuickstepSpeed(0.20f, 0.20f, 1800.0f), 1800.0f);
    TestEqual(TEXT("Controlled landing speed"), QuickstepSpeed(0.0f, 0.20f, 1800.0f), 1000.0f);
    float Distance = 0.0f;
    for (int32 Index = 0; Index < 200; ++Index)
        Distance += QuickstepSpeed(0.20f - (Index + 0.5f) * 0.001f, 0.20f, 1800.0f) * 0.001f;
    TestTrue(TEXT("Unobstructed distance is 2.8m, not unbounded launch slide"), FMath::Abs(Distance - 280.0f) < 0.1f);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLWSanctuaryRulesTest, "LightWarrior.Combat.SanctuaryBossRules",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLWSanctuaryRulesTest::RunTest(const FString& Parameters)
{
    using namespace LightWarriorCombat;
    TestFalse(TEXT("Surviving boss or guard prevents victory"), SanctuaryCleared(1, true));
    TestFalse(TEXT("Failed boss spawn never awards free victory"), SanctuaryCleared(0, false));
    TestTrue(TEXT("Defeated boss and guards reclaim sanctuary"), SanctuaryCleared(0, true));
    TestEqual(TEXT("Windup armour is bounded"), SovereignDamageMultiplier(true, false), 0.65f);
    TestEqual(TEXT("Recovery rewards aggression"), SovereignDamageMultiplier(false, true), 1.25f);
    TestEqual(TEXT("Neutral damage unchanged"), SovereignDamageMultiplier(false, false), 1.0f);
    TestTrue(TEXT("Phase-two slam inside visible footprint"), InAttackDisc(FVector::ZeroVector, FVector(430, 0, 0), 430, 0));
    TestFalse(TEXT("No invisible damage outside phase-two footprint"), InAttackDisc(FVector::ZeroVector, FVector(431, 0, 0), 430, 0));
    return true;
}
#endif
