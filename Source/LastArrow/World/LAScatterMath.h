#pragma once

#include "CoreMinimal.h"

/** Regeln und Platzierung für die Wald-Szenerie (Architektur 7.9), reine Funktionen ohne Spielwelt. */
namespace LAScatter
{
	inline double DistanceToSegment(const FVector2D& P, const FVector2D& A, const FVector2D& B)
	{
		const FVector2D AB = B - A;
		const double Length2 = AB.SizeSquared();
		if (Length2 <= KINDA_SMALL_NUMBER)
		{
			return FVector2D::Distance(P, A);
		}
		const double T = FMath::Clamp(FVector2D::DotProduct(P - A, AB) / Length2, 0.0, 1.0);
		return FVector2D::Distance(P, A + AB * T);
	}

	inline double DistanceToPolyline(const FVector2D& P, const TArray<FVector2D>& Points)
	{
		if (Points.IsEmpty())
		{
			return DBL_MAX;
		}
		if (Points.Num() == 1)
		{
			return FVector2D::Distance(P, Points[0]);
		}
		double Best = DBL_MAX;
		for (int32 Index = 0; Index + 1 < Points.Num(); ++Index)
		{
			Best = FMath::Min(Best, DistanceToSegment(P, Points[Index], Points[Index + 1]));
		}
		return Best;
	}

	/** Rechteck, in dem nichts stehen soll (Burg, Fluss). */
	struct FZone
	{
		FVector2D Min = FVector2D::ZeroVector;
		FVector2D Max = FVector2D::ZeroVector;
	};

	struct FRules
	{
		/** Laufwege der Enten; um sie herum bleibt eine Schneise frei. */
		TArray<TArray<FVector2D>> Lanes;
		double LaneClearance = 450.0;
		TArray<FZone> Zones;
		double ZoneMargin = 100.0;
	};

	inline bool IsClear(const FVector2D& P, const FRules& Rules)
	{
		for (const TArray<FVector2D>& Lane : Rules.Lanes)
		{
			if (DistanceToPolyline(P, Lane) < Rules.LaneClearance)
			{
				return false;
			}
		}
		for (const FZone& Zone : Rules.Zones)
		{
			if (P.X >= Zone.Min.X - Rules.ZoneMargin && P.X <= Zone.Max.X + Rules.ZoneMargin
				&& P.Y >= Zone.Min.Y - Rules.ZoneMargin && P.Y <= Zone.Max.Y + Rules.ZoneMargin)
			{
				return false;
			}
		}
		return true;
	}

	/** Bis zu Count freie Plätze im Gebiet; derselbe Seed liefert immer dieselben Plätze. Gibt es nichts Freies, bleibt es leer. */
	inline TArray<FVector2D> Place(const FBox2D& Area, int32 Count, int32 Seed, const FRules& Rules)
	{
		TArray<FVector2D> Result;
		FRandomStream Random(Seed);
		const int32 MaxAttempts = Count * 30;
		for (int32 Attempt = 0; Attempt < MaxAttempts && Result.Num() < Count; ++Attempt)
		{
			const FVector2D Candidate(Random.FRandRange(static_cast<float>(Area.Min.X), static_cast<float>(Area.Max.X)),
				Random.FRandRange(static_cast<float>(Area.Min.Y), static_cast<float>(Area.Max.Y)));
			if (IsClear(Candidate, Rules))
			{
				Result.Add(Candidate);
			}
		}
		return Result;
	}
}
