#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"

/**
 * Zufällige Eigenschaften der Kobolde im Endlos-Lauf (Architektur 8.35): ab dem zweiten Kapitel tragen einzelne Kobolde ein bis zwei davon,
 * Elite-Kobolde fast immer. Reine Zahlen und Texte, damit die Regeln ohne Welt prüfbar sind; die Wirkung steckt in ALADuckBase.
 */
namespace LAAffix
{
	enum EBit : uint8
	{
		Swift = 1,       // schneller
		Armored = 2,     // Panzer: Körpertreffer richten weniger an, Kopftreffer fast voll
		Regenerating = 4,// heilt sich laufend
		Volatile = 8,    // explodiert beim Tod und verletzt Tore und Mauern
		Warded = 16,     // Schutzaura: heilt Kobolde in der Nähe
	};
	constexpr int32 Count = 5;
	constexpr uint8 AllBits = Swift | Armored | Regenerating | Volatile | Warded;

	inline const TCHAR* Name(uint8 Bit)
	{
		switch (Bit)
		{
		case Swift: return TEXT("Flink");
		case Armored: return TEXT("Gepanzert");
		case Regenerating: return TEXT("Zäh");
		case Volatile: return TEXT("Explosiv");
		case Warded: return TEXT("Behütet");
		default: return TEXT("");
		}
	}
	inline int32 BitCount(uint8 Mask)
	{
		int32 N = 0;
		for (int32 i = 0; i < Count; ++i)
		{
			N += (Mask >> i) & 1;
		}
		return N;
	}
	inline FLinearColor Color(uint8 Bit)
	{
		switch (Bit)
		{
		case Swift: return FLinearColor(1.f, 0.85f, 0.1f);
		case Armored: return FLinearColor(0.55f, 0.6f, 0.7f);
		case Regenerating: return FLinearColor(0.2f, 0.9f, 0.3f);
		case Volatile: return FLinearColor(1.f, 0.3f, 0.05f);
		case Warded: return FLinearColor(0.35f, 0.7f, 1.f);
		default: return FLinearColor::White;
		}
	}
	/** Mischfarbe aller gesetzten Eigenschaften. */
	inline FLinearColor MixedColor(uint8 Mask)
	{
		FLinearColor Sum(0.f, 0.f, 0.f);
		int32 N = 0;
		for (int32 i = 0; i < Count; ++i)
		{
			if ((Mask >> i) & 1)
			{
				Sum += Color(uint8(1 << i));
				++N;
			}
		}
		return N > 0 ? Sum / float(N) : FLinearColor::White;
	}

	/** Anteil der normalen Kobolde mit Eigenschaft im Kapitel (0 = erstes): im ersten keine, dann 18 %, 30 %, 40 %. */
	inline float Chance(int32 Chapter)
	{
		return Chapter <= 0 ? 0.f : FMath::Min(0.18f + 0.12f * float(Chapter - 1), 0.4f);
	}
	/** Würfelt die Eigenschaften eines Kobolds. Rang 0 normal, 1 Elite (ab Kapitel 2 immer eine, ab 4 zwei), 2 Boss (nie). */
	inline uint8 Roll(int32 Chapter, int32 Rank, FRandomStream& Rng)
	{
		if (Chapter <= 0 || Rank >= 2)
		{
			return 0;
		}
		int32 Wanted = 0;
		if (Rank == 1)
		{
			Wanted = Chapter >= 3 ? 2 : 1;
		}
		else if (Rng.FRand() < Chance(Chapter))
		{
			Wanted = (Chapter >= 3 && Rng.FRand() < 0.25f) ? 2 : 1;
		}
		uint8 Mask = 0;
		while (BitCount(Mask) < Wanted)
		{
			Mask |= uint8(1 << Rng.RandRange(0, Count - 1));
		}
		return Mask;
	}

	// Wirkungen (alle Faktoren auf den Grundwert)
	constexpr float SwiftSpeed = 1.35f;
	constexpr float ArmoredBody = 0.55f;
	constexpr float ArmoredHead = 0.85f;
	constexpr float RegenPerSecond = 0.03f;   // Anteil der Höchstleben pro Sekunde
	constexpr float VolatileRadius = 380.f;
	constexpr float VolatileStructureDamage = 22.f;
	constexpr float WardedHeal = 5.f;
	constexpr float WardedInterval = 2.f;
	constexpr float WardedRadius = 500.f;
	constexpr float GoldBonus = 1.5f;
	constexpr float ScaleBonus = 1.1f;   // gepanzerte Kobolde sind etwas größer
}
