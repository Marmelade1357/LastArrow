#include "LABuildRunCommandlet.h"
#include "LAAssetUtils.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Arrows/LAArrowDefinition.h"
#include "Arrows/LAUpgradeDefinition.h"
#include "Data/LADuckTypeData.h"
#include "Run/LARunTypes.h"
#include "Meta/LAMetaTypes.h"

namespace
{
	template <typename T>
	T* FindOrCreate(const FString& Folder, const FString& Name)
	{
		const FString Path = Folder + Name;
		if (T* Existing = LoadObject<T>(nullptr, *(Path + TEXT(".") + Name), nullptr, LOAD_Quiet | LOAD_NoWarn))
		{
			return Existing;
		}
		UPackage* Package = CreatePackage(*Path);
		T* Asset = NewObject<T>(Package, *Name, RF_Public | RF_Standalone);
		FAssetRegistryModule::AssetCreated(Asset);
		return Asset;
	}

	FLAStatModifier Mod(ELAStat Stat, ELAStatOp Op, float Value, int32 Required = 0)
	{
		FLAStatModifier M;
		M.Stat = Stat;
		M.Op = Op;
		M.Value = Value;
		M.RequiredStatus = Required;
		return M;
	}

	const FString DuckFolder = TEXT("/Game/LastArrow/Data/Ducks/");
	const FString ArrowFolder = TEXT("/Game/LastArrow/Data/Arrows/");
	const FString UpgradeFolder = TEXT("/Game/LastArrow/Data/Upgrades/");
	const FString RunFolder = TEXT("/Game/LastArrow/Data/Runs/");

	ULAArrowDefinition* Arrow(const TCHAR* Name)
	{
		const FString Asset = FString(TEXT("DA_Arrow_")) + Name;
		return LoadObject<ULAArrowDefinition>(nullptr, *(ArrowFolder + Asset + TEXT(".") + Asset));
	}

	ULADuckTypeData* Duck(const TCHAR* Name)
	{
		const FString Asset = FString(TEXT("DA_Duck_")) + Name;
		return LoadObject<ULADuckTypeData>(nullptr, *(DuckFolder + Asset + TEXT(".") + Asset));
	}
}

int32 ULABuildRunCommandlet::Main(const FString& Params)
{
	// ---------------------------------------------------------------- Koboldarten
	ULADuckTypeData* Standard = Duck(TEXT("Standard"));
	if (!Standard)
	{
		UE_LOG(LAAsset::LogLAAsset, Error, TEXT("DA_Duck_Standard fehlt"));
		return 3;
	}
	struct FKobold
	{
		const TCHAR* Name; const TCHAR* Title; float Health; float Speed; int32 Steal; float StructDamage; float Interval;
		FLinearColor Tint; float Scale; int32 KillGold; int32 Rank;
		float Shield; float Heal; float StandOff; float BlastRadius; float BlastDamage; float Fuse = 0.f; float FuseDamage = 0.f;
	};
	const FKobold Kobolds[] = {
		{ TEXT("Shield"),    TEXT("Schildkobold"),      140.f, 300.f, 25, 10.f, 1.f,  FLinearColor(0.14f, 0.2f, 0.22f), 1.1f, 5,  0, 0.35f, 0.f,  0.f,   0.f,   0.f },
		{ TEXT("Healer"),    TEXT("Heilerkobold"),       70.f, 320.f, 15,  4.f, 1.f,  FLinearColor(0.2f, 0.34f, 0.2f),  0.95f, 6, 0, 1.f,   12.f, 0.f,   0.f,   0.f },
		{ TEXT("Archer"),    TEXT("Bogenkobold"),        60.f, 330.f, 20,  9.f, 2.0f, FLinearColor(0.28f, 0.3f, 0.06f), 0.95f, 4, 0, 1.f,   0.f,  900.f, 0.f,   0.f },
		{ TEXT("Thief"),     TEXT("Goldräuber"),         45.f, 520.f, 70,  4.f, 1.f,  FLinearColor(0.42f, 0.34f, 0.04f), 0.85f, 8, 0, 1.f,  0.f,  0.f,   0.f,   0.f },
		{ TEXT("Explosive"), TEXT("Sprengkobold"),       80.f, 380.f, 15, 10.f, 1.f,  FLinearColor(0.36f, 0.1f, 0.03f), 1.05f, 6, 0, 1.f,   0.f,  0.f,   450.f, 90.f, 1.2f, 320.f },
		// Sturmbock: klein, sehr schnell und etwas zäh (180 statt 420: ein Rudel war mit dem Basis-Pfeil kaum zu halten); kommt in Rudeln, die auf einen Weg stürmen
		{ TEXT("Charger"),   TEXT("Sturmbock"),         180.f, 600.f, 40, 32.f, 1.1f, FLinearColor(0.34f, 0.1f, 0.08f), 0.88f, 14, 0, 0.7f,  0.f,  0.f,   0.f,   0.f },
		// Frostzauberer: bleibt weit vor dem Tor stehen und friert von dort aus Türme ein (Daten dafür unten)
		{ TEXT("FrostMage"), TEXT("Frostzauberer"),     110.f, 240.f, 20,  5.f, 1.f,  FLinearColor(0.18f, 0.42f, 0.78f), 1.0f, 25, 0, 1.f,   0.f,  1500.f, 0.f,   0.f },
		{ TEXT("Elite"),     TEXT("Koboldhauptmann"),   400.f, 330.f, 60, 25.f, 1.f,  FLinearColor(0.22f, 0.08f, 0.3f), 1.5f, 25, 1, 0.6f,  0.f,  0.f,   0.f,   0.f },
		{ TEXT("King"),      TEXT("Koboldkönig"),      2500.f, 280.f, 150, 45.f, 1.2f, FLinearColor(0.34f, 0.03f, 0.05f), 2.2f, 200, 2, 0.5f, 0.f,  0.f,   0.f,   0.f },
		// Nebelsumpf (Architektur 8.20): gleiche Verhaltensbäume, eigene Werte und eigenes Aussehen
		{ TEXT("SwampCrawler"), TEXT("Sumpfkriecher"),   240.f, 210.f, 20, 16.f, 1.1f, FLinearColor(0.08f, 0.2f, 0.06f),  1.15f, 6,  0, 0.8f,  0.f,  0.f,    0.f,   0.f },
		{ TEXT("FrogRider"),    TEXT("Froschreiter"),     55.f, 580.f, 30,  5.f, 1.f,  FLinearColor(0.05f, 0.32f, 0.16f), 0.88f, 6,  0, 1.f,   0.f,  0.f,    0.f,   0.f },
		{ TEXT("Spitter"),      TEXT("Giftspucker"),      55.f, 300.f, 15, 10.f, 2.1f, FLinearColor(0.32f, 0.42f, 0.04f), 0.95f, 6,  0, 1.f,   0.f,  1000.f, 0.f,   0.f },
		{ TEXT("Witch"),        TEXT("Moorhexe"),        130.f, 300.f, 20,  5.f, 1.f,  FLinearColor(0.22f, 0.08f, 0.32f), 1.0f,  8,  0, 1.f,   16.f, 0.f,    0.f,   0.f },
		{ TEXT("SwampCaptain"), TEXT("Sumpfhauptmann"),  520.f, 320.f, 60, 28.f, 1.f,  FLinearColor(0.1f, 0.24f, 0.12f),  1.55f, 28, 1, 0.55f, 0.f,  0.f,    0.f,   0.f },
		{ TEXT("SwampKing"),    TEXT("Moorkönig"),      3200.f, 270.f, 150, 50.f, 1.2f, FLinearColor(0.07f, 0.22f, 0.1f),  2.3f,  220, 2, 0.45f, 0.f, 0.f,    0.f,   0.f },
		// Neue Verhalten (Architektur 8.36): der Beschwörer ruft Verstärkung, der Tunnelgräber geht unter dem Tor durch
		{ TEXT("Summoner"),     TEXT("Beschwörer"),      170.f, 250.f, 20,  5.f, 2.0f, FLinearColor(0.45f, 0.05f, 0.3f),   1.1f,  18, 0, 1.f,   0.f,  900.f,  0.f,   0.f },
		{ TEXT("Digger"),       TEXT("Tunnelgräber"),    120.f, 340.f, 30,  8.f, 1.f,  FLinearColor(0.3f, 0.2f, 0.08f),    1.0f,  12, 0, 1.f,   0.f,  0.f,    0.f,   0.f },
		// Frostland: abgehärtet und gepanzert
		{ TEXT("IceBrute"),     TEXT("Eisbrecher"),      380.f, 230.f, 25, 30.f, 1.3f, FLinearColor(0.4f, 0.65f, 0.85f),   1.35f, 12, 0, 0.45f, 0.f,  0.f,    0.f,   0.f },
		{ TEXT("FrostCaptain"), TEXT("Frosthauptmann"),  640.f, 300.f, 60, 28.f, 1.f,  FLinearColor(0.5f, 0.75f, 0.95f),   1.55f, 30, 1, 0.55f, 0.f,  0.f,    0.f,   0.f },
		{ TEXT("FrostKing"),    TEXT("Frostkönig"),     3800.f, 260.f, 150, 50.f, 1.2f, FLinearColor(0.55f, 0.8f, 1.f),    2.3f,  240, 2, 0.45f, 0.f, 0.f,    0.f,   0.f },
		// Aschland: schnell und explosiv
		{ TEXT("EmberImp"),     TEXT("Funkenkobold"),     70.f, 560.f, 20,  8.f, 1.f,  FLinearColor(1.f, 0.35f, 0.05f),    0.85f, 6,  0, 1.f,   0.f,  0.f,    300.f, 30.f },
		{ TEXT("EmberBrute"),   TEXT("Magmabrocken"),    420.f, 220.f, 30, 30.f, 1.4f, FLinearColor(0.5f, 0.1f, 0.02f),    1.4f,  14, 0, 0.5f,  0.f,  0.f,    450.f, 60.f },
		{ TEXT("EmberCaptain"), TEXT("Aschehauptmann"),  680.f, 310.f, 60, 30.f, 1.f,  FLinearColor(0.7f, 0.2f, 0.05f),    1.55f, 32, 1, 0.55f, 0.f,  0.f,    0.f,   0.f },
		{ TEXT("EmberKing"),    TEXT("Aschkönig"),      4400.f, 260.f, 150, 55.f, 1.2f, FLinearColor(0.9f, 0.25f, 0.02f),  2.35f, 260, 2, 0.4f,  0.f,  0.f,    0.f,   0.f },
	};
	for (const FKobold& K : Kobolds)
	{
		ULADuckTypeData* Data = FindOrCreate<ULADuckTypeData>(DuckFolder, FString(TEXT("DA_Duck_")) + K.Name);
		Data->DuckClass = Standard->DuckClass;
		Data->StateTree = Standard->StateTree;
		Data->DisplayName = FText::FromString(K.Title);
		Data->MaxHealth = K.Health;
		Data->WalkSpeed = K.Speed;
		Data->StealAmount = K.Steal;
		Data->StructureDamage = K.StructDamage;
		Data->AttackInterval = K.Interval;
		Data->BodyTint = K.Tint;
		Data->BodyScale = K.Scale;
		Data->KillGold = K.KillGold;
		Data->Rank = K.Rank;
		Data->ShieldFrontFactor = K.Shield;
		Data->HealAmount = K.Heal;
		Data->AttackStandOff = K.StandOff;
		Data->DeathExplosionRadius = K.BlastRadius;
		Data->DeathExplosionStructureDamage = K.BlastDamage;
		Data->FuseTime = K.Fuse;
		// Laufart je Art (X Schrittweite, Y Armschwung, Z Hüpfen): Tanks stampfen, Läufer schwingen weit, Diebe schleichen, Schützen stehen ruhig
		FVector Gait = FVector::OneVector;
		const FString Key(K.Name);
		if (Key == TEXT("Shield")) { Gait = FVector(0.8, 0.5, 1.0); }
		else if (Key == TEXT("Charger")) { Gait = FVector(1.4, 1.5, 0.8); }
		else if (Key == TEXT("FrostMage")) { Gait = FVector(0.8, 0.7, 0.9); }
		else if (Key == TEXT("Healer")) { Gait = FVector(0.8, 0.7, 0.9); }
		else if (Key == TEXT("Archer")) { Gait = FVector(0.9, 0.55, 0.8); }
		else if (Key == TEXT("Thief")) { Gait = FVector(1.15, 0.45, 0.45); }
		else if (Key == TEXT("Explosive")) { Gait = FVector(1.0, 1.5, 1.2); }
		else if (Key == TEXT("Elite")) { Gait = FVector(0.9, 1.0, 1.35); }
		else if (Key == TEXT("King")) { Gait = FVector(0.7, 0.8, 1.9); }
		else if (Key == TEXT("SwampCrawler")) { Gait = FVector(0.75, 0.7, 1.6); }
		else if (Key == TEXT("FrogRider")) { Gait = FVector(1.35, 1.3, 1.5); }
		else if (Key == TEXT("Spitter")) { Gait = FVector(0.9, 0.55, 0.8); }
		else if (Key == TEXT("Witch")) { Gait = FVector(0.8, 0.7, 0.9); }
		else if (Key == TEXT("SwampCaptain")) { Gait = FVector(0.9, 1.0, 1.35); }
		else if (Key == TEXT("SwampKing")) { Gait = FVector(0.7, 0.8, 1.9); }
		Data->AnimTweaks = Gait;
		Data->FuseBlastDamage = K.FuseDamage;
		if (Key == TEXT("Summoner"))
		{
			Data->SummonType = Standard;
			Data->SummonInterval = 8.f;
			Data->SummonCount = 2;
			Data->SummonLimit = 6;
		}
		if (Key == TEXT("Digger"))
		{
			Data->DigStartDistance = 450.f;
			Data->DigTime = 3.f;
		}
		if (Key == TEXT("FrostMage"))
		{
			Data->TowerFreezeRange = 3600.f;   // weiter als jeder Turm schießt
			Data->TowerFreezeInterval = 6.f;
			Data->TowerFreezeDuration = 9.f;
		}
		if (!LAAsset::Save(Data))
		{
			return 4;
		}
		UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Kobold: %s"), K.Name);
	}
	// Zubehör: daran erkennt man die Koboldart
	struct FPropSet { const TCHAR* Name; TArray<ELAKoboldProp> Props; };
	TArray<FPropSet> PropSets;
	PropSets.Add({ TEXT("Standard"), { ELAKoboldProp::Club } });
	PropSets.Add({ TEXT("Speed"), { ELAKoboldProp::Club } });
	PropSets.Add({ TEXT("Tank"), { ELAKoboldProp::Club, ELAKoboldProp::ShoulderPads } });
	PropSets.Add({ TEXT("Berserker"), { ELAKoboldProp::Axe, ELAKoboldProp::Mohawk } });
	PropSets.Add({ TEXT("Shield"), { ELAKoboldProp::Club, ELAKoboldProp::Shield } });
	PropSets.Add({ TEXT("Healer"), { ELAKoboldProp::Staff } });
	PropSets.Add({ TEXT("Charger"), { ELAKoboldProp::ShoulderPads, ELAKoboldProp::Mohawk } });
	PropSets.Add({ TEXT("FrostMage"), { ELAKoboldProp::Staff, ELAKoboldProp::Cape } });
	PropSets.Add({ TEXT("Archer"), { ELAKoboldProp::Bow } });
	PropSets.Add({ TEXT("Thief"), { ELAKoboldProp::Club, ELAKoboldProp::Sack } });
	PropSets.Add({ TEXT("Explosive"), { ELAKoboldProp::Club, ELAKoboldProp::BombBarrel } });
	PropSets.Add({ TEXT("Elite"), { ELAKoboldProp::Axe, ELAKoboldProp::HornedHelmet, ELAKoboldProp::ShoulderPads } });
	PropSets.Add({ TEXT("King"), { ELAKoboldProp::Axe, ELAKoboldProp::Crown, ELAKoboldProp::Cape, ELAKoboldProp::ShoulderPads } });
	PropSets.Add({ TEXT("SwampCrawler"), { ELAKoboldProp::Club, ELAKoboldProp::ShoulderPads } });
	PropSets.Add({ TEXT("FrogRider"), { ELAKoboldProp::Spear } });
	PropSets.Add({ TEXT("Spitter"), { ELAKoboldProp::Bow } });
	PropSets.Add({ TEXT("Witch"), { ELAKoboldProp::Staff, ELAKoboldProp::Cape } });
	PropSets.Add({ TEXT("SwampCaptain"), { ELAKoboldProp::Axe, ELAKoboldProp::HornedHelmet, ELAKoboldProp::ShoulderPads } });
	PropSets.Add({ TEXT("SwampKing"), { ELAKoboldProp::Axe, ELAKoboldProp::PaperCrown, ELAKoboldProp::Cape, ELAKoboldProp::ShoulderPads } });
	PropSets.Add({ TEXT("Summoner"), { ELAKoboldProp::Staff, ELAKoboldProp::Cape, ELAKoboldProp::HornedHelmet } });
	PropSets.Add({ TEXT("Digger"), { ELAKoboldProp::Axe, ELAKoboldProp::Sack } });
	PropSets.Add({ TEXT("IceBrute"), { ELAKoboldProp::Club, ELAKoboldProp::ShoulderPads, ELAKoboldProp::HornedHelmet } });
	PropSets.Add({ TEXT("FrostCaptain"), { ELAKoboldProp::Axe, ELAKoboldProp::HornedHelmet, ELAKoboldProp::ShoulderPads, ELAKoboldProp::Cape } });
	PropSets.Add({ TEXT("FrostKing"), { ELAKoboldProp::Axe, ELAKoboldProp::Crown, ELAKoboldProp::Cape, ELAKoboldProp::ShoulderPads } });
	PropSets.Add({ TEXT("EmberImp"), { ELAKoboldProp::Club, ELAKoboldProp::Mohawk } });
	PropSets.Add({ TEXT("EmberBrute"), { ELAKoboldProp::Club, ELAKoboldProp::ShoulderPads, ELAKoboldProp::HornedHelmet } });
	PropSets.Add({ TEXT("EmberCaptain"), { ELAKoboldProp::Axe, ELAKoboldProp::HornedHelmet, ELAKoboldProp::ShoulderPads } });
	PropSets.Add({ TEXT("EmberKing"), { ELAKoboldProp::Axe, ELAKoboldProp::Crown, ELAKoboldProp::Cape, ELAKoboldProp::ShoulderPads, ELAKoboldProp::Mohawk } });
	for (const FPropSet& P : PropSets)
	{
		if (ULADuckTypeData* Data = Duck(P.Name))
		{
			Data->Props = P.Props;
			LAAsset::Save(Data);
		}
	}
	// Laufart der Grundarten (siehe Kobold-Tabelle oben): Tanks stampfen, Läufer schwingen weit, Berserker wippen wild
	struct FGait { const TCHAR* Name; FVector Tweaks; };
	const FGait Gaits[] = { { TEXT("Standard"), FVector(1.0, 1.0, 1.0) }, { TEXT("Tank"), FVector(0.75, 0.7, 1.7) }, { TEXT("Speed"), FVector(1.4, 1.35, 0.7) }, { TEXT("Berserker"), FVector(1.2, 1.6, 1.3) } };
	for (const FGait& Gait : Gaits)
	{
		if (ULADuckTypeData* Data = Duck(Gait.Name))
		{
			Data->AnimTweaks = Gait.Tweaks;
			LAAsset::Save(Data);
		}
	}
	// Schaden am Herz beim Plündern
	const TPair<const TCHAR*, float> HeartDamage[] = { { TEXT("Shield"), 10.f }, { TEXT("Healer"), 6.f }, { TEXT("Charger"), 18.f }, { TEXT("FrostMage"), 5.f }, { TEXT("Archer"), 4.f }, { TEXT("Thief"), 5.f },
		{ TEXT("Explosive"), 15.f }, { TEXT("Elite"), 15.f }, { TEXT("King"), 40.f }, { TEXT("Standard"), 10.f }, { TEXT("Tank"), 14.f },
		{ TEXT("Speed"), 6.f }, { TEXT("Berserker"), 15.f }, { TEXT("SwampCrawler"), 14.f }, { TEXT("FrogRider"), 6.f }, { TEXT("Spitter"), 5.f },
		{ TEXT("Witch"), 5.f }, { TEXT("SwampCaptain"), 18.f }, { TEXT("SwampKing"), 45.f },
		{ TEXT("Summoner"), 5.f }, { TEXT("Digger"), 8.f }, { TEXT("IceBrute"), 16.f }, { TEXT("FrostCaptain"), 18.f }, { TEXT("FrostKing"), 45.f },
		{ TEXT("EmberImp"), 8.f }, { TEXT("EmberBrute"), 16.f }, { TEXT("EmberCaptain"), 18.f }, { TEXT("EmberKing"), 50.f } };
	for (const TPair<const TCHAR*, float>& H : HeartDamage)
	{
		if (ULADuckTypeData* Data = Duck(H.Key))
		{
			Data->HeartDamage = H.Value;
			LAAsset::Save(Data);
		}
	}
	// Die vier bestehenden Arten bekommen Namen und Kill-Gold
	struct FExisting { const TCHAR* Name; const TCHAR* Title; int32 KillGold; };
	const FExisting Existing[] = {
		{ TEXT("Standard"), TEXT("Kobold"), 3 }, { TEXT("Tank"), TEXT("Tankkobold"), 8 },
		{ TEXT("Speed"), TEXT("Läuferkobold"), 4 }, { TEXT("Berserker"), TEXT("Berserker"), 7 } };
	for (const FExisting& E : Existing)
	{
		if (ULADuckTypeData* Data = Duck(E.Name))
		{
			Data->DisplayName = FText::FromString(E.Title);
			Data->KillGold = E.KillGold;
			LAAsset::Save(Data);
		}
	}

	// ---------------------------------------------------------------- Upgrades
	struct FUpgrade
	{
		const TCHAR* Name; const TCHAR* Title; const TCHAR* Text; ELARarity Rarity; ELAUpgradeScope Scope; const TCHAR* Target;
		int32 Cost; int32 Stacks; FLAStatModifier Modifier; const TCHAR* Flag;
	};
	const int32 Slowed = int32(ELATargetStatus::Slowed);
	const int32 Frozen = int32(ELATargetStatus::Frozen);
	const int32 Bleeding = int32(ELATargetStatus::Bleeding);
	const int32 Burning = int32(ELATargetStatus::Burning);
	const ELAUpgradeScope Bow = ELAUpgradeScope::Bow;
	const ELAUpgradeScope Arr = ELAUpgradeScope::Arrow;
	const ELAUpgradeScope Glob = ELAUpgradeScope::Global;
	const FUpgrade Upgrades[] = {
		// Bogen
		{ TEXT("Damage"),      TEXT("Schärfere Spitzen"),   TEXT("+10 % Schaden"),                 ELARarity::Common,   Bow, nullptr, 80, 5, Mod(ELAStat::Damage, ELAStatOp::Increase, 0.10f), nullptr },
		{ TEXT("AttackSpeed"), TEXT("Schnellfeuer"),        TEXT("+15 % Angriffstempo"),           ELARarity::Common,   Bow, nullptr, 90, 5, Mod(ELAStat::AttackSpeed, ELAStatOp::Increase, 0.15f), nullptr },
		{ TEXT("Crit"),        TEXT("Scharfes Auge"),       TEXT("+10 % Krit-Chance (Krit = doppelter Schaden)"), ELARarity::Uncommon, Bow, nullptr, 100, 5, Mod(ELAStat::CritChance, ELAStatOp::Add, 0.10f), nullptr },
		{ TEXT("CritDamage"),  TEXT("Todesstoß"),           TEXT("+25 % Krit-Schaden"),            ELARarity::Rare,     Bow, nullptr, 140, 3, Mod(ELAStat::CritMultiplier, ELAStatOp::Add, 0.25f), nullptr },
		{ TEXT("ArrowSpeed"),  TEXT("Straffere Sehne"),     TEXT("+20 % Pfeilgeschwindigkeit"),    ELARarity::Common,   Bow, nullptr, 70, 4, Mod(ELAStat::ProjectileSpeed, ELAStatOp::Increase, 0.20f), nullptr },
		{ TEXT("Range"),       TEXT("Weitschuss"),          TEXT("+10 % Reichweite"),              ELARarity::Common,   Bow, nullptr, 70, 4, Mod(ELAStat::Range, ELAStatOp::Increase, 0.10f), nullptr },
		{ TEXT("ExtraArrow"),  TEXT("Doppelpfeil"),         TEXT("+1 Pfeil pro Schuss"),           ELARarity::Rare,     Bow, nullptr, 220, 2, Mod(ELAStat::ProjectileCount, ELAStatOp::Add, 1.f), nullptr },
		{ TEXT("ElementDamage"), TEXT("Elementarkraft"),    TEXT("+20 % Schaden von Feuer und Blutung"), ELARarity::Uncommon, Bow, nullptr, 110, 4, Mod(ELAStat::DotDamage, ELAStatOp::Increase, 0.20f), nullptr },
		{ TEXT("StatusDuration"), TEXT("Lange Wirkung"),    TEXT("+25 % Dauer aller Status-Effekte"), ELARarity::Uncommon, Bow, nullptr, 100, 3, Mod(ELAStat::StatusDuration, ELAStatOp::Increase, 0.25f), nullptr },
		// Synergien
		{ TEXT("FrozenShatter"), TEXT("Eisbrecher"),        TEXT("Doppelter Schaden gegen gefrorene Gegner"), ELARarity::Epic, Bow, nullptr, 260, 1, Mod(ELAStat::Damage, ELAStatOp::More, 1.0f, Frozen), nullptr },
		{ TEXT("ColdCrit"),    TEXT("Kältezittern"),        TEXT("+35 % Schaden gegen verlangsamte Gegner"), ELARarity::Rare, Bow, nullptr, 170, 2, Mod(ELAStat::Damage, ELAStatOp::More, 0.35f, Slowed), nullptr },
		{ TEXT("BleedHunter"), TEXT("Blutjäger"),           TEXT("+50 % Schaden gegen blutende Gegner"), ELARarity::Rare, Bow, nullptr, 180, 2, Mod(ELAStat::Damage, ELAStatOp::More, 0.5f, Bleeding), nullptr },
		{ TEXT("BurnHunter"),  TEXT("Brandjäger"),          TEXT("+40 % Schaden gegen brennende Gegner"), ELARarity::Rare, Bow, nullptr, 170, 2, Mod(ELAStat::Damage, ELAStatOp::More, 0.4f, Burning), nullptr },
		// Pfeil-spezifisch
		{ TEXT("RicochetPlus"), TEXT("Querschläger"),       TEXT("+1 Abpraller"),                  ELARarity::Rare,     Arr, TEXT("Ricochet"), 180, 3, Mod(ELAStat::RicochetCount, ELAStatOp::Add, 1.f), nullptr },
		{ TEXT("RicochetDamage"), TEXT("Harter Abprall"),   TEXT("Abpraller verlieren weniger Schaden (+15 %)"), ELARarity::Uncommon, Arr, TEXT("Ricochet"), 120, 3, Mod(ELAStat::RicochetDamage, ELAStatOp::Increase, 0.15f), nullptr },
		{ TEXT("PiercePlus"),  TEXT("Bohrspitze"),          TEXT("+1 Durchschlag"),                ELARarity::Uncommon, Arr, TEXT("Piercing"), 120, 3, Mod(ELAStat::PierceCount, ELAStatOp::Add, 1.f), nullptr },
		{ TEXT("SplitPlus"),   TEXT("Mehr Splitter"),       TEXT("+1 Split-Pfeil"),                ELARarity::Rare,     Arr, TEXT("Split"), 160, 3, Mod(ELAStat::SplitCount, ELAStatOp::Add, 1.f), nullptr },
		{ TEXT("ExplosionRadius"), TEXT("Größere Sprengung"), TEXT("+25 % Explosionsradius"),      ELARarity::Uncommon, Arr, TEXT("Explosive"), 120, 4, Mod(ELAStat::ExplosionRadius, ELAStatOp::Increase, 0.25f), nullptr },
		{ TEXT("ExplosionDamage"), TEXT("Mehr Pulver"),     TEXT("+20 % Explosionsschaden"),       ELARarity::Uncommon, Arr, TEXT("Explosive"), 120, 4, Mod(ELAStat::ExplosionDamage, ELAStatOp::Increase, 0.20f), nullptr },
		{ TEXT("ChainPlus"),   TEXT("Längere Kette"),       TEXT("+1 Blitzsprung"),                ELARarity::Rare,     Arr, TEXT("Chain"), 170, 3, Mod(ELAStat::ChainJumps, ELAStatOp::Add, 1.f), nullptr },
		{ TEXT("ChainRange"),  TEXT("Weiter Blitz"),        TEXT("+30 % Reichweite der Kette"),    ELARarity::Uncommon, Arr, TEXT("Chain"), 110, 3, Mod(ELAStat::ChainRange, ELAStatOp::Increase, 0.30f), nullptr },
		// Global
		{ TEXT("KillGold"),    TEXT("Kopfgeld"),            TEXT("+20 % Gold pro Abschuss"),       ELARarity::Common,   Glob, nullptr, 90, 5, Mod(ELAStat::GoldFromKills, ELAStatOp::Increase, 0.20f), nullptr },
		{ TEXT("MoveSpeed"),   TEXT("Leichte Stiefel"),     TEXT("+8 % Bewegungstempo"),           ELARarity::Common,   Glob, nullptr, 70, 4, Mod(ELAStat::MoveSpeed, ELAStatOp::Increase, 0.08f), nullptr },
		{ TEXT("GoldMine"),    TEXT("Goldmine"),            TEXT("Baut eine Goldmine im Schlosshof: +5 Gold alle 6 s"), ELARarity::Uncommon, Glob, nullptr, 140, 3, Mod(ELAStat::GoldPerWave, ELAStatOp::Add, 0.f), TEXT("GoldMine") },
		{ TEXT("HeartMax"),    TEXT("Starkes Herz"),        TEXT("+25 maximale Lebenspunkte des Herzens (heilt den Zuwachs)"), ELARarity::Uncommon, Glob, nullptr, 120, 4, Mod(ELAStat::MaxHealth, ELAStatOp::Add, 25.f), nullptr },
		{ TEXT("HeartHeal"),   TEXT("Herzbalsam"),          TEXT("Heilt das Herz sofort um 40"),    ELARarity::Common, Glob, nullptr, 60, 99, Mod(ELAStat::HealPower, ELAStatOp::Add, 0.f), nullptr },
		{ TEXT("HeartRestore"), TEXT("Herzensfeuer"),       TEXT("Heilt das Herz sofort vollständig"), ELARarity::Rare, Glob, nullptr, 180, 99, Mod(ELAStat::HealPower, ELAStatOp::Add, 0.f), nullptr },
		// Legendär: neue Mechanik
		{ TEXT("ChainReaction"), TEXT("Kettenreaktion"),    TEXT("Stirbt ein Gegner durch eine Explosion, explodiert es an seiner Stelle erneut."), ELARarity::Legendary, Bow, nullptr, 300, 1, Mod(ELAStat::Damage, ELAStatOp::Add, 0.f), TEXT("ChainReaction") },
		{ TEXT("BurningBlast"), TEXT("Funkenflug"),         TEXT("Brennende Gegner explodieren beim Tod und setzen Nachbarn in Brand."), ELARarity::Legendary, Bow, nullptr, 300, 1, Mod(ELAStat::Damage, ELAStatOp::Add, 0.f), TEXT("BurningBlast") },
	};
	TArray<ULAUpgradeDefinition*> UpgradeAssets;
	for (const FUpgrade& U : Upgrades)
	{
		ULAUpgradeDefinition* Asset = FindOrCreate<ULAUpgradeDefinition>(UpgradeFolder, FString(TEXT("DA_Upgrade_")) + U.Name);
		Asset->DisplayName = FText::FromString(U.Title);
		Asset->Description = FText::FromString(U.Text);
		Asset->Rarity = U.Rarity;
		Asset->Scope = U.Scope;
		Asset->TargetArrow = U.Target ? Arrow(U.Target) : nullptr;
		Asset->ShopCost = U.Cost;
		Asset->MaxStacks = U.Stacks;
		Asset->Modifiers = { U.Modifier };
		Asset->GrantsFlag = U.Flag ? FName(U.Flag) : NAME_None;
		Asset->HealHeart = FString(U.Name) == TEXT("HeartHeal") ? 40.f : (FString(U.Name) == TEXT("HeartRestore") ? 99999.f : 0.f);
		if (Asset->HealHeart > 0.f)
		{
			Asset->Modifiers.Reset();   // reiner Sofort-Effekt
		}
		if (!LAAsset::Save(Asset))
		{
			return 5;
		}
		UpgradeAssets.Add(Asset);
	}
	UE_LOG(LAAsset::LogLAAsset, Display, TEXT("%d Upgrades"), UpgradeAssets.Num());

	// ---------------------------------------------------------------- Karten-Pool
	ULALootPool* Pool = FindOrCreate<ULALootPool>(RunFolder, TEXT("DA_Pool_Main"));
	Pool->Arrows.Reset();
	for (const TCHAR* Name : { TEXT("Piercing"), TEXT("Ricochet"), TEXT("Triple"), TEXT("Fire"), TEXT("Explosive"), TEXT("Split"), TEXT("Chain"), TEXT("Frost"), TEXT("Bleed"), TEXT("Magnet") })
	{
		Pool->Arrows.Add(Arrow(Name));
	}
	Pool->Upgrades.Reset();
	for (ULAUpgradeDefinition* Upgrade : UpgradeAssets)
	{
		Pool->Upgrades.Add(Upgrade);
	}
	if (!LAAsset::Save(Pool))
	{
		return 6;
	}

	// ---------------------------------------------------------------- Balancing-Tabelle
	ULABalanceData* BalanceAsset = FindOrCreate<ULABalanceData>(RunFolder, TEXT("DA_Balance"));
	BalanceAsset->ShopReserve = 0;   // das Herz ist das Leben, Gold ist nur Währung
	BalanceAsset->StartGold = 260;
	BalanceAsset->StartHeart = 150.f;
	BalanceAsset->GateHealth = 2500.f;
	BalanceAsset->HeartRegenPerFightStep = 10.f;
	if (!LAAsset::Save(BalanceAsset))
	{
		return 10;
	}

	// ---------------------------------------------------------------- Meta-Upgrades (dauerhaft)
	const FString MetaFolder = TEXT("/Game/LastArrow/Data/Meta/");
	struct FMeta { const TCHAR* Name; const TCHAR* Title; const TCHAR* Text; int32 Max; int32 Cost; float Growth; FLAStatModifier Modifier; const TCHAR* Unlock; };
	const FMeta Metas[] = {
		{ TEXT("UnlockRicochet"),  TEXT("Pfeil: Abprall"),    TEXT("Schaltet den Abprall-Pfeil frei"),    1, 60,  1.f, Mod(ELAStat::Damage, ELAStatOp::Add, 0.f), TEXT("Ricochet") },
		{ TEXT("UnlockExplosive"), TEXT("Pfeil: Sprengung"),  TEXT("Schaltet den Sprengpfeil frei"),      1, 80,  1.f, Mod(ELAStat::Damage, ELAStatOp::Add, 0.f), TEXT("Explosive") },
		{ TEXT("UnlockSplit"),     TEXT("Pfeil: Splitter"),   TEXT("Schaltet den Splitterpfeil frei"),    1, 80,  1.f, Mod(ELAStat::Damage, ELAStatOp::Add, 0.f), TEXT("Split") },
		{ TEXT("UnlockChain"),     TEXT("Pfeil: Kettenblitz"), TEXT("Schaltet den Kettenblitz-Pfeil frei"), 1, 120, 1.f, Mod(ELAStat::Damage, ELAStatOp::Add, 0.f), TEXT("Chain") },
		{ TEXT("UnlockBleed"),     TEXT("Pfeil: Blut"),       TEXT("Schaltet den Blutpfeil frei"),        1, 50,  1.f, Mod(ELAStat::Damage, ELAStatOp::Add, 0.f), TEXT("Bleed") },
		{ TEXT("UnlockMagnet"),    TEXT("Pfeil: Magnet"),     TEXT("Schaltet den Magnetpfeil frei"),      1, 60,  1.f, Mod(ELAStat::Damage, ELAStatOp::Add, 0.f), TEXT("Magnet") },
	};
	ULAMetaCatalog* Catalog = FindOrCreate<ULAMetaCatalog>(MetaFolder, TEXT("DA_Meta_Catalog"));
	Catalog->Upgrades.Reset();
	for (const FMeta& M : Metas)
	{
		ULAMetaUpgradeDefinition* Asset = FindOrCreate<ULAMetaUpgradeDefinition>(MetaFolder, FString(TEXT("DA_Meta_")) + M.Name);
		Asset->DisplayName = FText::FromString(M.Title);
		Asset->Description = FText::FromString(M.Text);
		Asset->MaxLevel = M.Max;
		Asset->BaseCost = M.Cost;
		Asset->CostGrowth = M.Growth;
		Asset->UnlocksArrow = M.Unlock ? Arrow(M.Unlock) : nullptr;
		Asset->ModifiersPerLevel.Reset();
		if (!M.Unlock)
		{
			Asset->ModifiersPerLevel.Add(M.Modifier);
		}
		if (!LAAsset::Save(Asset))
		{
			return 8;
		}
		Catalog->Upgrades.Add(Asset);
	}
	if (!LAAsset::Save(Catalog))
	{
		return 9;
	}
	UE_LOG(LAAsset::LogLAAsset, Display, TEXT("%d Meta-Upgrades"), Catalog->Upgrades.Num());

	// ---------------------------------------------------------------- Wellenplan "Verzauberter Wald"
	ULARunPlan* Plan = FindOrCreate<ULARunPlan>(RunFolder, TEXT("DA_Run_Forest"));
	Plan->AreaName = FText::FromString(TEXT("Verzauberter Wald"));
	Plan->MaxAlive = 24;
	Plan->Steps.Reset();

	auto Group = [](ULADuckTypeData* Type, int32 Count, float Delay, float Interval) {
		FLAWaveGroup G;
		G.Type = Type;
		G.Count = Count;
		G.StartDelay = Delay;
		G.Interval = Interval;
		return G;
	};
	auto Fight = [&](ELARunStepType Type, const TCHAR* Title, float Health, int32 Bonus, float Prep, std::initializer_list<FLAWaveGroup> Groups) {
		FLARunStep Step;
		Step.Type = Type;
		Step.Title = FText::FromString(Title);
		Step.HealthMultiplier = Health;
		Step.BonusGold = Bonus;
		Step.PrepTime = Prep;
		Step.Groups = TArray<FLAWaveGroup>(Groups);
		Plan->Steps.Add(Step);
	};
	auto WeatherOf = [&](ELAWeather Weather) { Plan->Steps.Last().Weather = Weather; };
	auto HardExtra = [&](std::initializer_list<FLAWaveGroup> Extra) { Plan->Steps.Last().HardGroups = TArray<FLAWaveGroup>(Extra); };
	auto Offers = [&](ELARunStepType Type, const TCHAR* Title, int32 Count) {
		FLARunStep Step;
		Step.Type = Type;
		Step.Title = FText::FromString(Title);
		Step.OfferCount = Count;
		Plan->Steps.Add(Step);
	};
	ULADuckTypeData* KStd = Duck(TEXT("Standard"));
	ULADuckTypeData* KTank = Duck(TEXT("Tank"));
	ULADuckTypeData* KRun = Duck(TEXT("Speed"));
	ULADuckTypeData* KBers = Duck(TEXT("Berserker"));
	ULADuckTypeData* KShield = Duck(TEXT("Shield"));
	ULADuckTypeData* KHeal = Duck(TEXT("Healer"));
	ULADuckTypeData* KArch = Duck(TEXT("Archer"));
	ULADuckTypeData* KThief = Duck(TEXT("Thief"));
	ULADuckTypeData* KBomb = Duck(TEXT("Explosive"));
	ULADuckTypeData* KElite = Duck(TEXT("Elite"));
	ULADuckTypeData* KKing = Duck(TEXT("King"));
	ULADuckTypeData* KCharge = Duck(TEXT("Charger"));
	ULADuckTypeData* KFrost = Duck(TEXT("FrostMage"));
	ULADuckTypeData* KSum = Duck(TEXT("Summoner"));
	ULADuckTypeData* KDig = Duck(TEXT("Digger"));
	// Vögel tragen diese Gruppe über das Feld und setzen sie vor deinem Tor ab
	auto Air = [&](FLAWaveGroup G) { G.bAirborne = true; return G; };

	// Wellen mit eigener Handschrift: die Lane-Zahl (0 Mitte, 1 Süd, 2 Nord) lenkt Gruppen auf einen Weg (Flankenangriffe)
	auto OnLane = [&](FLAWaveGroup G, int32 Lane) { G.Lane = Lane; return G; };
	Plan->MaxAlive = 30;
	Fight(ELARunStepType::Wave, TEXT("Welle 1: Späher"), 0.95f, 25, 12.f, { Group(KStd, 5, 0.f, 2.4f) });
	HardExtra({ Group(KRun, 2, 6.f, 2.5f) });
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Wave, TEXT("Welle 2: Läufer von Süden"), 0.95f, 30, 8.f, { Group(KStd, 6, 0.f, 2.0f), OnLane(Group(KRun, 3, 6.f, 2.4f), 1), OnLane(Air(Group(KStd, 2, 14.f, 4.f)), 0) });
	HardExtra({ Group(KShield, 2, 8.f, 3.f) });
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Wave, TEXT("Welle 3: Schildwall"), 1.0f, 40, 8.f, { Group(KStd, 6, 0.f, 1.9f), Group(KShield, 2, 5.f, 3.f), OnLane(Group(KRun, 2, 9.f, 3.f), 2), OnLane(Group(KCharge, 4, 12.f, 0.6f), 1) });
	WeatherOf(ELAWeather::Dusk);
	HardExtra({ Group(KBomb, 2, 10.f, 3.f) });
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Wave, TEXT("Welle 4: Bogenschützen und Brecher"), 1.1f, 55, 8.f, { Group(KStd, 7, 0.f, 1.6f), OnLane(Group(KTank, 2, 4.f, 5.f), 0), Group(KArch, 3, 6.f, 2.5f), Group(KFrost, 1, 10.f, 1.f), OnLane(Air(Group(KStd, 3, 16.f, 3.f)), 0) });
	WeatherOf(ELAWeather::Rain);
	HardExtra({ Group(KBers, 2, 10.f, 4.f) });
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Elite, TEXT("Elite: Koboldhauptmann"), 1.15f, 90, 8.f, { Group(KElite, 1, 0.f, 1.f), Group(KShield, 3, 3.f, 3.f), Group(KStd, 6, 3.f, 1.5f), Group(KHeal, 3, 6.f, 3.f), Group(KFrost, 2, 8.f, 3.f), OnLane(Group(KCharge, 5, 14.f, 0.5f), 2) });
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Wave, TEXT("Welle 5: Diebe und Sprenger"), 1.2f, 70, 10.f, { Group(KRun, 5, 0.f, 1.7f), Group(KThief, 3, 5.f, 3.f), Group(KBomb, 3, 8.f, 3.5f), Group(KShield, 3, 10.f, 3.f), OnLane(Group(KTank, 2, 14.f, 4.f), 0), OnLane(Group(KCharge, 5, 6.f, 0.5f), 1), OnLane(Group(KCharge, 4, 20.f, 0.5f), 2), OnLane(Air(Group(KBers, 2, 16.f, 4.f)), 0) });
	WeatherOf(ELAWeather::Fog);
	HardExtra({ Group(KElite, 1, 12.f, 1.f) });
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Wave, TEXT("Welle 6: Ansturm"), 1.3f, 90, 10.f, { Group(KStd, 10, 0.f, 1.3f), Group(KBers, 4, 6.f, 4.f), Group(KHeal, 3, 8.f, 3.f), Group(KShield, 4, 10.f, 2.5f), Group(KArch, 4, 13.f, 2.5f), Group(KFrost, 2, 12.f, 4.f), Group(KSum, 1, 9.f, 1.f), OnLane(Air(Group(KStd, 4, 18.f, 2.5f)), 0) });
	WeatherOf(ELAWeather::Rain);
	HardExtra({ Group(KTank, 2, 14.f, 5.f) });
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Wave, TEXT("Welle 7: Belagerung"), 1.4f, 100, 10.f, { OnLane(Group(KTank, 5, 0.f, 3.5f), 0), Group(KBomb, 5, 4.f, 3.f), Group(KArch, 5, 6.f, 2.2f), Group(KHeal, 3, 8.f, 3.f), Group(KThief, 3, 12.f, 3.f), Group(KFrost, 3, 10.f, 3.f), Group(KDig, 2, 6.f, 4.f), OnLane(Group(KCharge, 5, 16.f, 0.5f), 2) });
	WeatherOf(ELAWeather::Dusk);
	HardExtra({ Group(KElite, 1, 10.f, 1.f) });
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Elite, TEXT("Elite: Zwei Hauptmänner"), 1.45f, 120, 8.f, { Group(KElite, 2, 0.f, 6.f), Group(KBers, 4, 4.f, 3.f), Group(KHeal, 3, 6.f, 3.f), Group(KRun, 6, 10.f, 1.5f), Group(KFrost, 3, 8.f, 3.f), OnLane(Air(Group(KShield, 3, 14.f, 3.f)), 0) });
	WeatherOf(ELAWeather::Fog);
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Wave, TEXT("Welle 8: Sturmflut"), 1.55f, 130, 10.f, { Group(KRun, 10, 0.f, 1.1f), Group(KStd, 12, 3.f, 1.2f), Group(KBers, 5, 8.f, 3.f), Group(KThief, 4, 10.f, 2.5f), Group(KShield, 4, 12.f, 2.5f), OnLane(Group(KCharge, 5, 4.f, 0.5f), 1), OnLane(Group(KCharge, 5, 4.f, 0.5f), 2), Group(KFrost, 3, 12.f, 3.f) });
	WeatherOf(ELAWeather::Rain);
	HardExtra({ Group(KElite, 2, 12.f, 5.f) });
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Boss, TEXT("Boss: Koboldkönig"), 1.4f, 250, 12.f, { Group(KKing, 1, 0.f, 1.f), Group(KStd, 14, 4.f, 1.3f), Group(KElite, 3, 10.f, 7.f), Group(KHeal, 3, 14.f, 4.f), Group(KBomb, 4, 18.f, 3.f), Group(KFrost, 4, 8.f, 3.f), OnLane(Air(Group(KElite, 2, 20.f, 6.f)), 0) });
	WeatherOf(ELAWeather::Dusk);

	if (!LAAsset::Save(Plan))
	{
		return 7;
	}
	UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Run-Plan mit %d Schritten"), Plan->Steps.Num());

	// ---------------------------------------------------------------- Wellenplan "Nebelsumpf"
	Plan = FindOrCreate<ULARunPlan>(RunFolder, TEXT("DA_Run_Swamp"));
	Plan->AreaName = FText::FromString(TEXT("Nebelsumpf"));
	Plan->MaxAlive = 30;
	Plan->Steps.Reset();
	ULADuckTypeData* SCrawl = Duck(TEXT("SwampCrawler"));
	ULADuckTypeData* SFrog = Duck(TEXT("FrogRider"));
	ULADuckTypeData* SSpit = Duck(TEXT("Spitter"));
	ULADuckTypeData* SWitch = Duck(TEXT("Witch"));
	ULADuckTypeData* SCapt = Duck(TEXT("SwampCaptain"));
	ULADuckTypeData* SKing = Duck(TEXT("SwampKing"));
	if (!SCrawl || !SFrog || !SSpit || !SWitch || !SCapt || !SKing)
	{
		UE_LOG(LAAsset::LogLAAsset, Error, TEXT("Sumpf-Kobolde fehlen"));
		return 8;
	}
	Fight(ELARunStepType::Wave, TEXT("Welle 1: Schlammspäher"), 1.05f, 30, 12.f, { Group(KStd, 6, 0.f, 2.2f) });
	HardExtra({ Group(SFrog, 2, 6.f, 2.5f) });
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Wave, TEXT("Welle 2: Froschreiter"), 1.1f, 40, 8.f, { Group(KStd, 5, 0.f, 2.0f), OnLane(Group(SFrog, 4, 5.f, 2.2f), 1) });
	HardExtra({ Group(KShield, 2, 8.f, 3.f) });
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Wave, TEXT("Welle 3: Kriecher im Nebel"), 1.2f, 55, 8.f, { Group(KStd, 6, 0.f, 1.8f), OnLane(Group(SCrawl, 3, 4.f, 4.f), 0), Group(SSpit, 2, 8.f, 3.f), OnLane(Group(KCharge, 4, 12.f, 0.6f), 1) });
	WeatherOf(ELAWeather::Fog);
	HardExtra({ Group(KBomb, 2, 10.f, 3.f) });
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Wave, TEXT("Welle 4: Giftregen"), 1.3f, 70, 8.f, { Group(KStd, 8, 0.f, 1.5f), Group(SSpit, 4, 5.f, 2.5f), OnLane(Group(SFrog, 3, 8.f, 2.5f), 2), OnLane(Group(SCrawl, 2, 10.f, 4.f), 0), Group(KFrost, 1, 10.f, 1.f), Group(KDig, 2, 6.f, 4.f), OnLane(Air(Group(KStd, 3, 14.f, 3.f)), 0) });
	WeatherOf(ELAWeather::Rain);
	HardExtra({ Group(KBers, 2, 10.f, 4.f) });
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Elite, TEXT("Elite: Sumpfhauptmann"), 1.35f, 110, 8.f, { Group(SCapt, 1, 0.f, 1.f), Group(SWitch, 2, 3.f, 3.f), Group(SCrawl, 3, 4.f, 4.f), Group(KStd, 6, 3.f, 1.5f) });
	WeatherOf(ELAWeather::Fog);
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Wave, TEXT("Welle 5: Moorhexen"), 1.45f, 90, 10.f, { Group(SWitch, 3, 0.f, 3.f), Group(SSpit, 4, 3.f, 2.4f), Group(KShield, 4, 6.f, 2.6f), Group(SFrog, 5, 10.f, 1.8f), Group(KThief, 3, 12.f, 3.f), Group(KFrost, 2, 8.f, 3.f), Group(KSum, 1, 7.f, 1.f), OnLane(Group(KCharge, 5, 14.f, 0.5f), 2) });
	WeatherOf(ELAWeather::Fog);
	HardExtra({ Group(SCapt, 1, 12.f, 1.f) });
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Wave, TEXT("Welle 6: Schlammflut"), 1.55f, 110, 10.f, { OnLane(Group(SCrawl, 6, 0.f, 3.f), 0), Group(KStd, 10, 2.f, 1.3f), Group(SFrog, 8, 6.f, 1.4f), Group(SSpit, 5, 9.f, 2.2f), Group(SWitch, 3, 12.f, 3.f), Group(KFrost, 3, 10.f, 3.f), OnLane(Group(KCharge, 5, 6.f, 0.5f), 1), OnLane(Air(Group(KShield, 3, 16.f, 3.f)), 0) });
	WeatherOf(ELAWeather::Rain);
	HardExtra({ Group(KBomb, 3, 14.f, 3.f) });
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Elite, TEXT("Elite: Zwei Hauptmänner"), 1.65f, 140, 8.f, { Group(SCapt, 2, 0.f, 6.f), Group(KBers, 4, 4.f, 3.f), Group(SWitch, 3, 6.f, 3.f), Group(SFrog, 6, 10.f, 1.5f) });
	WeatherOf(ELAWeather::Fog);
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Boss, TEXT("Boss: Moorkönig"), 1.55f, 280, 12.f, { Group(SKing, 1, 0.f, 1.f), Group(KStd, 12, 4.f, 1.3f), Group(SCapt, 3, 10.f, 7.f), Group(SWitch, 4, 14.f, 4.f), Group(SCrawl, 4, 16.f, 4.f), Group(SSpit, 4, 18.f, 3.f), Group(KFrost, 4, 8.f, 3.f), OnLane(Air(Group(SCapt, 2, 20.f, 6.f)), 0) });
	WeatherOf(ELAWeather::Dusk);
	if (!LAAsset::Save(Plan))
	{
		return 9;
	}
	UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Sumpf-Plan mit %d Schritten"), Plan->Steps.Num());

	// ---------------------------------------------------------------- Wellenplan "Frostland"
	Plan = FindOrCreate<ULARunPlan>(RunFolder, TEXT("DA_Run_Frost"));
	Plan->AreaName = FText::FromString(TEXT("Frostland"));
	Plan->MaxAlive = 30;
	Plan->Steps.Reset();
	ULADuckTypeData* FBrute = Duck(TEXT("IceBrute"));
	ULADuckTypeData* FCapt = Duck(TEXT("FrostCaptain"));
	ULADuckTypeData* FKing = Duck(TEXT("FrostKing"));
	if (!FBrute || !FCapt || !FKing || !KSum || !KDig)
	{
		UE_LOG(LAAsset::LogLAAsset, Error, TEXT("Frost-Kobolde fehlen"));
		return 10;
	}
	Fight(ELARunStepType::Wave, TEXT("Welle 1: Frostspäher"), 1.1f, 35, 12.f, { Group(KStd, 6, 0.f, 2.2f) });
	HardExtra({ Group(KRun, 3, 6.f, 2.5f) });
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Wave, TEXT("Welle 2: Eisbrecher"), 1.2f, 45, 8.f, { Group(KStd, 5, 0.f, 2.0f), OnLane(Group(FBrute, 3, 5.f, 4.f), 0), Group(KArch, 2, 8.f, 3.f) });
	HardExtra({ Group(KShield, 2, 8.f, 3.f) });
	Fight(ELARunStepType::Wave, TEXT("Welle 3: Schneeschamanen"), 1.3f, 60, 8.f, { Group(KStd, 6, 0.f, 1.8f), Group(KSum, 2, 6.f, 8.f), OnLane(Group(KCharge, 4, 12.f, 0.6f), 1) });
	WeatherOf(ELAWeather::Fog);
	HardExtra({ Group(KBers, 2, 10.f, 4.f) });
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Wave, TEXT("Welle 4: Tunnelgräber"), 1.4f, 70, 8.f, { Group(KStd, 6, 0.f, 1.6f), Group(KDig, 3, 4.f, 4.f), Group(KArch, 3, 8.f, 2.5f), Group(KFrost, 1, 10.f, 1.f) });
	HardExtra({ Group(KBomb, 2, 10.f, 3.f) });
	Fight(ELARunStepType::Elite, TEXT("Elite: Frosthauptmann"), 1.45f, 100, 8.f, { Group(FCapt, 1, 0.f, 1.f), Group(FBrute, 3, 3.f, 4.f), Group(KSum, 2, 5.f, 8.f), Group(KHeal, 3, 6.f, 3.f), Group(KFrost, 2, 8.f, 3.f) });
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Wave, TEXT("Welle 5: Lawine"), 1.55f, 90, 10.f, { OnLane(Group(FBrute, 5, 0.f, 3.5f), 0), Group(KRun, 6, 2.f, 1.4f), OnLane(Group(KCharge, 5, 8.f, 0.5f), 1), OnLane(Group(KCharge, 5, 8.f, 0.5f), 2), Group(KDig, 4, 10.f, 3.5f), Group(KShield, 4, 12.f, 2.5f) });
	WeatherOf(ELAWeather::Fog);
	HardExtra({ Group(FCapt, 1, 12.f, 1.f) });
	Fight(ELARunStepType::Wave, TEXT("Welle 6: Eisige Belagerung"), 1.65f, 110, 10.f, { Group(KBomb, 5, 0.f, 3.f), Group(FBrute, 4, 4.f, 4.f), Group(KSum, 3, 6.f, 6.f), Group(KArch, 5, 8.f, 2.2f), Group(KFrost, 3, 10.f, 3.f), OnLane(Air(Group(KBers, 3, 16.f, 4.f)), 0) });
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Boss, TEXT("Boss: Frostkönig"), 1.55f, 280, 12.f, { Group(FKing, 1, 0.f, 1.f), Group(KStd, 12, 4.f, 1.3f), Group(FCapt, 3, 10.f, 7.f), Group(KSum, 3, 12.f, 6.f), Group(KDig, 4, 16.f, 4.f), Group(KFrost, 4, 8.f, 3.f), OnLane(Air(Group(FCapt, 2, 20.f, 6.f)), 0) });
	WeatherOf(ELAWeather::Dusk);
	if (!LAAsset::Save(Plan))
	{
		return 11;
	}
	UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Frost-Plan mit %d Schritten"), Plan->Steps.Num());

	// ---------------------------------------------------------------- Wellenplan "Aschland"
	Plan = FindOrCreate<ULARunPlan>(RunFolder, TEXT("DA_Run_Ember"));
	Plan->AreaName = FText::FromString(TEXT("Aschland"));
	Plan->MaxAlive = 30;
	Plan->Steps.Reset();
	ULADuckTypeData* EImp = Duck(TEXT("EmberImp"));
	ULADuckTypeData* EBrute = Duck(TEXT("EmberBrute"));
	ULADuckTypeData* ECapt = Duck(TEXT("EmberCaptain"));
	ULADuckTypeData* EKing = Duck(TEXT("EmberKing"));
	if (!EImp || !EBrute || !ECapt || !EKing)
	{
		UE_LOG(LAAsset::LogLAAsset, Error, TEXT("Asche-Kobolde fehlen"));
		return 12;
	}
	Fight(ELARunStepType::Wave, TEXT("Welle 1: Funkenregen"), 1.15f, 40, 12.f, { Group(KStd, 6, 0.f, 2.2f), Group(EImp, 4, 6.f, 2.5f) });
	HardExtra({ Group(KRun, 3, 6.f, 2.5f) });
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Wave, TEXT("Welle 2: Magmabrocken"), 1.25f, 50, 8.f, { Group(KStd, 5, 0.f, 2.0f), OnLane(Group(EBrute, 3, 5.f, 4.f), 0), Group(EImp, 5, 8.f, 1.5f) });
	HardExtra({ Group(KShield, 2, 8.f, 3.f) });
	Fight(ELARunStepType::Wave, TEXT("Welle 3: Aschewürmer"), 1.35f, 65, 8.f, { Group(KStd, 6, 0.f, 1.8f), Group(KDig, 3, 4.f, 4.f), Group(EImp, 6, 9.f, 1.2f) });
	HardExtra({ Group(EBrute, 2, 10.f, 4.f) });
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Wave, TEXT("Welle 4: Glutpriester"), 1.45f, 75, 8.f, { Group(KStd, 6, 0.f, 1.6f), Group(KSum, 2, 6.f, 8.f), Group(KArch, 3, 8.f, 2.5f), Group(EBrute, 3, 10.f, 4.f) });
	HardExtra({ Group(KBomb, 2, 10.f, 3.f) });
	Fight(ELARunStepType::Elite, TEXT("Elite: Aschehauptmann"), 1.5f, 105, 8.f, { Group(ECapt, 1, 0.f, 1.f), Group(EBrute, 3, 3.f, 4.f), Group(KSum, 2, 5.f, 8.f), Group(EImp, 6, 10.f, 1.2f), Group(KHeal, 3, 6.f, 3.f) });
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Wave, TEXT("Welle 5: Vulkanausbruch"), 1.6f, 95, 10.f, { OnLane(Group(EBrute, 5, 0.f, 3.5f), 0), Group(EImp, 10, 2.f, 1.f), OnLane(Group(KCharge, 5, 8.f, 0.5f), 1), OnLane(Group(KCharge, 5, 8.f, 0.5f), 2), Group(KDig, 4, 10.f, 3.5f), Group(KBomb, 4, 12.f, 3.f) });
	HardExtra({ Group(ECapt, 1, 12.f, 1.f) });
	Fight(ELARunStepType::Wave, TEXT("Welle 6: Aschesturm"), 1.7f, 115, 10.f, { Group(EImp, 12, 0.f, 1.f), Group(KBers, 4, 4.f, 3.f), Group(KSum, 3, 6.f, 6.f), Group(KShield, 4, 8.f, 2.5f), Group(EBrute, 4, 10.f, 4.f), OnLane(Air(Group(EImp, 4, 16.f, 2.f)), 0) });
	WeatherOf(ELAWeather::Dusk);
	Offers(ELARunStepType::Reward, TEXT("Belohnung"), 3);
	Fight(ELARunStepType::Boss, TEXT("Boss: Aschkönig"), 1.6f, 300, 12.f, { Group(EKing, 1, 0.f, 1.f), Group(KStd, 12, 4.f, 1.3f), Group(ECapt, 3, 10.f, 7.f), Group(KSum, 3, 12.f, 6.f), Group(KDig, 4, 16.f, 4.f), Group(EImp, 8, 8.f, 1.5f), Group(KBomb, 4, 18.f, 3.f), OnLane(Air(Group(ECapt, 2, 20.f, 6.f)), 0) });
	WeatherOf(ELAWeather::Dusk);
	if (!LAAsset::Save(Plan))
	{
		return 13;
	}
	UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Asche-Plan mit %d Schritten"), Plan->Steps.Num());
	return 0;
}
