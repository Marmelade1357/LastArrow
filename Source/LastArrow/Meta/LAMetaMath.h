#pragma once

#include "CoreMinimal.h"

/** Reine Regeln der Meta-Progression (Architektur 8): Scherben-Belohnung und Kosten, ohne Spielwelt testbar. */
namespace LAMeta
{
	/**
	 * Scherben für einen Run. StepsCompleted = geschaffte Schritte, Kills = Abschüsse, bWon = Gebiet geschafft.
	 * Auch ein verlorener Run bringt etwas, damit sich jeder Versuch lohnt.
	 */
	inline int32 RunReward(int32 StepsCompleted, int32 Kills, bool bWon)
	{
		return FMath::Max(0, StepsCompleted) * 5 + FMath::Max(0, Kills) / 4 + (bWon ? 50 : 0);
	}

	/** Preis der nächsten Stufe (Level = aktuelle Stufe, 0 = noch nicht gekauft): Basis × Wachstum^Level. */
	inline int32 CostForNextLevel(int32 BaseCost, float Growth, int32 Level)
	{
		return FMath::Max(0, FMath::RoundToInt(float(BaseCost) * FMath::Pow(FMath::Max(Growth, 1.f), float(FMath::Max(Level, 0)))));
	}

	/** Kaufbar, wenn die Stufe nicht am Maximum ist und die Scherben reichen. */
	inline bool CanBuy(int32 Shards, int32 Level, int32 MaxLevel, int32 Cost)
	{
		return Level < MaxLevel && Shards >= Cost && Cost >= 0;
	}
}
