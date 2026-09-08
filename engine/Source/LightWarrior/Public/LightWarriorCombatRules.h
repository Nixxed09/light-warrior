#pragma once

#include "CoreMinimal.h"

// Shared by live combat and native regression tests. Distances are centimetres.
namespace LightWarriorCombat
{
    inline bool SanctuaryCleared(int32 LivingDefenders, bool bBossSpawned)
    {
        return bBossSpawned && LivingDefenders == 0;
    }
    inline float SovereignDamageMultiplier(bool bWindingUp, bool bRecovering)
    {
        return bWindingUp ? 0.65f : bRecovering ? 1.25f : 1.0f;
    }
    inline FVector2D CameraRelativeBearing(float CameraYaw, const FVector& Offset)
    {
        const FRotator Yaw(0.0f, CameraYaw, 0.0f);
        const FVector Direction = Offset.GetSafeNormal2D();
        return FVector2D(FVector::DotProduct(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), Direction),
            FVector::DotProduct(Yaw.Vector(), Direction));
    }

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
        bool CanStart(bool bHeld, bool bDashing) const
        {
            return Recovery <= 0.0f && !bDashing && (bHeld || Buffer > 0.0f);
        }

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
