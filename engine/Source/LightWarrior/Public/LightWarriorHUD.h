#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "LightWarriorHUD.generated.h"

UCLASS()
class LIGHTWARRIOR_API ALightWarriorHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
private:
    void RefreshObjectives();
    FString FormatTime(float Seconds) const;
    void DrawObjectiveLocator(float ViewW, const class ALightWarriorGameMode* Mode, const class ALightWarriorCharacter* Character) const;
    void DrawPanel(float X, float Y, float Width, float Height, const FLinearColor& Color) const;
    void DrawMeter(float X, float Y, float Width, float Height, float Percent, const FLinearColor& Color) const;
    void DrawShadowText(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale = 1.0f) const;
    TArray<TWeakObjectPtr<class ALightWell>> Wells;
    TArray<TWeakObjectPtr<class AThunderHammerTemple>> Temples;
    float NextObjectiveRefresh = -1.0f;
    float UIScale = 1.0f;
    mutable TSet<FString> LoggedLocatorTargets;
};
