#pragma once

#include "CoreMinimal.h"
#include "World/LALayout.h"

/**
 * Türme (Architektur 8.27): Zahlen und Regeln ohne Spielwelt, damit sie sich testen lassen. Ein Turm hat zwei Verbesserungswege mit je
 * drei Stufen (wie bei Bloons): einer macht ihn schneller, einer stärker und zerstörerischer. Wie dort darf nur ein Weg bis Stufe 3 gehen, der
 * andere bis Stufe 2. Vier Arten: Bogenturm, Kanone (Flächenschaden), Frostturm (verlangsamt und friert ein), Münzturm (bringt Gold).
 */
namespace LATower
{
	enum class EKind : uint8 { Bow, Cannon, Frost, Mint, Count };
	enum class EPath : uint8 { Rapid = 0, Power = 1 };
	enum class ETarget : uint8 { First, Strong, Close, Count };

	constexpr int32 MaxTier = 3;
	constexpr int32 MaxSecondaryTier = 2;
	constexpr float SellRatio = 0.6f;
	/** So nah muss der Spieler an einem Turmplatz sein, um ihn zu bedienen. */
	constexpr float UseDistance = 650.f;

	struct FStats
	{
		float Range = 1800.f;
		float Damage = 14.f;
		float Interval = 1.6f;
		int32 Arrows = 1;
		float BurnDps = 0.f;
		float BurnDuration = 0.f;
		int32 Pierce = 0;
		float ExplosionRadius = 0.f;
		float ExplosionDamage = 0.f;
		float CritChance = 0.f;
		/** Geschoss: Fluggeschwindigkeit und Schwerkraft (Kanone schießt im hohen Bogen). */
		float Speed = 6000.f;
		float Gravity = 0.6f;
		/** Verlangsamung (Tempofaktor 0.05..1, 1 = keine) und Einfrieren. */
		float SlowFactor = 1.f;
		float SlowDuration = 0.f;
		float FreezeChance = 0.f;
		float FreezeDuration = 0.f;
		/** Münzturm: schießt nicht, zahlt in Wellen alle PayoutInterval Sekunden GoldPerPayout aus. */
		bool bShoots = true;
		int32 GoldPerPayout = 0;
		float PayoutInterval = 0.f;
	};

	inline int32 BuildCost(EKind Kind)
	{
		switch (Kind)
		{
		case EKind::Cannon: return 520;
		case EKind::Frost: return 420;
		case EKind::Mint: return 620;
		default: return 240;
		}
	}

	inline const TCHAR* KindName(EKind Kind)
	{
		switch (Kind)
		{
		case EKind::Cannon: return TEXT("Kanonenturm");
		case EKind::Frost: return TEXT("Frostturm");
		case EKind::Mint: return TEXT("Münzturm");
		default: return TEXT("Bogenturm");
		}
	}

	inline const TCHAR* KindText(EKind Kind)
	{
		switch (Kind)
		{
		case EKind::Cannon: return TEXT("Langsam, aber jeder Schuss reißt eine Gruppe in die Luft (Flächenschaden).");
		case EKind::Frost: return TEXT("Bremst Kobolde aus und friert sie ein; wenig Schaden, aber die anderen Türme treffen leichter.");
		case EKind::Mint: return TEXT("Schießt nicht, zahlt dafür in jeder Welle Gold aus. Je früher gebaut, desto mehr bringt er.");
		default: return TEXT("Schießt von allein auf Kobolde in Reichweite, wie dein Bogen, aber ohne dich.");
		}
	}

	/** Kosten pro Stufe; die teureren Türme verlangen auch teurere Verbesserungen. */
	inline int32 UpgradeCost(EKind Kind, EPath Path, int32 NewTier)
	{
		static const int32 Rapid[] = { 0, 190, 360, 700 };
		static const int32 Power[] = { 0, 230, 430, 800 };
		const int32 Base = (Path == EPath::Rapid ? Rapid : Power)[FMath::Clamp(NewTier, 0, MaxTier)];
		const float Factor = Kind == EKind::Cannon ? 1.5f : (Kind == EKind::Frost ? 1.25f : (Kind == EKind::Mint ? 1.35f : 1.f));
		return FMath::RoundToInt(float(Base) * Factor);
	}
	inline int32 UpgradeCost(EPath Path, int32 NewTier) { return UpgradeCost(EKind::Bow, Path, NewTier); }

	inline const TCHAR* PathName(EKind Kind, EPath Path)
	{
		switch (Kind)
		{
		case EKind::Cannon: return Path == EPath::Rapid ? TEXT("Nachladen") : TEXT("Sprengkraft");
		case EKind::Frost: return Path == EPath::Rapid ? TEXT("Eisregen") : TEXT("Tiefkühlung");
		case EKind::Mint: return Path == EPath::Rapid ? TEXT("Münzpresse") : TEXT("Goldader");
		default: return Path == EPath::Rapid ? TEXT("Schnellfeuer") : TEXT("Durchschlag");
		}
	}
	inline const TCHAR* PathName(EPath Path) { return PathName(EKind::Bow, Path); }

	inline const TCHAR* UpgradeName(EKind Kind, EPath Path, int32 NewTier)
	{
		static const TCHAR* Names[4][2][4] = {
			{ { TEXT(""), TEXT("Leichter Bogen"), TEXT("Doppelschuss"), TEXT("Dauerfeuer") }, { TEXT(""), TEXT("Scharfe Spitzen"), TEXT("Feuerpfeile"), TEXT("Sprengspitzen") } },
			{ { TEXT(""), TEXT("Schnellere Ladung"), TEXT("Gut geölt"), TEXT("Doppelrohr") }, { TEXT(""), TEXT("Schwere Kugeln"), TEXT("Brandsatz"), TEXT("Mörser") } },
			{ { TEXT(""), TEXT("Kühle Brise"), TEXT("Eisschauer"), TEXT("Schneesturm") }, { TEXT(""), TEXT("Klirrende Kälte"), TEXT("Frostbiss"), TEXT("Eisblock") } },
			{ { TEXT(""), TEXT("Schnelle Hände"), TEXT("Zweite Presse"), TEXT("Münzfluss") }, { TEXT(""), TEXT("Feines Gold"), TEXT("Reiche Ader"), TEXT("Schatzkammer") } },
		};
		return Names[FMath::Clamp(int32(Kind), 0, 3)][Path == EPath::Rapid ? 0 : 1][FMath::Clamp(NewTier, 0, MaxTier)];
	}
	inline const TCHAR* UpgradeName(EPath Path, int32 NewTier) { return UpgradeName(EKind::Bow, Path, NewTier); }

	inline const TCHAR* UpgradeText(EKind Kind, EPath Path, int32 NewTier)
	{
		static const TCHAR* Texts[4][2][4] = {
			{ { TEXT(""), TEXT("+25 % Feuerrate"), TEXT("Zwei Pfeile pro Schuss"), TEXT("Doppelt so schnell, zwei Pfeile") }, { TEXT(""), TEXT("+60 % Schaden, +10 % Reichweite"), TEXT("Brennen und Durchschlag 1"), TEXT("Explosion bei Treffer, Durchschlag 2") } },
			{ { TEXT(""), TEXT("+25 % Feuerrate"), TEXT("Noch einmal 20 % schneller"), TEXT("Zwei Kugeln hintereinander, Feuerrate +40 %") }, { TEXT(""), TEXT("Größerer Radius, +30 % Schaden"), TEXT("+60 % Explosionsschaden, Brennen"), TEXT("Radius +50 %, +50 % Schaden, +15 % Reichweite") } },
			{ { TEXT(""), TEXT("+30 % Feuerrate"), TEXT("Zwei Eisbolzen pro Schuss"), TEXT("+60 % Feuerrate, +15 % Reichweite") }, { TEXT(""), TEXT("Stärker und länger gebremst"), TEXT("Friert mit 12 % Chance für 1,6 s ein"), TEXT("Friert mit 25 % Chance für 2,2 s ein, doppelter Schaden") } },
			{ { TEXT(""), TEXT("Auszahlung 20 % schneller"), TEXT("Auszahlung 40 % schneller"), TEXT("Auszahlung fast doppelt so schnell") }, { TEXT(""), TEXT("+70 % Gold je Auszahlung"), TEXT("+170 % Gold je Auszahlung"), TEXT("Etwa fünfmal so viel Gold je Auszahlung") } },
		};
		return Texts[FMath::Clamp(int32(Kind), 0, 3)][Path == EPath::Rapid ? 0 : 1][FMath::Clamp(NewTier, 0, MaxTier)];
	}
	inline const TCHAR* UpgradeText(EPath Path, int32 NewTier) { return UpgradeText(EKind::Bow, Path, NewTier); }

	inline const TCHAR* TargetName(ETarget Mode)
	{
		switch (Mode)
		{
		case ETarget::Strong: return TEXT("Stärkster");
		case ETarget::Close: return TEXT("Nächster");
		default: return TEXT("Erster");
		}
	}

	/** Darf der Weg um eine Stufe weiter? Ein Weg bis 3, der andere nur bis 2. */
	inline bool CanUpgrade(int32 TierRapid, int32 TierPower, EPath Path)
	{
		const int32 Own = Path == EPath::Rapid ? TierRapid : TierPower;
		const int32 Other = Path == EPath::Rapid ? TierPower : TierRapid;
		if (Own >= MaxTier)
		{
			return false;
		}
		return Other >= MaxTier ? Own < MaxSecondaryTier : true;
	}

	/** Alle Werte aus der Grundausführung und den beiden Wegen. */
	inline FStats Resolve(EKind Kind, int32 TierRapid, int32 TierPower)
	{
		FStats S;
		TierRapid = FMath::Clamp(TierRapid, 0, MaxTier);
		TierPower = FMath::Clamp(TierPower, 0, MaxTier);
		switch (Kind)
		{
		case EKind::Cannon:
			S.Range = 2100.f; S.Damage = 22.f; S.Interval = 3.3f; S.Speed = 3800.f; S.Gravity = 0.9f;
			S.ExplosionRadius = 240.f; S.ExplosionDamage = 62.f;
			if (TierRapid >= 1) { S.Interval *= 0.8f; }
			if (TierRapid >= 2) { S.Interval *= 0.85f; }
			if (TierRapid >= 3) { S.Interval *= 0.6f; S.Arrows = 2; }
			if (TierPower >= 1) { S.ExplosionRadius *= 1.35f; S.ExplosionDamage *= 1.3f; S.Damage *= 1.3f; }
			if (TierPower >= 2) { S.ExplosionDamage *= 1.6f; S.BurnDps = 10.f; S.BurnDuration = 3.f; }
			if (TierPower >= 3) { S.ExplosionRadius *= 1.5f; S.ExplosionDamage *= 1.5f; S.Damage *= 1.5f; S.Range *= 1.15f; }
			break;
		case EKind::Frost:
			S.Range = 1600.f; S.Damage = 5.f; S.Interval = 1.1f; S.Speed = 5200.f; S.Gravity = 0.4f;
			S.SlowFactor = 0.55f; S.SlowDuration = 2.5f;
			if (TierRapid >= 1) { S.Interval *= 0.77f; }
			if (TierRapid >= 2) { S.Arrows = 2; }
			if (TierRapid >= 3) { S.Interval *= 0.62f; S.Range *= 1.15f; }
			if (TierPower >= 1) { S.SlowFactor = 0.4f; S.SlowDuration = 3.5f; }
			if (TierPower >= 2) { S.FreezeChance = 0.12f; S.FreezeDuration = 1.6f; }
			if (TierPower >= 3) { S.FreezeChance = 0.25f; S.FreezeDuration = 2.2f; S.Damage *= 2.f; S.SlowFactor = 0.3f; }
			break;
		case EKind::Mint:
			S.bShoots = false; S.Range = 0.f; S.Damage = 0.f; S.Interval = 8.f; S.PayoutInterval = 8.f; S.GoldPerPayout = 6;
			if (TierRapid >= 1) { S.PayoutInterval *= 0.8f; }
			if (TierRapid >= 2) { S.PayoutInterval *= 0.8f; }
			if (TierRapid >= 3) { S.PayoutInterval *= 0.7f; }
			if (TierPower >= 1) { S.GoldPerPayout = 10; }
			if (TierPower >= 2) { S.GoldPerPayout = 16; }
			if (TierPower >= 3) { S.GoldPerPayout = 32; }
			S.Interval = S.PayoutInterval;
			break;
		default:
			if (TierRapid >= 1) { S.Interval *= 0.8f; }
			if (TierRapid >= 2) { S.Arrows = 2; S.Interval *= 0.9f; }
			if (TierRapid >= 3) { S.Interval *= 0.55f; }
			if (TierPower >= 1) { S.Damage *= 1.6f; S.Range *= 1.1f; }
			if (TierPower >= 2) { S.BurnDps = 8.f; S.BurnDuration = 3.f; S.Pierce = 1; }
			if (TierPower >= 3) { S.ExplosionRadius = 240.f; S.ExplosionDamage = 0.9f * S.Damage; S.Pierce = 2; S.Damage *= 1.25f; }
			break;
		}
		return S;
	}
	inline FStats Resolve(int32 TierRapid, int32 TierPower) { return Resolve(EKind::Bow, TierRapid, TierPower); }

	/** Schüsse pro Sekunde (alle Pfeile zusammen), als Maß für die Stärke. */
	inline float ArrowsPerSecond(const FStats& S) { return float(S.Arrows) / FMath::Max(S.Interval, 0.05f); }
	/** Gold pro Sekunde eines Münzturms (während der Wellen). */
	inline float GoldPerSecond(const FStats& S) { return S.PayoutInterval > 0.f ? float(S.GoldPerPayout) / S.PayoutInterval : 0.f; }

	inline int32 SpentGold(EKind Kind, int32 TierRapid, int32 TierPower)
	{
		int32 Total = BuildCost(Kind);
		for (int32 Tier = 1; Tier <= TierRapid; ++Tier) { Total += UpgradeCost(Kind, EPath::Rapid, Tier); }
		for (int32 Tier = 1; Tier <= TierPower; ++Tier) { Total += UpgradeCost(Kind, EPath::Power, Tier); }
		return Total;
	}

	inline int32 SellValue(EKind Kind, int32 TierRapid, int32 TierPower) { return FMath::RoundToInt(float(SpentGold(Kind, TierRapid, TierPower)) * SellRatio); }

	/** Turmplätze einer Burgstufe: zwei je Tor, links und rechts neben dem Anmarschweg, vor der Mauer. */
	inline TArray<FVector2D> SitesForSide(int32 Side)
	{
		const double Y = LALayout::GateY(Side);
		return { FVector2D(-7650.0, Y - 440.0), FVector2D(-7650.0, Y + 440.0) };
	}
}
