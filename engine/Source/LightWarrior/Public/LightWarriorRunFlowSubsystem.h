#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "LightWarriorRunFlowSubsystem.generated.h"

// Carries run-flow intent across level reloads (retry skips the title screen,
// the UI-shell automation proof must not restage after its scripted retry).
UCLASS()
class LIGHTWARRIOR_API ULightWarriorRunFlowSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    void RequestSkipTitleOnNextLoad() { bSkipTitleOnNextLoad = true; }

    bool ConsumeSkipTitleOnNextLoad()
    {
        const bool bValue = bSkipTitleOnNextLoad;
        bSkipTitleOnNextLoad = false;
        return bValue;
    }

    void MarkUIShellRetryTriggered() { bUIShellRetryTriggered = true; }

    bool ConsumeUIShellRetryTriggered()
    {
        const bool bValue = bUIShellRetryTriggered;
        bUIShellRetryTriggered = false;
        return bValue;
    }

private:
    bool bSkipTitleOnNextLoad = false;
    bool bUIShellRetryTriggered = false;
};
