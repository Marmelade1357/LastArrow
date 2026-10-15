#pragma once

#include "CoreMinimal.h"

/** Reine Regeln der Pfeil-Mechaniken (Abpraller, Kette, Teilen, Blutung, Magnet), ohne Spielwelt testbar. */
namespace LAArrowFx
{
	/** Index des nächsten nicht ausgeschlossenen Punkts innerhalb Radius, sonst INDEX_NONE. */
	inline int32 NearestTarget(const FVector& From, const TArray<FVector>& Points, const TArray<bool>& Excluded, float Radius)
	{
		int32 Best = INDEX_NONE;
		float BestDistSq = Radius * Radius;
		for (int32 i = 0; i < Points.Num(); ++i)
		{
			if (Excluded.IsValidIndex(i) && Excluded[i])
			{
				continue;
			}
			const float DistSq = FVector::DistSquared(From, Points[i]);
			if (DistSq <= BestDistSq)
			{
				BestDistSq = DistSq;
				Best = i;
			}
		}
		return Best;
	}

	/** Reihenfolge einer Kette: ab StartIndex springt sie bis zu Jumps-mal zum jeweils nächsten Ziel in Range. */
	inline TArray<int32> ChainOrder(const TArray<FVector>& Points, int32 StartIndex, int32 Jumps, float Range)
	{
		TArray<int32> Order;
		if (!Points.IsValidIndex(StartIndex))
		{
			return Order;
		}
		TArray<bool> Used;
		Used.Init(false, Points.Num());
		Used[StartIndex] = true;
		int32 Current = StartIndex;
		for (int32 Jump = 0; Jump < Jumps; ++Jump)
		{
			const int32 Next = NearestTarget(Points[Current], Points, Used, Range);
			if (Next == INDEX_NONE)
			{
				break;
			}
			Used[Next] = true;
			Order.Add(Next);
			Current = Next;
		}
		return Order;
	}

	/** Richtungen für Split-Pfeile: gleichmäßig im Kegel (Vollwinkel ConeDeg) um Dir, abwechselnd leicht nach oben und unten. */
	inline TArray<FVector> SplitDirections(const FVector& Dir, int32 Count, float ConeDeg)
	{
		TArray<FVector> Out;
		if (Count <= 0)
		{
			return Out;
		}
		const FVector Forward = Dir.GetSafeNormal();
		FVector Right = FVector::CrossProduct(Forward, FVector::UpVector);
		if (Right.IsNearlyZero())
		{
			Right = FVector::RightVector;
		}
		Right.Normalize();
		for (int32 i = 0; i < Count; ++i)
		{
			const float Alpha = Count == 1 ? 0.f : (float(i) / (Count - 1)) - 0.5f;   // -0.5 .. 0.5
			FVector D = Forward.RotateAngleAxis(Alpha * ConeDeg, FVector::UpVector);
			const float Lift = (i % 2 == 0 ? 1.f : -1.f) * ConeDeg * 0.12f;
			D = D.RotateAngleAxis(Lift, Right);
			Out.Add(D.GetSafeNormal());
		}
		return Out;
	}

	/** Schaden nach Steps Sprüngen oder Durchschlägen mit Faktor pro Schritt. */
	inline float AfterSteps(float Damage, float Factor, int32 Steps)
	{
		return Damage * FMath::Pow(FMath::Max(Factor, 0.f), float(FMath::Max(Steps, 0)));
	}

	/** Blutung stapelt sich bis MaxStacks; jeder Stapel verursacht PerStack Schaden pro Sekunde. */
	inline float BleedDps(float PerStack, int32 Stacks, int32 MaxStacks)
	{
		return PerStack * float(FMath::Clamp(Stacks, 0, FMath::Max(MaxStacks, 0)));
	}

	/** Geschwindigkeit, mit der der Magnet ein Ziel zur Mitte zieht: waagerecht, nahe Ziele schwächer (kein Überschießen). */
	inline FVector PullVelocity(const FVector& From, const FVector& Center, float Strength, float Radius)
	{
		FVector ToCenter = Center - From;
		ToCenter.Z = 0.f;
		const float Dist = ToCenter.Size();
		if (Dist < 20.f || Radius <= 0.f || Dist > Radius)
		{
			return FVector::ZeroVector;
		}
		const float Scale = FMath::Clamp(Dist / (Radius * 0.5f), 0.25f, 1.f);
		return ToCenter / Dist * Strength * Scale;
	}
}
