#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HealingPickup.generated.h"

class ALightWarriorCharacter;
class UStaticMeshComponent;
class USphereComponent;
class UTextRenderComponent;

UCLASS()
class LIGHTWARRIOR_API AHealingPickup : public AActor
{
    GENERATED_BODY()
public:
    AHealingPickup();
    virtual void Tick(float DeltaSeconds) override;
    void SetTier(int32 Value);
    bool TryCollect(ALightWarriorCharacter* Hero);
    bool IsCollected() const { return bCollected; }
    float GetHealingAmount() const;
protected:
    virtual void BeginPlay() override;
    UPROPERTY(VisibleAnywhere) TObjectPtr<USphereComponent> PickupSphere;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Crystal;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UTextRenderComponent> Label;
    UPROPERTY(EditAnywhere, Category="Healing", meta=(ClampMin="0", ClampMax="2")) int32 Tier = 0;
private:
    void RefreshVisuals();
    bool bCollected = false;
};
