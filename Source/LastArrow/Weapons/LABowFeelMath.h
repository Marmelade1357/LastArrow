#pragma once

#include "CoreMinimal.h"
#include "Weapons/LABallisticsMath.h"

/**
 * Reine Formen des Bogen-Gefühls (Architektur 7.16): Spannungsstufen, Pfeilarten, Köcher, Vorhalt und Flugbahn für
 * die Zielhilfen, Statuseffekte. Ohne Spielwelt testbar.
 */
namespace LABowFeel
{
	// ------------------------------------------------------------------------------------------
	// Spannungsstufen
	// ------------------------------------------------------------------------------------------

	constexpr int32 StageCount = 4;

	/** 0 = Schnellschuss, 1 = halb gespannt, 2 = fast voll, 3 = voll gespannt (Volltreffer). */
	inline int32 StageOf(float Charge)
	{
		if (Charge >= 0.99f) { return 3; }
		if (Charge >= 0.6f) { return 2; }
		if (Charge >= 0.25f) { return 1; }
		return 0;
	}

	/** Tonhöhe des Rast-Klicks je Stufe (je höher die Stufe, desto heller). */
	inline float StagePitch(int32 Stage)
	{
		return 0.85f + 0.2f * FMath::Clamp(Stage, 0, StageCount - 1);
	}

	// ------------------------------------------------------------------------------------------
	// Pfeilarten
	// ------------------------------------------------------------------------------------------

	enum class EArrowKind : uint8
	{
		Normal = 0,
		Fire = 1,
		Ice = 2,
		Explosive = 3,
		Count = 4
	};

	/** Wie viele Pfeile aus dem Köcher eine Pfeilart kostet. */
	inline int32 ArrowCost(EArrowKind Kind)
	{
		switch (Kind)
		{
		case EArrowKind::Fire: return 2;
		case EArrowKind::Ice: return 2;
		case EArrowKind::Explosive: return 4;
		default: return 1;
		}
	}

	/** Faktor auf den Direktschaden. */
	inline float DirectDamageFactor(EArrowKind Kind)
	{
		switch (Kind)
		{
		case EArrowKind::Ice: return 0.8f;
		case EArrowKind::Explosive: return 0.6f;
		default: return 1.f;
		}
	}

	struct FKindEffect
	{
		float BurnDps = 0.f;
		float BurnDuration = 0.f;
		float SlowFactor = 1.f;     // Tempo-Faktor, 1 = keine Verlangsamung
		float SlowDuration = 0.f;
		float ExplosionRadius = 0.f;
		float ExplosionDamage = 0.f;
		FLinearColor Color = FLinearColor(1.f, 0.95f, 0.75f);
	};

	inline FKindEffect EffectOf(EArrowKind Kind)
	{
		FKindEffect Effect;
		switch (Kind)
		{
		case EArrowKind::Fire:
			Effect.BurnDps = 12.f; Effect.BurnDuration = 4.f; Effect.Color = FLinearColor(1.f, 0.45f, 0.08f);
			break;
		case EArrowKind::Ice:
			Effect.SlowFactor = 0.45f; Effect.SlowDuration = 3.f; Effect.Color = FLinearColor(0.35f, 0.85f, 1.f);
			break;
		case EArrowKind::Explosive:
			Effect.ExplosionRadius = 350.f; Effect.ExplosionDamage = 70.f; Effect.Color = FLinearColor(1.f, 0.2f, 0.5f);
			break;
		default:
			break;
		}
		return Effect;
	}

	/** Schaden einer Explosion in Abstand Distance: voll im Zentrum, am Rand noch 40 %. */
	inline float ExplosionFalloff(float Distance, float Radius)
	{
		if (Radius <= 0.f || Distance >= Radius)
		{
			return 0.f;
		}
		return FMath::Lerp(1.f, 0.4f, FMath::Clamp(Distance / Radius, 0.f, 1.f));
	}

	// ------------------------------------------------------------------------------------------
	// Köcher
	// ------------------------------------------------------------------------------------------

	constexpr float DefaultMaxArrows = 24.f;
	constexpr float DefaultRegenPerSecond = 2.f;
	constexpr float KillRefund = 1.f;

	inline float QuiverStep(float Count, float Max, float RegenPerSecond, float DeltaSeconds)
	{
		return FMath::Clamp(Count + RegenPerSecond * DeltaSeconds, 0.f, Max);
	}

	inline bool CanAfford(float Count, int32 Cost)
	{
		return Count + 0.001f >= float(Cost);
	}

	/** Anzahl Pfeile bis zum Abschuss eines Ziels. */
	inline int32 ArrowsToKill(float Health, float DamagePerArrow)
	{
		return DamagePerArrow > 0.f ? FMath::Max(1, FMath::CeilToInt(Health / DamagePerArrow)) : 9999;
	}

	// ------------------------------------------------------------------------------------------
	// Flugbahn und Vorhalt für die Zielhilfen
	// ------------------------------------------------------------------------------------------

	/** Punkte der Flugbahn eines Pfeils (Wurfparabel), bis zur Reichweite oder 6 Sekunden. */
	inline TArray<FVector> SimulateArc(const FVector& Origin, const FVector& Dir, float Speed, float GravityScale, float MaxDistance, float Step = 0.05f)
	{
		TArray<FVector> Points;
		Points.Add(Origin);
		for (float Time = Step; Time <= 6.f; Time += Step)
		{
			const FVector Point = Origin + Dir * Speed * Time + FVector(0.f, 0.f, -0.5f * LABallistics::Gravity * GravityScale * Time * Time);
			Points.Add(Point);
			if (FVector::Dist(Origin, Point) > MaxDistance)
			{
				break;
			}
		}
		return Points;
	}

	struct FLead
	{
		FVector Predicted = FVector::ZeroVector;   // wo das Ziel beim Einschlag steht
		FVector AimPoint = FVector::ZeroVector;    // wohin man zielen muss (Vorhalt plus Ausgleich des Falls)
		float FlightTime = 0.f;
	};

	/** Treffpunkt eines laufenden Ziels: Flugzeit und Ziel bewegen sich gegenseitig, drei Annäherungsschritte reichen. */
	inline FLead ComputeLead(const FVector& Muzzle, float Speed, float GravityScale, const FVector& TargetPos, const FVector& TargetVelocity)
	{
		FLead Lead;
		FVector Predicted = TargetPos;
		float Time = 0.f;
		for (int32 Iteration = 0; Iteration < 4; ++Iteration)
		{
			Time = FVector::Dist(Muzzle, Predicted) / FMath::Max(Speed, 1.f);
			Predicted = TargetPos + TargetVelocity * Time;
		}
		Lead.FlightTime = Time;
		Lead.Predicted = Predicted;
		Lead.AimPoint = Predicted + FVector(0.f, 0.f, 0.5f * LABallistics::Gravity * GravityScale * Time * Time);
		return Lead;
	}

	// ------------------------------------------------------------------------------------------
	// Verlangsamung
	// ------------------------------------------------------------------------------------------

	/** Tempo-Faktor eines Eiseffekts: voll verlangsamt, in der letzten halben Sekunde wieder auftauend. */
	inline float SlowMultiplier(float Factor, float TimeLeft)
	{
		if (TimeLeft <= 0.f)
		{
			return 1.f;
		}
		return FMath::Lerp(1.f, Factor, FMath::Clamp(TimeLeft / 0.5f, 0.f, 1.f));
	}
}
