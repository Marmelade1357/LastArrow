#pragma once

#include "CoreMinimal.h"

/** Reine Formen der Tor-Effekte (Architektur 7.10): Schadensstufen, Treffer-Wackeln, Sturz, Lebensleiste. */
namespace LAGateFx
{
	/** 0 = heil, 1 = angeknackst (unter 75 %), 2 = stark beschädigt (unter 50 %), 3 = kurz vor dem Bruch (unter 25 %). */
	inline int32 DamageStage(float HealthPercent)
	{
		const float Percent = FMath::Clamp(HealthPercent, 0.f, 1.f);
		if (Percent > 0.75f)
		{
			return 0;
		}
		if (Percent > 0.5f)
		{
			return 1;
		}
		if (Percent > 0.25f)
		{
			return 2;
		}
		return 3;
	}

	constexpr float HitShakeDuration = 0.18f;
	constexpr float HitShakeStrength = 6.f;

	/** Seitliches Zucken des Tors bei einem Treffer, klingt in HitShakeDuration ab. */
	inline float HitShakeOffset(float Age)
	{
		if (Age < 0.f || Age >= HitShakeDuration)
		{
			return 0.f;
		}
		const float T = Age / HitShakeDuration;
		return HitShakeStrength * (1.f - T) * FMath::Sin(T * 40.f);
	}

	constexpr float CollapseDuration = 0.9f;

	/** Winkel des fallenden Tors: beschleunigt bis zum Aufschlag (80 % der Zeit), federt dann kurz zurück und liegt bei 90. */
	inline float CollapseAngleDegrees(float Age)
	{
		if (Age <= 0.f)
		{
			return 0.f;
		}
		if (Age >= CollapseDuration)
		{
			return 90.f;
		}
		const float T = Age / CollapseDuration;
		if (T < 0.8f)
		{
			const float Fall = T / 0.8f;
			return 90.f * Fall * Fall;
		}
		return 90.f - 6.f * FMath::Sin(UE_PI * (T - 0.8f) / 0.2f);
	}

	/**
	 * Transform des Tor-Meshes (Mitte im Ursprung, 500 hoch): Das Tor kippt nach innen (-X) um seine Unterkante.
	 * Der Angelpunkt liegt in der Mitte der Unterkante, die Verschiebung hält ihn an Ort und Stelle.
	 */
	inline FTransform CollapseTransform(float Age, double HalfHeight = 250.0)
	{
		const FVector Pivot(0.0, 0.0, -HalfHeight);
		const FQuat Rotation(FVector::YAxisVector, -FMath::DegreesToRadians(static_cast<double>(CollapseAngleDegrees(Age))));
		return FTransform(Rotation, Pivot - Rotation.RotateVector(Pivot));
	}

	/** Grün bei voller Leiste, Gelb in der Mitte, Rot bei fast leer. */
	inline FLinearColor BarColor(float Percent)
	{
		const float P = FMath::Clamp(Percent, 0.f, 1.f);
		const FLinearColor Green(0.3f, 1.f, 0.3f, 1.f);
		const FLinearColor Yellow(1.f, 0.85f, 0.2f, 1.f);
		const FLinearColor Red(1.f, 0.2f, 0.1f, 1.f);
		return P > 0.5f ? FMath::Lerp(Yellow, Green, (P - 0.5f) * 2.f) : FMath::Lerp(Red, Yellow, P * 2.f);
	}
}
