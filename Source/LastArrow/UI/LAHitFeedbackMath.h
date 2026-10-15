#pragma once

#include "CoreMinimal.h"
#include "Combat/LADamageTypes.h"

/** Reine Formen der Treffer-Rückmeldung (Treffermarker, Schadenszahlen, Pop, Kamera-Ruck), ohne Spielwelt testbar. */
namespace LAHitFeedback
{
	struct FMarkerStyle
	{
		FLinearColor Color = FLinearColor::White;
		/** Faktor auf die Grundgröße des Markers. */
		float Size = 1.f;
	};

	/** Abschuss schlägt Kopftreffer schlägt normalen Treffer. */
	inline FMarkerStyle MarkerStyle(const FLAHitInfo& Hit)
	{
		if (Hit.bKilled)
		{
			return { FLinearColor(1.f, 0.15f, 0.1f, 1.f), 1.5f };
		}
		if (Hit.bWeakSpot)
		{
			return { FLinearColor(1.f, 0.85f, 0.15f, 1.f), 1.25f };
		}
		return { FLinearColor(1.f, 1.f, 1.f, 0.95f), 1.f };
	}

	/** 1 am Anfang, 0 am Ende der Dauer. */
	inline float FadeAlpha(float Age, float Duration)
	{
		return Duration > 0.f ? FMath::Clamp(1.f - Age / Duration, 0.f, 1.f) : 0.f;
	}

	constexpr float NumberLifetime = 0.9f;

	/** Schadenszahlen steigen erst schnell, dann langsamer (Ease-out) bis 70 Pixel. */
	inline float NumberRisePixels(float Age)
	{
		const float T = FMath::Clamp(Age / NumberLifetime, 0.f, 1.f);
		return 70.f * (1.f - (1.f - T) * (1.f - T));
	}

	/** Die ersten 60 % voll sichtbar, danach blenden sie aus. */
	inline float NumberAlpha(float Age)
	{
		const float T = FMath::Clamp(Age / NumberLifetime, 0.f, 1.f);
		return T < 0.6f ? 1.f : FMath::Clamp(1.f - (T - 0.6f) / 0.4f, 0.f, 1.f);
	}

	inline float NumberScale(const FLAHitInfo& Hit)
	{
		return Hit.bKilled ? 1.8f : (Hit.bWeakSpot ? 1.5f : 1.1f);
	}

	/** Treffer-Pop der Ente: kurz breiter und gestaucht, dann zurück auf 1. */
	inline FVector PopScale(float Age, float Duration, float Strength)
	{
		if (Age < 0.f || Age >= Duration || Duration <= 0.f)
		{
			return FVector::OneVector;
		}
		const double Envelope = FMath::Sin(UE_PI * (Age / Duration));
		return FVector(1.0 + 0.3 * Strength * Envelope, 1.0 + 0.3 * Strength * Envelope, 1.0 - 0.25 * Strength * Envelope);
	}

	/** Todes-Schrumpfen: von 1 auf 0, zuerst langsam, am Ende schnell. */
	inline float ShrinkScale(float Age, float Duration)
	{
		const float T = Duration > 0.f ? FMath::Clamp(Age / Duration, 0.f, 1.f) : 1.f;
		return 1.f - T * T;
	}

	struct FKick
	{
		float PitchDegrees = 0.f;
		float FovDegrees = 0.f;
	};

	/** Kamera-Ruck beim Schuss: Schnellschuss ruckt schon, voller Zug am stärksten. */
	inline FKick KickFor(float Charge)
	{
		const float C = FMath::Clamp(Charge, 0.f, 1.f);
		return { FMath::Lerp(1.0f, 3.2f, C), FMath::Lerp(1.5f, 5.5f, C) };
	}
}
