#pragma once

#include "CoreMinimal.h"

/**
 * Wege der Kobolde im Testlevel (Architektur 7.9/7.11): drei Wege vom Tor der Koboldburg zu den drei Burgtoren (links = Hügelweg im Süden, Mitte = Brücke, rechts = Waldpfad im Norden). Die Kontrollpunkte werden mit einer
 * Catmull-Rom-Kurve geglättet (`Lane`); Lanes, Wegmesh und Gelände benutzen dieselben Punkte. Das Level-Skript
 * (.superpowers/sdd/2026-10-07-spielgefuehl/build_level_b.py) rechnet die Kurve identisch nach.
 */
namespace LALayout
{
	/** Tor der Koboldburg (nach Westen) und Platz, an dem die Kobolde im Hof erscheinen. */
	constexpr double EnemyFortGateX = -400.0;
	constexpr double EnemySpawnX = -100.0;

	/** Liegt der Punkt innerhalb der Mauern der Koboldburg (Tor im Westen bei x = -400, Mauerring bis x = 1500)? */
	inline bool InEnemyFort(double X, double Y)
	{
		return X >= EnemyFortGateX && X <= 1600.0 && FMath::Abs(Y) <= 1450.0;
	}

	/**
	 * Spielfeld des Spielers (Level-Koordinaten): Um die Koboldburg liegt ein Schild (Halbkugel, `ALAShieldDome`), das den Spieler
	 * aufhält; dahinter reicht sein Feld bis zur Rückmauer der Menschenburg. Seitlich begrenzt ein Streifen |y| <= PlayMaxAbsY.
	 */
	constexpr double ShieldCenterX = 550.0;
	constexpr double ShieldRadius = 3000.0;
	constexpr double PlayMinX = -10700.0;
	/** Außenkante der Rückmauer der Menschenburg (Mauer bei x = -10500): wer dahinter landet, wird zurückgeholt (kein Softlock hinter der Burg). */
	constexpr double RearWallOuterX = -10590.0;
	/** Weiter nach Osten als die Mitte der Schildkuppel darf der Spieler nicht: sonst käme er seitlich an der Kuppel vorbei hinter die Koboldburg. */
	constexpr double PlayMaxX = ShieldCenterX;
	constexpr double PlayMaxAbsY = 3200.0;   // Stufe 0; mit jeder Erweiterung der Burg rückt die Grenze nach außen (PlayMaxAbsYForStage)

	/**
	 * Wachsende Burg (Architektur 8.26): nach jedem besiegten Boss kommen zwei Wege und zwei Tore dazu (Stufe 0: drei Wege,
	 * Stufe 1: fünf, Stufe 2: sieben). Wege werden mit "Seite" nummeriert: 0 Mitte, -1 und +1 die ersten Nachbarn, -2 und +2 die
	 * nächsten, -3 und +3 die äußersten (negativ = Süden).
	 */
	constexpr int32 MaxStage = 2;
	/**
	 * Bauplaetze der Goldminen im Burghof: an den Seitenmauern, sie wandern mit den Mauern nach aussen, wenn die Burg waechst
	 * (Stufe 0: y = +-1300 und +1750, Stufe 1: +-3000 und +3450 ...). Der Eingang zeigt zur Hofmitte.
	 */
	inline FVector MineSite(int32 Index, int32 Stage)
	{
		const double CornerY = 2000.0 + (Stage <= 0 ? 0.0 : (Stage == 1 ? 1700.0 : 3500.0));
		switch (Index % 3)
		{
		case 0: return FVector(-9500.0, -(CornerY - 700.0), 0.0);
		case 1: return FVector(-9500.0, CornerY - 700.0, 0.0);
		default: return FVector(-9100.0, CornerY - 250.0, 0.0);
		}
	}

	inline int32 LaneCountForStage(int32 Stage) { return 3 + 2 * FMath::Clamp(Stage, 0, MaxStage); }
	/** Stufe, in der die Seite zum ersten Mal da ist (0 für -1..+1). */
	inline int32 StageOfSide(int32 Side) { return FMath::Max(0, FMath::Abs(Side) - 1); }
	/** Y-Mitte des Burgtors der Seite. */
	inline double GateY(int32 Side)
	{
		static const double Table[] = { 0.0, 1200.0, 2900.0, 4700.0 };
		return FMath::Sign(double(Side)) * Table[FMath::Clamp(FMath::Abs(Side), 0, 3)];
	}
	/** Reihenfolge der Wege im Wellenplan: 0 Mitte, 1 Süd, 2 Nord, 3 Süd außen, 4 Nord außen, 5, 6. */
	inline int32 SideOfLaneIndex(int32 Index)
	{
		if (Index <= 0)
		{
			return 0;
		}
		const int32 Ring = (Index + 1) / 2;
		return (Index % 2 == 1) ? -Ring : Ring;
	}
	/** Letzter Weg-Index (inklusive) einer Stufe. */
	inline int32 LastLaneIndexOfStage(int32 Stage) { return LaneCountForStage(Stage) - 1; }
	/** Seitliche Grenze des Spielfelds in der Stufe: das äußerste Tor und 800 Luft. */
	inline double PlayMaxAbsYForStage(int32 Stage)
	{
		return Stage <= 0 ? PlayMaxAbsY : GateY(1 + FMath::Clamp(Stage, 0, MaxStage)) + 800.0;
	}

	/** Abstand des Punktes zur Schildkuppel (positiv = draußen, im Spielfeld). */
	inline double ShieldDistance(const FVector& Location)
	{
		return FMath::Sqrt(FMath::Square(Location.X - ShieldCenterX) + FMath::Square(Location.Y)) - ShieldRadius;
	}

	/** Setzt den Punkt ins Spielfeld; gibt true zurück, wenn er verschoben wurde. */
	inline bool ClampToPlayArea(FVector& Location, int32 Stage = 0)
	{
		const FVector Before = Location;
		const double Limit = PlayMaxAbsYForStage(Stage);
		Location.Y = FMath::Clamp(Location.Y, -Limit, Limit);
		Location.X = FMath::Clamp(Location.X, PlayMinX, PlayMaxX);
		const double Distance = ShieldDistance(Location);
		if (Distance < 0.0)
		{
			// Entlang der X-Achse aus der Kuppel schieben (der Spieler kommt immer von Westen)
			Location.X = ShieldCenterX - FMath::Sqrt(FMath::Max(0.0, FMath::Square(ShieldRadius) - FMath::Square(Location.Y)));
		}
		return !Location.Equals(Before, 0.01);
	}

	/** Gemeinsamer Anfang aller drei Wege: aus dem Tor der Koboldburg heraus. */
	inline TArray<FVector2D> Trunk()
	{
		return { FVector2D(EnemySpawnX, 0.0), FVector2D(-700.0, 0.0) };
	}

	/**
	 * Weg zum Tor links (Side = -1, Hügelweg im Süden), Mitte (0, Hauptweg über die Brücke) oder rechts (+1, Waldpfad im
	 * Norden), von der Koboldburg bis vor das Tor. Die äußeren Wege queren den Fluss an einer Furt (y = ±1740), der
	 * mittlere über die Brücke.
	 */
	inline TArray<FVector2D> Branch(int32 Side)
	{
		if (Side == 0)
		{
			return { FVector2D(-700.0, 0.0), FVector2D(-2000.0, 0.0), FVector2D(-3300.0, 0.0), FVector2D(-5200.0, -100.0),
				FVector2D(-6700.0, 100.0), FVector2D(-8300.0, 0.0) };
		}
		const double S = FMath::Sign(double(Side));
		if (FMath::Abs(Side) == 1)
		{
			return { FVector2D(-700.0, 0.0), FVector2D(-1200.0, 700.0 * S), FVector2D(-2000.0, 1700.0 * S), FVector2D(-3000.0, 1900.0 * S),
				FVector2D(-4300.0, 1700.0 * S), FVector2D(-5600.0, 1350.0 * S), FVector2D(-6800.0, 1250.0 * S), FVector2D(-8300.0, 1200.0 * S) };
		}
		if (FMath::Abs(Side) == 2)
		{
			// Quert den Fluss weiter außen (Furt bei y = 2800) und läuft zum Tor bei 2900
			return { FVector2D(-700.0, 0.0), FVector2D(-1100.0, 1100.0 * S), FVector2D(-1500.0, 2100.0 * S), FVector2D(-2500.0, 2800.0 * S),
				FVector2D(-3500.0, 3050.0 * S), FVector2D(-4800.0, 3000.0 * S), FVector2D(-6200.0, 2900.0 * S), FVector2D(-8300.0, 2900.0 * S) };
		}
		// Seite 3: Furt bei y = 3950, Tor bei 4700
		return { FVector2D(-700.0, 0.0), FVector2D(-900.0, 1500.0 * S), FVector2D(-1000.0, 2800.0 * S), FVector2D(-1500.0, 3700.0 * S),
			FVector2D(-2800.0, 4000.0 * S), FVector2D(-4000.0, 4400.0 * S), FVector2D(-5400.0, 4650.0 * S), FVector2D(-6800.0, 4700.0 * S), FVector2D(-8300.0, 4700.0 * S) };
	}

	/** Gleichmäßige Catmull-Rom-Kurve durch die Punkte, `Sub` Stützpunkte je Abschnitt (Anfangs- und Endpunkt bleiben erhalten). */
	inline TArray<FVector2D> Smooth(const TArray<FVector2D>& Points, int32 Sub = 6)
	{
		TArray<FVector2D> Out;
		const int32 Count = Points.Num();
		if (Count < 3)
		{
			return Points;
		}
		for (int32 Index = 0; Index + 1 < Count; ++Index)
		{
			const FVector2D& P0 = Points[FMath::Max(Index - 1, 0)];
			const FVector2D& P1 = Points[Index];
			const FVector2D& P2 = Points[Index + 1];
			const FVector2D& P3 = Points[FMath::Min(Index + 2, Count - 1)];
			for (int32 Step = 0; Step < Sub; ++Step)
			{
				const double T = double(Step) / Sub;
				const double T2 = T * T;
				const double T3 = T2 * T;
				Out.Add(0.5 * ((2.0 * P1) + (-P0 + P2) * T + (2.0 * P0 - 5.0 * P1 + 4.0 * P2 - P3) * T2 + (-P0 + 3.0 * P1 - 3.0 * P2 + P3) * T3));
			}
		}
		Out.Add(Points.Last());
		return Out;
	}

	/** Der ganze Weg einer Lane von der Koboldburg bis vor das Tor, geglättet. Side: -1 links, 0 Mitte, +1 rechts. */
	inline TArray<FVector2D> Lane(int32 Side)
	{
		TArray<FVector2D> Control = Trunk();
		const TArray<FVector2D> Branch_ = Branch(Side);
		for (int32 Index = 1; Index < Branch_.Num(); ++Index)
		{
			Control.Add(Branch_[Index]);
		}
		return Smooth(Control);
	}

	/** Breite des Erdwegs. */
	constexpr double RoadWidth = 300.0;
}
