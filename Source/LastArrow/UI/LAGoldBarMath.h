#pragma once

#include "CoreMinimal.h"

/** Reine Formen der Goldanzeige oben in der Mitte (Architektur 7.5), ohne Spielwelt testbar. */
namespace LAGoldBar
{
	/** Gold, unter 30 % orange, unter 10 % rot. */
	inline FLinearColor BarColor(float Ratio)
	{
		if (Ratio >= 0.3f)
		{
			return FLinearColor(1.f, 0.8f, 0.2f, 1.f);
		}
		if (Ratio >= 0.1f)
		{
			return FLinearColor(1.f, 0.5f, 0.1f, 1.f);
		}
		return FLinearColor(1.f, 0.15f, 0.1f, 1.f);
	}

	/** Herz: kräftiges Rot, bei wenig Leben dunkler und dringlicher. */
	inline FLinearColor HeartColor(float Ratio)
	{
		if (Ratio >= 0.5f)
		{
			return FLinearColor(0.85f, 0.12f, 0.2f, 1.f);
		}
		if (Ratio >= 0.25f)
		{
			return FLinearColor(0.95f, 0.3f, 0.12f, 1.f);
		}
		return FLinearColor(1.f, 0.08f, 0.08f, 1.f);
	}

	/** Nur im kritischen Bereich (unter 10 %) pulsiert die Anzeige. */
	inline float PulseAlpha(float Ratio, float Time)
	{
		if (Ratio >= 0.1f)
		{
			return 1.f;
		}
		return 0.65f + 0.35f * FMath::Sin(Time * 8.f);
	}

	/** Abklingendes Wackeln in Pixeln beim Goldverlust. */
	inline float ShakeOffset(float Age, float Duration, float Strength)
	{
		if (Age < 0.f || Age >= Duration || Duration <= 0.f)
		{
			return 0.f;
		}
		const float T = Age / Duration;
		return Strength * (1.f - T) * FMath::Sin(T * 40.f);
	}

	/** Verlust blitzt rot, Gewinn (zurückgeholte Beute) grün. */
	inline FLinearColor FlashColor(int32 Delta)
	{
		return Delta < 0 ? FLinearColor(1.f, 0.2f, 0.15f, 1.f) : FLinearColor(0.3f, 1.f, 0.4f, 1.f);
	}

	/**
	 * Die angezeigte Zahl zählt dem echten Wert hinterher: pro Sekunde mindestens 40, bei großem Abstand
	 * dreimal den Abstand, und überschreitet das Ziel nie.
	 */
	inline float SmoothCount(float Shown, float Target, float DeltaTime)
	{
		const float Distance = FMath::Abs(Target - Shown);
		const float Speed = FMath::Max(40.f, Distance * 3.f);
		return FMath::FInterpConstantTo(Shown, Target, DeltaTime, Speed);
	}
}
