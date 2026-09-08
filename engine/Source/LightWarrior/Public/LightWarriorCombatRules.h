#pragma once

#include "CoreMinimal.h"

// Shared by live combat and native regression tests. Distances are centimetres.
namespace LightWarriorCombat
{
    inline bool DodgeEvadesEnemyHit(float Remaining, float Duration)
    {
        return Remaining > FMath::Max(0.0f, Duration - 0.16f);
    }

    inline float QuickstepSpeed(float Remaining, float Duration, float InitialSpeed)
    {
        const float Progress = FMath::Clamp(1.0f - Remaining / FMath::Max(0.001f, Duration), 0.0f, 1.0f);
        return FMath::Lerp(InitialSpeed, 1000.0f, Progress);
    }

    inline float PursuitAcceptance(float AttackRange, float EnemyRadius, float HeroRadius)
    {
        // Path following may include capsule radii in its reach test. Stop INSIDE
        // the combat range, never in an unreachable ring outside it.
        return FMath::Max(5.0f, AttackRange - EnemyRadius - HeroRadius - 25.0f);
    }

    inline bool WindupExpired(bool bWindingUp, float Remaining)
    {
        // Range decides hit/miss at resolution, not whether the attack ever ends.
        return bWindingUp && Remaining <= 0.0f;
    }

    inline bool InAttackDisc(const FVector& Origin, const FVector& Target, float Radius, float TargetRadius)
    {
        return FVector::DistSquared2D(Origin, Target) <= FMath::Square(Radius + TargetRadius)
            && FMath::Abs(Origin.Z - Target.Z) < 160.0f;
    }

    struct FStrikeRhythm
    {
        float Recovery = 0.0f;
        float Windup = 0.0f;
        float Buffer = 0.0f;
        bool bPendingHit = false;

        void Begin(float WindupSeconds, float RecoverySeconds)
        {
            Windup = WindupSeconds;
            Recovery = RecoverySeconds;
            Buffer = 0.0f;
            bPendingHit = true;
        }

        bool Advance(float DeltaSeconds)
        {
            Recovery = FMath::Max(0.0f, Recovery - DeltaSeconds);
            Windup = FMath::Max(0.0f, Windup - DeltaSeconds);
            Buffer = FMath::Max(0.0f, Buffer - DeltaSeconds);
            if (bPendingHit && Windup <= 0.0f)
            {
                bPendingHit = false;
                return true;
            }
            return false;
        }

        void CancelForDodge()
        {
            bPendingHit = false;
            Buffer = 0.0f;
            Recovery = FMath::Max(Recovery, 0.16f);
        }
    };
}
