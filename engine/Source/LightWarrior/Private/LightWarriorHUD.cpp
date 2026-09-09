#include "LightWarriorHUD.h"
#include "LightWarriorCampaign.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "LightWarriorCharacter.h"
#include "LightWarriorCombatRules.h"
#include "LightWarriorGameMode.h"
#include "LightWarriorProgressionComponent.h"
#include "LightWell.h"
#include "ThunderHammerTemple.h"

void ALightWarriorHUD::RefreshObjectives()
{
    if (GetWorld()->GetTimeSeconds() < NextObjectiveRefresh) return;
    NextObjectiveRefresh = GetWorld()->GetTimeSeconds() + 1.0f;
    Wells.Reset();
    Temples.Reset();
    for (TActorIterator<ALightWell> It(GetWorld()); It; ++It) Wells.Add(*It);
    for (TActorIterator<AThunderHammerTemple> It(GetWorld()); It; ++It) Temples.Add(*It);
}

void ALightWarriorHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas || !GetWorld()) return;
    const auto* Character = Cast<ALightWarriorCharacter>(GetOwningPawn());
    const auto* Mode = GetWorld()->GetAuthGameMode<ALightWarriorGameMode>();
    // The real UMG shell owns title, pause and results; don't stack combat UI on it.
    if (!Character || !Mode || Mode->GetRunState() != ELightWarriorRunState::Running || GetWorld()->IsPaused()) return;
    RefreshObjectives();
    UIScale = FMath::Clamp(FMath::Min(Canvas->ClipX / 1280.0f, Canvas->ClipY / 720.0f), 0.65f, 2.0f);
    const float W = Canvas->ClipX / UIScale;
    const float H = Canvas->ClipY / UIScale;
    const FLinearColor Panel(0.018f, 0.028f, 0.039f, 0.88f);
    const FLinearColor White(0.93f, 0.95f, 0.91f);
    const FLinearColor Muted(0.63f, 0.72f, 0.75f);
    const FLinearColor Gold(1.0f, 0.79f, 0.32f);
    const FLinearColor Teal(0.34f, 0.89f, 0.78f);
    const FLinearColor Red(1.0f, 0.31f, 0.31f);
    const float Health = Character->GetHealthPercent();

    // Edge warnings leave enemies/telegraphs visible; don't tint the whole scene.
    if (Health < 0.30f)
    {
        const float Alpha = 0.18f + 0.08f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 4.0f);
        DrawPanel(0, 0, 5, H, FLinearColor(0.85f, 0.05f, 0.09f, Alpha));
        DrawPanel(W - 5, 0, 5, H, FLinearColor(0.85f, 0.05f, 0.09f, Alpha));
    }
    DrawPanel(24, 24, 280, 88, Panel);
    DrawPanel(24, 24, 3, 88, Health < 0.30f ? Red : Teal);
    DrawShadowText(TEXT("VITALITY"), 40, 36, Muted, 1.0f);
    DrawShadowText(FString::Printf(TEXT("%.0f / %.0f"), Character->GetHealth(), Character->GetMaxHealth()), 208, 34, White, 1.1f);
    DrawMeter(40, 60, 248, 13, Health, Health < 0.30f ? Red : Teal);
    DrawShadowText(Character->IsOutsideLight() ? TEXT("SHADOW DRAIN - return to the light") : TEXT("IN THE LIGHT"),
        40, 84, Character->IsOutsideLight() ? Gold : Muted, 0.94f);

    const float OX = W - 352;
    if (Character->GetHealingFeedbackRemaining() > 0.0f)
    {
        DrawPanel(24, 118, 280, 30, Panel);
        DrawShadowText(FString::Printf(TEXT("+%.0f HEALTH RESTORED"), Character->GetLastHealingAmount()), 40, 126, Teal, 1.0f);
    }
    DrawPanel(OX, 24, 328, 102, Panel);
    DrawPanel(OX, 24, 3, 102, Gold);
    FString Heading = FString::Printf(TEXT("%d/3  %s"), Mode->GetCampaignLevel() + 1, LightWarriorCampaign::Name(Mode->GetCampaignLevel()));
    FString Instruction = TEXT("Clear defenders. Restore the blue wells.");
    if (Mode->IsFinalWaveStarted())
    {
        Heading = TEXT("DEFEAT THE SOVEREIGN");
        Instruction = FString::Printf(TEXT("%d shadows remaining"), Mode->GetActiveFinalWaveEnemies());
    }
    else if (Mode->IsTempleUnlocked())
    {
        Heading = TEXT("CLAIM THE THUNDER HAMMER");
        Instruction = TEXT("Reach the golden temple.");
    }
    DrawShadowText(Heading, OX + 16, 36, White, 1.12f);
    DrawShadowText(Instruction, OX + 16, 60, Muted, 1.0f);
    for (int32 Index = 0; Index < Mode->GetRequiredLightWells(); ++Index)
        DrawPanel(OX + 16 + Index * 20, 91, 13, 13, Index < Mode->GetPurifiedLightWells() ? Gold : FLinearColor(0.17f, 0.23f, 0.26f));
    DrawShadowText(FString::Printf(TEXT("%d / %d"), Mode->GetPurifiedLightWells(), Mode->GetRequiredLightWells()), OX + 84, 89, Gold);
    DrawShadowText(FormatTime(Mode->IsFinalWaveStarted() ? FMath::Min(Mode->GetRemainingRunSeconds(), Mode->GetFinalWaveRemainingSeconds()) : Mode->GetRemainingRunSeconds()), OX + 251, 88,
        Mode->GetRemainingRunSeconds() < 30.0f ? Red : White, 1.12f);
    if (Mode->IsTempleUnlocked() && !Mode->IsFinalWaveStarted() && Character->GetProgressionComponent())
    {
        const auto* Resources = Character->GetProgressionComponent();
        DrawPanel(OX, 132, 328, 30, Panel);
        DrawShadowText(FString::Printf(TEXT("LIGHT %.0f / 45    SHARDS %.0f / 3"),
            Resources->GetResource(ELightWarriorResource::Light), Resources->GetResource(ELightWarriorResource::ResonanceShards)),
            OX + 16, 140, Gold, 0.95f);
    }
    DrawObjectiveLocator(W, Mode, Character);
    if (const AShadowEnemy* Boss = Mode->GetSanctuaryBoss(); Boss && !Boss->IsDying())
    {
        const float BX = W * 0.5f - 245;
        const FLinearColor Violet(0.81f, 0.48f, 1.0f);
        DrawPanel(BX, 138, 490, 76, Panel);
        DrawShadowText(TEXT("CORRUPTION SOVEREIGN"), BX + 16, 150, White, 1.1f);
        DrawShadowText(Boss->GetSovereignPhase() >= 2 ? TEXT("PHASE II") : TEXT("PHASE I"), BX + 396, 150, Violet);
        DrawMeter(BX + 16, 174, 458, 10, Boss->GetHealthPercent(), Violet);
        const TCHAR* Tell = Boss->IsAwakening() ? TEXT("AWAKENING - prepare for the next pattern") :
            Boss->IsAttackWindingUp() ? TEXT("SLAM INCOMING - leave the ring or quickstep") :
            Boss->IsRecovering() ? TEXT("EXPOSED - strike for bonus damage") : TEXT("Bait the slam. Dodge. Punish the recovery.");
        DrawShadowText(Tell, BX + 16, 194, Boss->IsRecovering() ? Gold : Muted, 0.96f);
    }

    DrawPanel(24, H - 113, 290, 76, Panel);
    const float Ready = Character->GetDashReady01();
    DrawShadowText(TEXT("[SHIFT] QUICKSTEP"), 40, H - 101, White, 1.04f);
    DrawShadowText(Ready >= 0.999f ? TEXT("READY") : TEXT("WAIT"), 252, H - 100, Ready >= 0.999f ? Teal : Muted, 0.95f);
    DrawMeter(40, H - 80, 258, 5, Ready, Teal);
    DrawShadowText(TEXT("[LMB / SPACE] Hold to strike"), 40, H - 62, White, 1.0f);
    DrawShadowText(TEXT("WASD Move   Mouse Look   ESC Pause"), 26, H - 23, Muted, 0.95f);

    if (Character->HasThunderHammer())
    {
        DrawPanel(W - 266, H - 103, 242, 66, Panel);
        DrawShadowText(TEXT("THUNDER HAMMER"), W - 250, H - 90, Gold, 1.08f);
        DrawShadowText(FString::Printf(TEXT("%.1fs POWER REMAINING"), Character->GetThunderHammerRemaining()), W - 250, H - 64, White, 0.98f);
    }

    // Read the well the player occupies, never the maximum progress elsewhere.
    for (const auto& WeakWell : Wells)
    {
        const ALightWell* Well = WeakWell.Get();
        if (!Well || !Well->IsBeingPurified()) continue;
        const float X = W * 0.5f - 185;
        DrawPanel(X, H - 119, 370, 76, Panel);
        DrawShadowText(Well->IsContested() ? TEXT("WELL CONTESTED") : TEXT("RESTORING LIGHT"), X + 16, H - 106, Well->IsContested() ? Red : White, 1.12f);
        DrawShadowText(FString::Printf(TEXT("%.0f%%"), Well->GetPurification01() * 100.0f), X + 305, H - 106, Gold, 1.12f);
        DrawMeter(X + 16, H - 81, 338, 9, Well->GetPurification01(), Gold);
        DrawShadowText(Well->IsContested() ? TEXT("Defeat shadows inside the ring to restore.") : TEXT("Hold the ring. Defenders interrupt restoration."), X + 16, H - 61, Muted, 0.93f);
        break;
    }
    if (Character->HasDodgeCounter())
    {
        const float X = W * 0.5f - 185;
        DrawPanel(X, H - 190, 370, 60, Panel);
        DrawPanel(X, H - 190, 3, 60, Gold);
        DrawShadowText(TEXT("PERFECT DODGE"), X + 16, H - 179, Gold, 1.15f);
        DrawShadowText(TEXT("Strike now: bonus damage + healing"), X + 16, H - 159, White, 0.98f);
        DrawMeter(X + 16, H - 141, 338, 3, Character->GetDodgeCounter01(), Gold);
    }
}

FString ALightWarriorHUD::FormatTime(float Seconds) const
{
    const int32 Total = FMath::Max(0, FMath::CeilToInt(Seconds));
    return FString::Printf(TEXT("%02d:%02d"), Total / 60, Total % 60);
}

void ALightWarriorHUD::DrawObjectiveLocator(float ViewW, const ALightWarriorGameMode* Mode, const ALightWarriorCharacter* Character) const
{
    FVector Target = FVector::ZeroVector;
    FString Label;
    float Best = TNumericLimits<float>::Max();
    if (!Mode->IsTempleUnlocked())
    {
        for (const auto& WeakWell : Wells)
        {
            const ALightWell* Well = WeakWell.Get();
            if (!Well || Well->IsPurified()) continue;
            const float Distance = FVector::DistSquared2D(Character->GetActorLocation(), Well->GetActorLocation());
            if (Distance < Best) { Best = Distance; Target = Well->GetActorLocation(); Label = Well->GetSectorName(); }
        }
    }
    else if (!Mode->IsFinalWaveStarted())
    {
        for (const auto& WeakTemple : Temples)
            if (const auto* Temple = WeakTemple.Get(); Temple && !Temple->IsActivated())
            { Target = Temple->GetActorLocation(); Label = TEXT("TEMPLE"); break; }
    }
    // No misleading forecourt arrow once combat is the objective.
    if (Label.IsEmpty()) return;
    FVector CameraLocation;
    FRotator CameraRotation;
    GetOwningPlayerController()->GetPlayerViewPoint(CameraLocation, CameraRotation);
    const FVector Offset = Target - Character->GetActorLocation();
    const FVector2D Bearing = LightWarriorCombat::CameraRelativeBearing(CameraRotation.Yaw, Offset);
    const FString Arrow = Bearing.Y < -0.38f ? TEXT("v") :
        FMath::Abs(Bearing.X) > 0.42f ? (Bearing.X > 0 ? TEXT(">") : TEXT("<")) : TEXT("^");
    const float X = ViewW * 0.5f - 115;
    DrawPanel(X, 24, 230, 48, FLinearColor(0.018f, 0.028f, 0.039f, 0.82f));
    DrawShadowText(Arrow, X + 14, 33, FLinearColor(1, 0.79f, 0.32f), 1.7f);
    DrawShadowText(Label, X + 44, 34, FLinearColor(0.93f, 0.95f, 0.91f), 1.0f);
    DrawShadowText(FString::Printf(TEXT("%.0fm"), Offset.Size2D() / 100.0f), X + 176, 34, FLinearColor(1, 0.79f, 0.32f), 1.0f);
    if (!LoggedLocatorTargets.Contains(Label))
    {
        LoggedLocatorTargets.Add(Label);
        UE_LOG(LogTemp, Display, TEXT("LW_HUD_OBJECTIVE_LOCATOR target=%s distance=%.1f bearing=%s camera_relative=1"), *Label, Offset.Size2D() / 100.0f, *Arrow);
    }
}

void ALightWarriorHUD::DrawPanel(float X, float Y, float Width, float Height, const FLinearColor& Color) const
{
    FCanvasTileItem Item(FVector2D(X, Y) * UIScale, FVector2D(Width, Height) * UIScale, Color);
    Item.BlendMode = SE_BLEND_Translucent;
    Canvas->DrawItem(Item);
}

void ALightWarriorHUD::DrawMeter(float X, float Y, float Width, float Height, float Percent, const FLinearColor& Color) const
{
    DrawPanel(X, Y, Width, Height, FLinearColor(0.09f, 0.14f, 0.17f, 0.95f));
    DrawPanel(X, Y, Width * FMath::Clamp(Percent, 0.0f, 1.0f), Height, Color);
}

void ALightWarriorHUD::DrawShadowText(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale) const
{
    UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;
    if (!Font) return;
    FCanvasTextItem Item(FVector2D(X, Y) * UIScale, FText::FromString(Text), Font, Color);
    Item.Scale = FVector2D(Scale * UIScale);
    Item.EnableShadow(FLinearColor(0, 0, 0, 0.85f), FVector2D(UIScale));
    Canvas->DrawItem(Item);
}
