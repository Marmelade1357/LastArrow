#pragma once

#include "CoreMinimal.h"
#include "World/LALayout.h"

/**
 * Höhe des Geländes (Architektur 7.9): Das Spielfeld ist ein ebenes Tal (Burg, Hof, Spawn, Lanes auf Höhe 0),
 * ringsum steigen sanfte Hügel an, ein flacher Fluss quert das Tal. Eine einzige reine Funktion, damit das
 * Gelände-Mesh (Editor-Befehl LABuildWorld) und die Szenerie (Bäume auf dem Hang) dieselbe Höhe benutzen.
 */
namespace LATerrain
{
	// Das ebene Tal: Rechteck, in dem die Höhe immer 0 ist
	constexpr double ValleyMinX = -11200.0;
	constexpr double ValleyMaxX = 4800.0;   // reicht bis hinter die Koboldburg
	constexpr double ValleyHalfY = 6800.0;   // breit genug für alle sieben Wege der ausgebauten Burg (Architektur 8.26)

	// Der Fluss schlängelt sich in Y-Richtung um X = RiverX; bei Y = 0 (Brücke) läuft er genau in Y-Richtung
	constexpr double RiverX = -2000.0;
	constexpr double RiverSwing = 600.0;
	constexpr double RiverSourceY = 12000.0;   // darüber läuft er in einer Quelle aus
	constexpr double RiverHalfWidth = 400.0;
	constexpr double RiverDepth = 40.0;

	inline double Smooth(double T)
	{
		T = FMath::Clamp(T, 0.0, 1.0);
		return T * T * (3.0 - 2.0 * T);
	}

	/** Abstand zum Rechteck des Tals, 0 im Tal selbst. */
	inline double ValleyDistance(double X, double Y)
	{
		const double Dx = FMath::Max3(ValleyMinX - X, 0.0, X - ValleyMaxX);
		const double Dy = FMath::Max(FMath::Abs(Y) - ValleyHalfY, 0.0);
		return FMath::Sqrt(Dx * Dx + Dy * Dy);
	}

	/** Mitte des Flusses bei Höhe Y. */
	inline double RiverCenterX(double Y)
	{
		return RiverX + RiverSwing * (FMath::Cos(Y * 0.0005) - 1.0);
	}

	/** Seitlicher Abstand zur Flussmitte. */
	inline double RiverDistance(double X, double Y)
	{
		return FMath::Abs(X - RiverCenterX(Y));
	}

	/** Breite der Uferböschung: im Tal 300, im Süden weitet sich der Fluss zu einer breiten Schlucht, die aus der Karte führt. */
	inline double RiverBank(double Y)
	{
		return 300.0 + 1700.0 * (Y < 0.0 ? Smooth((-Y - ValleyHalfY) / 2400.0) : 0.0);
	}

	/** Abstand eines Punktes zu den Wegen (alle drei Lanes, geglättet). */
	inline double RoadDistance(double X, double Y)
	{
		static const TArray<TArray<FVector2D>> Paths = { LALayout::Lane(-3), LALayout::Lane(-2), LALayout::Lane(-1), LALayout::Lane(0), LALayout::Lane(1), LALayout::Lane(2), LALayout::Lane(3) };
		const FVector2D P(X, Y);
		double Best = 1.0e9;
		for (const TArray<FVector2D>& Path : Paths)
		{
			for (int32 Index = 0; Index + 1 < Path.Num(); ++Index)
			{
				Best = FMath::Min(Best, FMath::PointDistToSegment(FVector(P, 0.0), FVector(Path[Index], 0.0), FVector(Path[Index + 1], 0.0)));
			}
		}
		return Best;
	}

	/**
	 * Sanfte Unebenheit des Talbodens (0 bis ~140 hoch). Flach bleiben der Platz vor der Burg, der Spawn, der Fluss samt
	 * Brückenenden und ein Streifen entlang der Wege; dazwischen rollt der Boden in Wellen.
	 */
	inline double Rolling(double X, double Y)
	{
		const double Apron = Smooth((X + 7200.0) / 900.0);
		const double River = Smooth((RiverDistance(X, Y) - 800.0) / 700.0);
		// Eben bleibt auch das Gelände um die Koboldburg (x -900 bis 2100)
		const double Spawn = FMath::Min(1.0, Smooth((-900.0 - X) / 700.0) + Smooth((X - 2100.0) / 800.0));
		const double Road = Smooth((RoadDistance(X, Y) - 450.0) / 700.0);
		const double Mask = Apron * River * Spawn * Road;
		if (Mask <= 0.0)
		{
			return 0.0;
		}
		const double Wave = 0.5 + 0.5 * FMath::PerlinNoise2D(FVector2D(X * 0.0009 + 5.2, Y * 0.0009 + 1.7));
		const double Detail = 0.5 + 0.5 * FMath::PerlinNoise2D(FVector2D(X * 0.0028 - 2.4, Y * 0.0028 + 7.5));
		return Mask * (110.0 * Wave + 30.0 * Detail);
	}

	/** Hügel mit der alten Ruine südlich des Hügelwegs (Landmarke, 420 hoch, sanfte Flanken). */
	constexpr double RuinHillX = -4600.0;
	constexpr double RuinHillY = -6700.0;   // weit genug südlich vom äußersten Weg (Architektur 8.26)
	constexpr double RuinHillRadius = 1700.0;
	constexpr double RuinHillHeight = 420.0;

	inline double RuinHill(double X, double Y)
	{
		const double Distance = FMath::Sqrt(FMath::Square(X - RuinHillX) + FMath::Square(Y - RuinHillY));
		return RuinHillHeight * Smooth(1.0 - Distance / RuinHillRadius);
	}

	inline double Hills(double X, double Y)
	{
		const double Mask = Smooth(ValleyDistance(X, Y) / 3500.0);
		// Der Burgrücken: unmittelbar hinter der Burg steigt das Land steil genug an, damit sie davor eingebettet steht
		const double Ridge = 420.0 * Smooth((ValleyMinX - X) / 1600.0) * (1.0 - Smooth((FMath::Abs(Y) - 2500.0) / 2500.0)) * (1.0 - Mask);
		const double Floor = Ridge + RuinHill(X, Y) + Rolling(X, Y) * (1.0 - Mask);
		if (Mask <= 0.0)
		{
			return Floor;
		}
		const double Broad = 0.5 + 0.5 * FMath::PerlinNoise2D(FVector2D(X * 0.00032 + 11.3, Y * 0.00032 - 4.7));
		const double Detail = FMath::PerlinNoise2D(FVector2D(X * 0.0016 + 3.1, Y * 0.0016 + 8.9));
		return Floor + Mask * (900.0 * (0.45 + 0.55 * Broad) + 70.0 * Detail * Mask);
	}

	/** Höhe des Flussbetts bei Y: im Norden folgt es dem Hang (Quelle am Berg, Wasser läuft bergab), im Süden liegt es tief in der Schlucht. */
	inline double RiverBedZ(double Y)
	{
		const double Bed = Hills(RiverCenterX(Y), Y) - RiverDepth;
		const double Gorge = Y < 0.0 ? Smooth((-Y - ValleyHalfY) / 2400.0) : 0.0;
		return FMath::Lerp(Bed, -RiverDepth, Gorge);
	}

	/** 1 im Flussbett und auf den Ufern, 0 abseits; die Quelle im Norden läuft aus. */
	inline double RiverWeight(double X, double Y)
	{
		const double Across = 1.0 - Smooth((RiverDistance(X, Y) - RiverHalfWidth) / RiverBank(Y));
		const double Spring = 1.0 - Smooth((Y - RiverSourceY) / 900.0);
		return Across * Spring;
	}

	inline double Height(double X, double Y)
	{
		const double Weight = RiverWeight(X, Y);
		const double Ground = Hills(X, Y);
		return Weight <= 0.0 ? Ground : FMath::Lerp(Ground, RiverBedZ(Y), Weight);
	}

	/** Steilheit (Höhenänderung pro Einheit, größte Richtung), für die Bäume: auf Steilhängen wächst nichts. */
	inline double Slope(double X, double Y)
	{
		constexpr double Step = 60.0;
		const double Dx = (Height(X + Step, Y) - Height(X - Step, Y)) / (2.0 * Step);
		const double Dy = (Height(X, Y + Step) - Height(X, Y - Step)) / (2.0 * Step);
		return FMath::Sqrt(Dx * Dx + Dy * Dy);
	}
}
