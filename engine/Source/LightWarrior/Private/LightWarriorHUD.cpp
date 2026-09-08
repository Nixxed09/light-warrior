#include "LightWarriorHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "LightWarriorCharacter.h"
#include "LightWarriorGameMode.h"
#include "LightWarriorProgressionComponent.h"
#include "LightWell.h"
#include "ThunderHammerTemple.h"

void ALightWarriorHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas) return;
    const ALightWarriorCharacter* Character = Cast<ALightWarriorCharacter>(GetOwningPawn());
    const ALightWarriorGameMode* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<ALightWarriorGameMode>() : nullptr;
    const ELightWarriorRunState State = GameMode ? GameMode->GetRunState() : ELightWarriorRunState::Waiting;
    const float W = Canvas->ClipX;
    const float H = Canvas->ClipY;
    const FLinearColor Panel(0.012f, 0.018f, 0.030f, 0.65f);
    const FLinearColor Gold(0.96f, 0.78f, 0.36f);
    DrawScreenWash(GameMode, Character);

    // Keep the combat centre clear. Only immediate survival information lives here.
    DrawPanel(20.0f, 20.0f, 310.0f, 100.0f, Panel);
    DrawBar(TEXT("HEALTH"), 34.0f, 38.0f, 180.0f, 12.0f,
        Character ? Character->GetHealthPercent() : 0.0f, FLinearColor(0.22f, 0.82f, 0.68f));
    const FString Power = Character && Character->HasThunderHammer()
        ? FString::Printf(TEXT("THUNDER HAMMER  %.0fs"), Character->GetThunderHammerRemaining())
        : TEXT("LIGHT STRIKE");
    DrawShadowText(Power, 34.0f, 66.0f, Gold, 0.82f);
    if (Character && Character->GetProgressionComponent())
    {
        const auto* Resources = Character->GetProgressionComponent();
        DrawShadowText(FString::Printf(TEXT("LIGHT %.0f    SHARDS %.0f"),
            Resources->GetResource(ELightWarriorResource::Light), Resources->GetResource(ELightWarriorResource::ResonanceShards)),
            34.0f, 94.0f, FLinearColor(0.76f, 0.84f, 0.88f), 0.70f);
    }

    const float ObjectiveWidth = FMath::Min(400.0f, W * 0.43f);
    const float X = W - ObjectiveWidth - 20.0f;
    DrawPanel(X, 20.0f, ObjectiveWidth, 78.0f, Panel);
    DrawShadowText(BuildObjectiveLine(GameMode), X + 16.0f, 34.0f, FLinearColor::White, 0.88f);
    const FString Progress = FString::Printf(TEXT("WELLS %d / %d     %s"),
        GameMode ? GameMode->GetPurifiedLightWells() : 0,
        GameMode ? GameMode->GetRequiredLightWells() : 3,
        *FormatTime(GameMode ? GameMode->GetRemainingRunSeconds() : 0.0f));
    DrawShadowText(Progress, X + 16.0f, 65.0f, Gold, 0.78f);

    DrawObjectiveLocator(W, GameMode, Character);
    if (Character && State == ELightWarriorRunState::Running)
    {
        DrawBar(TEXT("DASH"), 34.0f, 136.0f, 130.0f, 6.0f, Character->GetDashReady01(), FLinearColor(0.45f, 0.90f, 1.0f));
        if (Character->HasDodgeCounter())
            DrawShadowText(TEXT("PERFECT DODGE - STRIKE TO COUNTER"), W * 0.5f - 165.0f, H - 153.0f, Gold, 0.88f);
    }
    // Show purification feedback only while it is relevant, not an empty permanent meter.
    bool bPurifying = false;
    for (TActorIterator<ALightWell> It(GetWorld()); It; ++It) bPurifying |= It->IsBeingPurified();
    if (bPurifying)
    {
        DrawPanel(W * 0.5f - 170.0f, H - 116.0f, 340.0f, 48.0f, Panel);
        DrawBar(TEXT("RESTORING"), W * 0.5f - 156.0f, H - 96.0f, 205.0f, 12.0f,
            GetBestLightWellProgress(), FLinearColor(0.47f, 0.83f, 1.0f));
    }
    if (State != ELightWarriorRunState::Running)
        DrawShadowText(FormatRunState(GameMode), W * 0.5f - 100.0f, H * 0.32f, Gold, 1.1f);
    DrawShadowText(TEXT("WASD Move    Mouse Look    LMB / Space Strike    Shift Dash    Esc Pause"),
        28.0f, H - 34.0f, FLinearColor(0.76f, 0.84f, 0.88f), 0.74f);
    DrawCenterReticle();
}

FString ALightWarriorHUD::FormatRunState(const ALightWarriorGameMode* GameMode) const
{
    if (!GameMode)
    {
        return TEXT("RUN STATE UNKNOWN");
    }

    switch (GameMode->GetRunState())
    {
    case ELightWarriorRunState::Waiting:
        return TEXT("AWAITING IGNITION");
    case ELightWarriorRunState::Running:
        if (GameMode->IsFinalWaveStarted())
        {
            return TEXT("THUNDER FIELD ACTIVE");
        }
        return TEXT("NODE RESTORATION ACTIVE");
    case ELightWarriorRunState::Victory:
        return TEXT("NODE RESTORED");
    case ELightWarriorRunState::Failure:
        return TEXT("FIELD COLLAPSED");
    default:
        return TEXT("NODE STATE UNKNOWN");
    }
}

FString ALightWarriorHUD::FormatTime(float Seconds) const
{
    const int32 TotalSeconds = FMath::Max(0, FMath::RoundToInt(Seconds));
    return FString::Printf(TEXT("%02d:%02d"), TotalSeconds / 60, TotalSeconds % 60);
}

FString ALightWarriorHUD::BuildObjectiveLine(const ALightWarriorGameMode* GameMode) const
{
    if (!GameMode)
    {
        return TEXT("Reclaim the node");
    }

    switch (GameMode->GetRunState())
    {
    case ELightWarriorRunState::Victory:
        return TEXT("First Temple Run complete");
    case ELightWarriorRunState::Failure:
        return TEXT("Rise and reclaim the field");
    default:
        if (GameMode->IsFinalWaveStarted())
        {
            return FString::Printf(TEXT("Survive final wave: %d shadows active"), GameMode->GetActiveFinalWaveEnemies());
        }
        if (GameMode->IsTempleUnlocked())
        {
            return TEXT("Temple route awake: claim the Thunder Hammer");
        }
        return FString::Printf(TEXT("Purify light wells: %d / %d"), GameMode->GetPurifiedLightWells(), GameMode->GetRequiredLightWells());
    }
}

FString ALightWarriorHUD::BuildPhaseLabel(const ALightWarriorGameMode* GameMode) const
{
    if (!GameMode)
    {
        return TEXT("SIGNAL LOST");
    }

    switch (GameMode->GetRunState())
    {
    case ELightWarriorRunState::Victory:
        return TEXT("FIELD HELD");
    case ELightWarriorRunState::Failure:
        return TEXT("FIELD COLLAPSE");
    default:
        if (GameMode->IsFinalWaveStarted())
        {
            return TEXT("FINAL PRESSURE");
        }
        if (GameMode->IsTempleUnlocked())
        {
            return TEXT("TEMPLE ROUTE");
        }
        return TEXT("RESTORE WELLS");
    }
}

FString ALightWarriorHUD::BuildPhaseCallout(const ALightWarriorGameMode* GameMode, const ALightWarriorCharacter* Character) const
{
    if (!GameMode)
    {
        return TEXT("Recenter on the sacred field.");
    }

    switch (GameMode->GetRunState())
    {
    case ELightWarriorRunState::Victory:
        return TEXT("Clear. The node is awake.");
    case ELightWarriorRunState::Failure:
        return TEXT("Recover. The next run starts clean.");
    default:
        if (GameMode->IsFinalWaveStarted())
        {
            if (Character && Character->HasThunderHammer())
            {
                return FString::Printf(TEXT("Hammer live %.0fs. Break shadows."), Character->GetThunderHammerRemaining());
            }
            return TEXT("Hold the forecourt. Watch the tells.");
        }
        if (GameMode->IsTempleUnlocked())
        {
            return TEXT("Follow gold seams. Spend shards at the hammer.");
        }
        return FString::Printf(TEXT("%d wells left. Stand inside the blue field."), FMath::Max(0, GameMode->GetRequiredLightWells() - GameMode->GetPurifiedLightWells()));
    }
}

float ALightWarriorHUD::GetBestLightWellProgress() const
{
    float BestWellProgress = 0.0f;
    for (TActorIterator<ALightWell> It(GetWorld()); It; ++It)
    {
        if (!It->IsPurified())
        {
            BestWellProgress = FMath::Max(BestWellProgress, It->GetPurification01());
        }
    }

    return BestWellProgress;
}

bool ALightWarriorHUD::FindNextObjectiveTarget(const ALightWarriorGameMode* GameMode, const ALightWarriorCharacter* Character, FVector& OutLocation, FString& OutLabel, FLinearColor& OutColor) const
{
    if (!GameMode || !Character || GameMode->GetRunState() != ELightWarriorRunState::Running || !GetWorld())
    {
        return false;
    }

    if (GameMode->IsFinalWaveStarted())
    {
        for (TActorIterator<AThunderHammerTemple> It(GetWorld()); It; ++It)
        {
            OutLocation = It->GetActorLocation() + FVector(0.0f, -660.0f, 0.0f);
            OutLabel = TEXT("FORECOURT");
            OutColor = FLinearColor(0.94f, 0.26f, 1.0f);
            return true;
        }
    }

    if (GameMode->IsTempleUnlocked())
    {
        for (TActorIterator<AThunderHammerTemple> It(GetWorld()); It; ++It)
        {
            if (!It->IsActivated())
            {
                OutLocation = It->GetActorLocation();
                OutLabel = TEXT("TEMPLE");
                OutColor = FLinearColor(1.0f, 0.78f, 0.24f);
                return true;
            }
        }
    }

    ALightWell* BestWell = nullptr;
    float BestDistanceSq = TNumericLimits<float>::Max();
    const FVector CharacterLocation = Character->GetActorLocation();
    for (TActorIterator<ALightWell> It(GetWorld()); It; ++It)
    {
        if (It->IsPurified())
        {
            continue;
        }

        const float DistanceSq = FVector::DistSquared2D(CharacterLocation, It->GetActorLocation());
        if (DistanceSq < BestDistanceSq)
        {
            BestDistanceSq = DistanceSq;
            BestWell = *It;
        }
    }

    if (BestWell)
    {
        OutLocation = BestWell->GetActorLocation();
        OutLabel = TEXT("WELL");
        OutColor = BestWell->IsBeingPurified() ? FLinearColor(1.0f, 0.86f, 0.24f) : FLinearColor(0.48f, 0.84f, 1.0f);
        return true;
    }

    return false;
}

void ALightWarriorHUD::DrawScreenWash(const ALightWarriorGameMode* GameMode, const ALightWarriorCharacter* Character) const
{
    const ELightWarriorRunState RunState = GameMode ? GameMode->GetRunState() : ELightWarriorRunState::Waiting;

    if (RunState == ELightWarriorRunState::Victory)
    {
        DrawPanel(0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY, FLinearColor(0.80f, 0.68f, 0.18f, 0.055f));
    }
    else if (RunState == ELightWarriorRunState::Failure)
    {
        DrawPanel(0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY, FLinearColor(0.48f, 0.02f, 0.08f, 0.13f));
    }
    else if (Character)
    {
        const float HealthPercent = FMath::Clamp(Character->GetHealthPercent(), 0.0f, 1.0f);
        if (HealthPercent < 0.42f)
        {
            const float Danger = 1.0f - HealthPercent / 0.42f;
            DrawPanel(0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY, FLinearColor(0.66f, 0.02f, 0.07f, 0.045f + Danger * 0.10f));
        }
    }
}

void ALightWarriorHUD::DrawPhaseBanner(float ViewW, const ALightWarriorGameMode* GameMode, const ALightWarriorCharacter* Character) const
{
    const float BannerWidth = FMath::Clamp(ViewW * 0.24f, 300.0f, 390.0f);
    const float BannerX = FMath::Clamp(ViewW * 0.5f - BannerWidth * 0.5f, 410.0f, ViewW - BannerWidth - 410.0f);
    const ELightWarriorRunState RunState = GameMode ? GameMode->GetRunState() : ELightWarriorRunState::Waiting;
    FLinearColor AccentColor(0.54f, 0.92f, 1.0f);
    if (RunState == ELightWarriorRunState::Victory)
    {
        AccentColor = FLinearColor(1.0f, 0.82f, 0.22f);
    }
    else if (RunState == ELightWarriorRunState::Failure)
    {
        AccentColor = FLinearColor(0.95f, 0.12f, 0.20f);
    }
    else if (GameMode && GameMode->IsFinalWaveStarted())
    {
        AccentColor = FLinearColor(0.94f, 0.26f, 1.0f);
    }
    else if (GameMode && GameMode->IsTempleUnlocked())
    {
        AccentColor = FLinearColor(1.0f, 0.78f, 0.24f);
    }

    DrawPanel(BannerX, 24.0f, BannerWidth, 62.0f, FLinearColor(0.010f, 0.016f, 0.028f, 0.56f));
    DrawPanel(BannerX, 82.0f, BannerWidth, 4.0f, AccentColor);
    DrawShadowText(BuildPhaseLabel(GameMode), BannerX + 18.0f, 38.0f, AccentColor, 0.78f);
    DrawShadowText(BuildPhaseCallout(GameMode, Character), BannerX + 18.0f, 60.0f, FLinearColor(0.86f, 0.94f, 0.98f), 0.66f);
}

void ALightWarriorHUD::DrawObjectiveLocator(float ViewW, const ALightWarriorGameMode* GameMode, const ALightWarriorCharacter* Character) const
{
    FVector TargetLocation = FVector::ZeroVector;
    FString TargetLabel;
    FLinearColor AccentColor;
    if (!FindNextObjectiveTarget(GameMode, Character, TargetLocation, TargetLabel, AccentColor))
    {
        return;
    }

    const FVector ToTarget = TargetLocation - Character->GetActorLocation();
    const float DistanceMeters = FMath::Max(0.0f, ToTarget.Size2D() / 100.0f);
    const FVector Forward = Character->GetActorForwardVector().GetSafeNormal2D();
    const FVector Right = Character->GetActorRightVector().GetSafeNormal2D();
    const FVector Direction = FVector(ToTarget.X, ToTarget.Y, 0.0f).GetSafeNormal();
    const float ForwardDot = FVector::DotProduct(Forward, Direction);
    const float RightDot = FVector::DotProduct(Right, Direction);

    FString Bearing = TEXT("^");
    if (ForwardDot < -0.38f)
    {
        Bearing = TEXT("v");
    }
    else if (FMath::Abs(RightDot) > 0.42f)
    {
        Bearing = RightDot > 0.0f ? TEXT(">") : TEXT("<");
    }

    const float Width = 254.0f;
    const float Height = 30.0f;
    const float X = FMath::Max(20.0f, ViewW * 0.5f - Width * 0.5f);
    const float Y = 98.0f;
    DrawPanel(X, Y, Width, Height, FLinearColor(0.010f, 0.016f, 0.028f, 0.58f));
    DrawPanel(X, Y + Height - 3.0f, Width, 3.0f, AccentColor);
    DrawShadowText(Bearing, X + 14.0f, Y + 6.0f, AccentColor, 0.88f);
    DrawShadowText(FString::Printf(TEXT("NEXT %s"), *TargetLabel), X + 44.0f, Y + 7.0f, FLinearColor(0.92f, 0.98f, 1.0f), 0.70f);
    DrawShadowText(FString::Printf(TEXT("%.0fm"), DistanceMeters), X + Width - 56.0f, Y + 7.0f, FLinearColor(0.92f, 0.98f, 1.0f), 0.70f);

    if (!LoggedLocatorTargets.Contains(TargetLabel))
    {
        LoggedLocatorTargets.Add(TargetLabel);
        UE_LOG(LogTemp, Display, TEXT("LW_HUD_OBJECTIVE_LOCATOR target=%s distance=%.1f bearing=%s"), *TargetLabel, DistanceMeters, *Bearing);
    }
}

void ALightWarriorHUD::DrawControlStrip(float X, float Y) const
{
    float CursorX = X;
    DrawKeyPrompt(TEXT("WASD"), TEXT("Move"), CursorX, Y, 58.0f);
    DrawKeyPrompt(TEXT("Mouse"), TEXT("Look"), CursorX, Y, 68.0f);
    DrawKeyPrompt(TEXT("Shift"), TEXT("Dash"), CursorX, Y, 58.0f);
    DrawKeyPrompt(TEXT("Space"), TEXT("Strike"), CursorX, Y, 68.0f);
    DrawKeyPrompt(TEXT("LMB"), TEXT("Strike"), CursorX, Y, 50.0f);
}

void ALightWarriorHUD::DrawKeyPrompt(const FString& Key, const FString& Label, float& X, float Y, float KeyWidth) const
{
    DrawPanel(X, Y, KeyWidth, 20.0f, FLinearColor(0.060f, 0.082f, 0.110f, 0.92f));
    DrawPanel(X, Y + 17.0f, KeyWidth, 3.0f, FLinearColor(0.48f, 0.84f, 1.0f, 0.82f));
    DrawShadowText(Key, X + 7.0f, Y + 4.0f, FLinearColor(0.94f, 0.98f, 1.0f), 0.58f);
    DrawShadowText(Label, X + KeyWidth + 8.0f, Y + 5.0f, FLinearColor(0.70f, 0.80f, 0.86f), 0.58f);
    X += KeyWidth + FMath::Max(46.0f, Label.Len() * 7.0f + 26.0f);
}

void ALightWarriorHUD::DrawPanel(float X, float Y, float Width, float Height, const FLinearColor& Color) const
{
    FCanvasTileItem Panel(FVector2D(X, Y), FVector2D(Width, Height), Color);
    Panel.BlendMode = SE_BLEND_Translucent;
    Canvas->DrawItem(Panel);
}

void ALightWarriorHUD::DrawBar(const FString& Label, float X, float Y, float Width, float Height, float Percent, const FLinearColor& FillColor) const
{
    DrawShadowText(Label, X, Y - 3.0f, FLinearColor(0.76f, 0.84f, 0.88f), 0.74f);

    FCanvasTileItem Backdrop(FVector2D(X + 92.0f, Y), FVector2D(Width, Height), FLinearColor(0.03f, 0.045f, 0.070f, 0.88f));
    Backdrop.BlendMode = SE_BLEND_Translucent;
    Canvas->DrawItem(Backdrop);

    FCanvasTileItem Fill(FVector2D(X + 92.0f, Y), FVector2D(Width * FMath::Clamp(Percent, 0.0f, 1.0f), Height), FillColor);
    Fill.BlendMode = SE_BLEND_Translucent;
    Canvas->DrawItem(Fill);
}

void ALightWarriorHUD::DrawValuePill(const FString& Label, const FString& Value, float X, float Y, float Width, const FLinearColor& AccentColor) const
{
    DrawPanel(X, Y, Width, 24.0f, FLinearColor(0.026f, 0.036f, 0.054f, 0.86f));
    DrawPanel(X, Y + 21.0f, Width, 3.0f, AccentColor);
    DrawShadowText(Label, X + 8.0f, Y + 5.0f, FLinearColor(0.68f, 0.76f, 0.80f), 0.64f);
    DrawShadowText(Value, X + Width - 44.0f, Y + 4.0f, FLinearColor(0.95f, 0.98f, 1.0f), 0.72f);
}

void ALightWarriorHUD::DrawCenterReticle() const
{
    const float CenterX = Canvas->ClipX * 0.5f;
    const float CenterY = Canvas->ClipY * 0.5f;
    const FLinearColor ReticleColor(0.90f, 0.98f, 1.0f, 0.56f);

    DrawPanel(CenterX - 14.0f, CenterY - 1.0f, 9.0f, 2.0f, ReticleColor);
    DrawPanel(CenterX + 5.0f, CenterY - 1.0f, 9.0f, 2.0f, ReticleColor);
    DrawPanel(CenterX - 1.0f, CenterY - 14.0f, 2.0f, 9.0f, ReticleColor);
    DrawPanel(CenterX - 1.0f, CenterY + 5.0f, 2.0f, 9.0f, ReticleColor);
}

void ALightWarriorHUD::DrawShadowText(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale) const
{
    UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;
    if (!Font)
    {
        return;
    }

    FCanvasTextItem Shadow(FVector2D(X + 1.0f, Y + 1.0f), FText::FromString(Text), Font, FLinearColor(0.0f, 0.0f, 0.0f, 0.78f));
    Shadow.Scale = FVector2D(Scale, Scale);
    Canvas->DrawItem(Shadow);

    FCanvasTextItem Foreground(FVector2D(X, Y), FText::FromString(Text), Font, Color);
    Foreground.Scale = FVector2D(Scale, Scale);
    Canvas->DrawItem(Foreground);
}
