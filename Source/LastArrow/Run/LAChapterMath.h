#pragma once

#include "CoreMinimal.h"
#include "Run/LARunTypes.h"
#include "World/LALayout.h"

/**
 * Endloser Run (Architektur 8.26): nach jedem besiegten Boss wächst die Burg, und der Wellenplan beginnt von vorn, aber größer,
 * zäher und auf mehr Wegen. Reine Zahlenspiele für Tests; die Director-Klasse hängt die Schritte an.
 */
namespace LAChapter
{
	/** Burgstufe nach dem Kapitel (0 = Anfang, danach höchstens LALayout::MaxStage). */
	inline int32 StageAfter(int32 Chapter) { return FMath::Clamp(Chapter, 0, LALayout::MaxStage); }
	/** Lebenspunkte: bis Kapitel 4 schnell (1,45 je Kapitel), danach nur noch 1,2 je Kapitel; die Härte kommt dann aus Menge und Eigenschaften. */
	inline float HealthFactor(int32 Chapter)
	{
		const int32 C = FMath::Max(Chapter, 0);
		const int32 Early = FMath::Min(C, 3);
		return FMath::Pow(1.45f, float(Early)) * FMath::Pow(1.2f, float(C - Early));
	}
	/** Bosse wachsen langsamer als der Rest (Exponent 0,6): sonst ist der Boss von Kapitel 2 ein Wall (Architektur 8.37). */
	inline float BossHealthFactor(int32 Chapter) { return FMath::Pow(HealthFactor(Chapter), 0.6f); }
	inline float GoldFactor(int32 Chapter) { return FMath::Pow(1.22f, float(FMath::Max(Chapter, 0))); }
	inline int32 ScaleCount(int32 Count, int32 Chapter) { return FMath::Max(1, FMath::CeilToInt(float(Count) * (1.f + 0.6f * float(FMath::Max(Chapter, 0))))); }
	inline int32 MaxAliveFor(int32 BaseMaxAlive, int32 Chapter) { return BaseMaxAlive + 9 * FMath::Max(Chapter, 0); }
	/** Index des ersten Wegs, der mit der Stufe dazukommt (Stufe 1: 3, Stufe 2: 5). */
	inline int32 FirstNewLane(int32 Stage) { return Stage <= 0 ? 0 : LALayout::LaneCountForStage(Stage - 1); }

	/**
	 * Die Schritte des Kapitels Chapter (>= 1): eine Belohnung zum Auftakt, dann alle Schritte des Grundplans, größer und zäher. Neue Wege
	 * bekommen in jedem Kampfschritt eine eigene Gruppe, damit sie vom ersten Tag an benutzt werden.
	 */
	inline TArray<FLARunStep> Build(const TArray<FLARunStep>& Base, int32 Chapter, const FString& AreaName = FString())
	{
		TArray<FLARunStep> Out;
		const int32 Stage = StageAfter(Chapter);
		FLARunStep Opener;
		Opener.Type = ELARunStepType::Reward;
		Opener.Title = FText::FromString(AreaName.IsEmpty()
			? FString::Printf(TEXT("Das Fort ist gefallen – Burgstufe %d"), Chapter + 1)
			: FString::Printf(TEXT("Das Fort ist gefallen – neues Gebiet: %s"), *AreaName));
		Opener.Chapter = Chapter;
		Opener.OfferCount = 4;
		Out.Add(Opener);
		for (const FLARunStep& Source : Base)
		{
			FLARunStep Step = Source;
			Step.Chapter = Chapter;
			const bool bFight = Step.Type == ELARunStepType::Wave || Step.Type == ELARunStepType::Elite || Step.Type == ELARunStepType::Boss;
			if (bFight)
			{
				Step.HealthMultiplier = Source.HealthMultiplier * (Step.Type == ELARunStepType::Boss ? BossHealthFactor(Chapter) : HealthFactor(Chapter));
				Step.BonusGold = FMath::RoundToInt(float(Source.BonusGold) * GoldFactor(Chapter));
				for (FLAWaveGroup& Group : Step.Groups)
				{
					Group.Count = ScaleCount(Group.Count, Chapter);
					Group.Interval = FMath::Max(0.6f, Group.Interval / (1.f + 0.15f * float(Chapter)));
				}
				for (FLAWaveGroup& Group : Step.HardGroups)
				{
					Group.Count = ScaleCount(Group.Count, Chapter);
				}
				if (Chapter <= LALayout::MaxStage && Source.Groups.Num() > 0 && Source.Groups[0].Type)   // nur in den Kapiteln, in denen Wege dazukommen
				{
					for (int32 Lane = FirstNewLane(Stage); Lane < LALayout::LaneCountForStage(Stage); ++Lane)
					{
						FLAWaveGroup Extra = Source.Groups[0];
						Extra.Lane = Lane;
						Extra.Count = FMath::Max(2, FMath::CeilToInt(float(Source.Groups[0].Count) * 0.7f * (1.f + 0.3f * float(Chapter))));
						Extra.StartDelay = Source.Groups[0].StartDelay + 3.f + 1.5f * float(Lane - FirstNewLane(Stage));
						Step.Groups.Add(Extra);
					}
				}
			}
			Step.Title = FText::FromString(FString::Printf(TEXT("Stufe %d · %s"), Chapter + 1, *Source.Title.ToString()));
			Out.Add(Step);
		}
		return Out;
	}
}
