#pragma once

#include "CoreMinimal.h"
#include "Arrows/LAArrowDefinition.h"

/** Reine Regeln für Wellenplan und Kartenzug, ohne Spielwelt testbar (Architektur 8). */
namespace LARun
{
	// ------------------------------------------------------------------------------------------
	// Goldsenken im Turmkommando (Architektur 8.37): Herz heilen, Herz ausbauen, Tore verstärken. Preise wachsen mit jeder Stufe.
	// ------------------------------------------------------------------------------------------
	constexpr int32 HeartHealCost = 120;
	constexpr float HeartHealAmount = 60.f;
	constexpr float HeartUpgradeAmount = 25.f;   // mehr Höchstleben je Stufe (der Zuwachs wird sofort aufgefüllt)
	constexpr float GateUpgradeStep = 0.25f;     // mehr Torleben je Stufe, in Anteilen des Grundwerts
	constexpr int32 MaxHeartLevel = 20;
	constexpr int32 MaxGateLevel = 12;
	inline int32 RoundPrice(float Value) { return FMath::Max(10, FMath::RoundToInt(Value / 10.f) * 10); }
	inline int32 HeartUpgradeCost(int32 Level) { return RoundPrice(150.f * FMath::Pow(1.3f, float(FMath::Max(Level, 0)))); }
	inline int32 GateUpgradeCost(int32 Level) { return RoundPrice(200.f * FMath::Pow(1.35f, float(FMath::Max(Level, 0)))); }
	inline float GateHealthFactor(int32 Level) { return 1.f + GateUpgradeStep * float(FMath::Max(Level, 0)); }

	// ------------------------------------------------------------------------------------------
	// Wellenplan
	// ------------------------------------------------------------------------------------------

	struct FSchedGroup
	{
		int32 Count = 0;
		float StartDelay = 0.f;
		float Interval = 1.f;
		int32 Lane = -1;
	};

	/** Mindestabstand zwischen zwei Spawns in Sekunden. */
	constexpr float MinSpawnGap = 0.4f;

	struct FSpawnEvent
	{
		float Time = 0.f;
		int32 Group = 0;
		int32 Lane = 0;
	};

	/**
	 * Alle Spawns eines Schritts als nach Zeit sortierter Plan. Gruppen mit Lane -1 verteilen ihre Kobolde reihum auf alle Wege,
	 * der Zähler läuft über Gruppen hinweg, damit nicht jede Gruppe auf demselben Weg beginnt.
	 */
	inline TArray<FSpawnEvent> BuildSchedule(const TArray<FSchedGroup>& Groups, int32 LaneCount)
	{
		TArray<FSpawnEvent> Events;
		const int32 Lanes = FMath::Max(1, LaneCount);
		int32 RoundRobin = 0;
		for (int32 g = 0; g < Groups.Num(); ++g)
		{
			const FSchedGroup& Group = Groups[g];
			for (int32 i = 0; i < Group.Count; ++i)
			{
				FSpawnEvent Event;
				Event.Time = Group.StartDelay + Group.Interval * float(i);
				Event.Group = g;
				Event.Lane = Group.Lane >= 0 ? FMath::Min(Group.Lane, Lanes - 1) : (RoundRobin++ % Lanes);
				Events.Add(Event);
			}
		}
		Events.StableSort([](const FSpawnEvent& A, const FSpawnEvent& B) { return A.Time < B.Time; });
		// Nie zwei Spawns im selben Augenblick: gleichzeitige Kobolde am selben Punkt verhaken sich im Gedränge
		for (int32 i = 1; i < Events.Num(); ++i)
		{
			Events[i].Time = FMath::Max(Events[i].Time, Events[i - 1].Time + MinSpawnGap);
		}
		return Events;
	}

	/** Wellenuhr: läuft nur, wenn weniger als MaxAlive leben, damit der Plan nicht davonläuft. */
	inline float AdvanceClock(float Clock, float DeltaSeconds, int32 Alive, int32 MaxAlive)
	{
		return Alive >= MaxAlive ? Clock : Clock + DeltaSeconds;
	}

	// ------------------------------------------------------------------------------------------
	// Belohnung und Shop: kontrollierter Zufall
	// ------------------------------------------------------------------------------------------

	struct FCandidate
	{
		int32 Key = 0;
		ELARarity Rarity = ELARarity::Common;
		float Weight = 1.f;
	};

	/** Zentrale Stellschrauben für Karten und Preise (Daten: ULABalanceData). */
	struct FBalance
	{
		float RarityWeight[5] = { 60.f, 26.f, 10.f, 3.5f, 0.5f };
		float RarityPriceMul[5] = { 1.f, 1.15f, 1.4f, 1.8f, 2.5f };
		/** Seltenes (Rare+) wird bis zu (1 + DepthRareBoost)-mal wahrscheinlicher, je weiter der Run ist. */
		float DepthRareBoost = 2.f;
	};
	inline FBalance& DefaultBalance() { static FBalance Balance; return Balance; }

	/** Basisgewicht der Seltenheit; Seltenes wird mit Fortschritt (Depth01 0..1) wahrscheinlicher. */
	inline float RarityWeight(ELARarity Rarity, float Depth01, const FBalance& Balance = DefaultBalance())
	{
		const float W = Balance.RarityWeight[int32(Rarity)];
		return Rarity >= ELARarity::Rare ? W * (1.f + Balance.DepthRareBoost * FMath::Clamp(Depth01, 0.f, 1.f)) : W;
	}

	/**
	 * Zieht Count verschiedene Karten, gewichtet nach Seltenheit und Eigengewicht.
	 * Kürzlich angebotene (Recent) kommen nur, wenn sonst zu wenige übrig wären. bGuaranteeRare erzwingt mindestens eine seltene Karte
	 * (Rare oder besser), falls es eine gibt (Pity gegen lange Durststrecken).
	 */
	inline TArray<int32> Roll(const TArray<FCandidate>& Candidates, int32 Count, FRandomStream& Rng, const TArray<int32>& Recent, float Depth01, bool bGuaranteeRare, const FBalance& Balance = DefaultBalance())
	{
		TArray<FCandidate> Pool;
		for (const FCandidate& C : Candidates)
		{
			if (C.Weight > 0.f && !Recent.Contains(C.Key))
			{
				Pool.Add(C);
			}
		}
		if (Pool.Num() < Count)   // zu wenig Frisches: kürzlich Gezeigtes wieder zulassen
		{
			for (const FCandidate& C : Candidates)
			{
				if (C.Weight > 0.f && !Pool.ContainsByPredicate([&](const FCandidate& P) { return P.Key == C.Key; }))
				{
					Pool.Add(C);
				}
			}
		}

		if (bGuaranteeRare)
		{
			// Die Garantie gilt auch, wenn die seltenen Karten kürzlich (z. B. beim Händler) gezeigt wurden
			const bool bHasRare = Pool.ContainsByPredicate([](const FCandidate& C) { return C.Rarity >= ELARarity::Rare; });
			if (!bHasRare)
			{
				for (const FCandidate& C : Candidates)
				{
					if (C.Weight > 0.f && C.Rarity >= ELARarity::Rare)
					{
						Pool.Add(C);
					}
				}
			}
		}

		TArray<int32> Picked;
		auto TakeFrom = [&](TFunctionRef<bool(const FCandidate&)> Filter)
		{
			float Total = 0.f;
			for (const FCandidate& C : Pool)
			{
				if (Filter(C))
				{
					Total += RarityWeight(C.Rarity, Depth01, Balance) * C.Weight;
				}
			}
			if (Total <= 0.f)
			{
				return false;
			}
			float Roll = Rng.FRand() * Total;
			for (int32 i = 0; i < Pool.Num(); ++i)
			{
				if (!Filter(Pool[i]))
				{
					continue;
				}
				Roll -= RarityWeight(Pool[i].Rarity, Depth01, Balance) * Pool[i].Weight;
				if (Roll <= 0.f)
				{
					Picked.Add(Pool[i].Key);
					Pool.RemoveAt(i);
					return true;
				}
			}
			// Rundungsrest: letzten passenden nehmen
			for (int32 i = Pool.Num() - 1; i >= 0; --i)
			{
				if (Filter(Pool[i]))
				{
					Picked.Add(Pool[i].Key);
					Pool.RemoveAt(i);
					return true;
				}
			}
			return false;
		};

		if (bGuaranteeRare && Count > 0)
		{
			TakeFrom([](const FCandidate& C) { return C.Rarity >= ELARarity::Rare; });
		}
		while (Picked.Num() < Count && TakeFrom([](const FCandidate&) { return true; }))
		{
		}
		return Picked;
	}

	/** Preis einer Karte mit Aufschlag je Seltenheit gegenüber dem Basispreis (Common ×1, Legendary ×2.5). */
	inline int32 PriceFor(int32 BaseCost, ELARarity Rarity, const FBalance& Balance = DefaultBalance())
	{
		return FMath::Max(0, FMath::RoundToInt(float(BaseCost) * Balance.RarityPriceMul[int32(Rarity)]));
	}

	/** Anzahl einer Gruppe nach der Routenwahl (mindestens 1, wenn sie vorher mindestens 1 war). */
	inline int32 ScaleCount(int32 Count, float Scale)
	{
		return Count <= 0 ? 0 : FMath::Max(1, FMath::RoundToInt(float(Count) * FMath::Max(Scale, 0.f)));
	}

	/** Verkaufspreis: Anteil des Kaufpreises, abgerundet. */
	inline int32 SellPrice(int32 BuyPrice, float Ratio)
	{
		return FMath::Max(0, FMath::FloorToInt(float(BuyPrice) * FMath::Clamp(Ratio, 0.f, 1.f)));
	}

	/** Preis des n-ten Erneuerns des Sortiments seit der letzten Welle (n = 0 ist das erste). */
	inline int32 RerollPrice(int32 Base, int32 Step, int32 TimesAlready)
	{
		return FMath::Max(0, Base + Step * FMath::Max(TimesAlready, 0));
	}

	/** Darf der Spieler zahlen? Eine Mindestreserve bleibt in der Schatzkammer, damit Kaufen riskant, aber nicht tödlich ist. */
	inline bool CanAfford(int32 VaultGold, int32 Price, int32 Reserve)
	{
		return Price >= 0 && VaultGold - Price >= Reserve;
	}

	/** Gold für einen Abschuss: Basis mal Bonus, mindestens 1 bei positiver Basis. */
	inline int32 KillGold(int32 Base, float Bonus)
	{
		return Base <= 0 ? 0 : FMath::Max(1, FMath::RoundToInt(float(Base) * FMath::Max(Bonus, 0.f)));
	}
}
