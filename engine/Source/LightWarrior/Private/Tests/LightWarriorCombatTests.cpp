#include "LightWarriorCombatRules.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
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
#endif
