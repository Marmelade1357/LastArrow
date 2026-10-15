#include "LABuildArrowsCommandlet.h"
#include "LAAssetUtils.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Arrows/LAArrowDefinition.h"
#include "Arrows/LAWeaponCatalog.h"

namespace
{
	const FString ArrowFolder = TEXT("/Game/LastArrow/Data/Arrows/");

	ULAArrowDefinition* FindOrCreate(const FString& Name)
	{
		const FString Path = ArrowFolder + Name;
		if (ULAArrowDefinition* Existing = LoadObject<ULAArrowDefinition>(nullptr, *(Path + TEXT(".") + Name), nullptr, LOAD_Quiet | LOAD_NoWarn))
		{
			return Existing;
		}
		UPackage* Package = CreatePackage(*Path);
		ULAArrowDefinition* Asset = NewObject<ULAArrowDefinition>(Package, *Name, RF_Public | RF_Standalone);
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
}

int32 ULABuildArrowsCommandlet::Main(const FString& Params)
{
	struct FEntry { const TCHAR* Name; TFunction<void(ULAArrowDefinition&)> Fill; };
	const FEntry Entries[] = {
		{ TEXT("DA_Arrow_Basic"), [](ULAArrowDefinition& A) {
			A.DisplayName = FText::FromString(TEXT("Standardbogen"));
			A.Description = FText::FromString(TEXT("Der Standardbogen: ein Pfeil, normaler Schaden. Bleibt immer in deiner Hand."));
			A.ShopCost = 0;
		} },
		{ TEXT("DA_Arrow_Piercing"), [](ULAArrowDefinition& A) {
			A.DisplayName = FText::FromString(TEXT("Durchschlag-Pfeil"));
			A.Description = FText::FromString(TEXT("Durchbohrt 2 Gegner, jeder weitere bekommt 15 % weniger Schaden."));
			A.Rarity = ELARarity::Uncommon; A.Color = FLinearColor(0.75f, 0.85f, 1.f); A.ShopCost = 90;
			A.PierceCount = 2;
		} },
		{ TEXT("DA_Arrow_Ricochet"), [](ULAArrowDefinition& A) {
			A.DisplayName = FText::FromString(TEXT("Abprall-Pfeil"));
			A.Description = FText::FromString(TEXT("Springt nach dem Treffer auf den nächsten Gegner (2 Sprünge, 20 % weniger Schaden pro Sprung)."));
			A.Rarity = ELARarity::Rare; A.Color = FLinearColor(1.f, 0.9f, 0.3f); A.ShopCost = 160; A.QuiverCost = 2;
			A.RicochetCount = 2;
		} },
		{ TEXT("DA_Arrow_Triple"), [](ULAArrowDefinition& A) {
			A.DisplayName = FText::FromString(TEXT("Dreifachschuss"));
			A.Description = FText::FromString(TEXT("Drei Pfeile im Fächer, je 70 % Schaden."));
			A.Rarity = ELARarity::Uncommon; A.Color = FLinearColor(0.6f, 1.f, 0.6f); A.ShopCost = 120; A.QuiverCost = 2;
			A.DirectDamageFactor = 0.7f; A.ExtraProjectiles = 2; A.ExtraProjectileSpreadDeg = 12.f;
		} },
		{ TEXT("DA_Arrow_Fire"), [](ULAArrowDefinition& A) {
			A.DisplayName = FText::FromString(TEXT("Feuerpfeil"));
			A.Description = FText::FromString(TEXT("Zündet das Ziel: 12 Schaden pro Sekunde für 4 s."));
			A.Rarity = ELARarity::Uncommon; A.Color = FLinearColor(1.f, 0.45f, 0.08f); A.ShopCost = 100; A.QuiverCost = 2;
			A.BurnDps = 12.f; A.BurnDuration = 4.f; A.Element = ELAElement::Fire; A.ImpactFx = 1;
		} },
		{ TEXT("DA_Arrow_Explosive"), [](ULAArrowDefinition& A) {
			A.DisplayName = FText::FromString(TEXT("Sprengpfeil"));
			A.Description = FText::FromString(TEXT("Explodiert beim Aufprall: 70 Flächenschaden, 3,5 m Radius."));
			A.Rarity = ELARarity::Rare; A.Color = FLinearColor(1.f, 0.2f, 0.5f); A.ShopCost = 150; A.QuiverCost = 4;
			A.DirectDamageFactor = 0.6f; A.ExplosionRadius = 350.f; A.ExplosionDamage = 70.f; A.ImpactFx = 3;
		} },
		{ TEXT("DA_Arrow_Split"), [](ULAArrowDefinition& A) {
			A.DisplayName = FText::FromString(TEXT("Splitterpfeil"));
			A.Description = FText::FromString(TEXT("Teilt sich beim Treffer in 3 kleine Pfeile mit je halbem Schaden."));
			A.Rarity = ELARarity::Rare; A.Color = FLinearColor(0.9f, 0.5f, 1.f); A.ShopCost = 150; A.QuiverCost = 2;
			A.SplitCount = 3; A.SplitGenerations = 1; A.SplitDamageFactor = 0.5f;
		} },
		{ TEXT("DA_Arrow_Chain"), [](ULAArrowDefinition& A) {
			A.DisplayName = FText::FromString(TEXT("Kettenblitz-Pfeil"));
			A.Description = FText::FromString(TEXT("Ein Blitz springt auf bis zu 3 weitere Gegner (25 Schaden, 7 m Reichweite)."));
			A.Rarity = ELARarity::Epic; A.Color = FLinearColor(0.55f, 0.8f, 1.f); A.ShopCost = 220; A.QuiverCost = 3;
			A.DirectDamageFactor = 0.8f; A.ChainJumps = 3; A.ChainDamage = 25.f; A.ChainRange = 700.f; A.StunChance = 0.1f; A.Element = ELAElement::Lightning;
		} },
		{ TEXT("DA_Arrow_Frost"), [](ULAArrowDefinition& A) {
			A.DisplayName = FText::FromString(TEXT("Frostpfeil"));
			A.Description = FText::FromString(TEXT("Verlangsamt auf 45 % für 3 s, 15 % Chance auf Einfrieren. Gefrorene nehmen 50 % mehr Schaden."));
			A.Rarity = ELARarity::Uncommon; A.Color = FLinearColor(0.35f, 0.85f, 1.f); A.ShopCost = 110; A.QuiverCost = 2;
			A.DirectDamageFactor = 0.8f; A.SlowFactor = 0.45f; A.SlowDuration = 3.f; A.FreezeChance = 0.15f; A.FreezeDuration = 1.5f; A.ImpactFx = 2;
			A.Modifiers = { Mod(ELAStat::Damage, ELAStatOp::More, 0.5f, int32(ELATargetStatus::Frozen)) };
		} },
		{ TEXT("DA_Arrow_Bleed"), [](ULAArrowDefinition& A) {
			A.DisplayName = FText::FromString(TEXT("Blutpfeil"));
			A.Description = FText::FromString(TEXT("Blutung: 5 Schaden pro Sekunde und Stapel, bis 5 Stapel, 5 s."));
			A.Rarity = ELARarity::Uncommon; A.Color = FLinearColor(0.8f, 0.05f, 0.1f); A.ShopCost = 110; A.QuiverCost = 1;
			A.DirectDamageFactor = 0.85f; A.BleedDps = 5.f; A.BleedDuration = 5.f;
		} },
		{ TEXT("DA_Arrow_Magnet"), [](ULAArrowDefinition& A) {
			A.DisplayName = FText::FromString(TEXT("Magnetpfeil"));
			A.Description = FText::FromString(TEXT("Zieht kleine Gegner im Umkreis von 7 m zum Einschlag. Wenig Schaden."));
			A.Rarity = ELARarity::Rare; A.Color = FLinearColor(0.7f, 0.4f, 1.f); A.ShopCost = 140; A.QuiverCost = 2;
			A.DirectDamageFactor = 0.5f; A.MagnetRadius = 700.f; A.MagnetStrength = 900.f;
		} },
		// Muskete: ein mächtiger Schuss, danach langes Nachladen mit dem Ladestock (die Waffe ist im Sortiment des Waffenhändlers)
		{ TEXT("DA_Arrow_Musket"), [](ULAArrowDefinition& A) {
			A.DisplayName = FText::FromString(TEXT("Muskete"));
			A.Description = FText::FromString(TEXT("Eine Bleikugel mit mächtiger Wucht, die zwei Gegner durchschlägt. Danach lädst du lange mit dem Ladestock nach."));
			A.Rarity = ELARarity::Epic; A.Color = FLinearColor(0.8f, 0.5f, 0.2f); A.ShopCost = 260; A.QuiverCost = 1;
			A.ViewStyle = ELAWeaponStyle::Musket; A.ProjectileKind = ELAProjectileKind::MusketBall;
			A.bAutomatic = true; A.MagazineSize = 1; A.ReloadTime = 3.4f;
			A.FireIntervalFactor = 0.5f; A.ChargeTimeFactor = 0.05f;
			A.DirectDamageFactor = 1.35f; A.HitKnockback = 1500.f; A.PierceCount = 2; A.FixedProjectileSpeed = 15000.f; A.SpreadDeg = 0.25f;
			A.UpgradeBaseCost = 120;
			A.LevelModifiers = { Mod(ELAStat::Damage, ELAStatOp::Increase, 0.2f) };
			A.LevelText = FText::FromString(TEXT("+20 % Schaden"));
		} },
		// Scherz-Waffe: Sturmgewehr. Nur per Befehl (LARifle) erhältlich, nicht im Sortiment des Waffenhändlers (ShopCost 0).
		{ TEXT("DA_Arrow_Rifle"), [](ULAArrowDefinition& A) {
			A.DisplayName = FText::FromString(TEXT("Sturmgewehr"));
			A.Description = FText::FromString(TEXT("Ein Scherz: schießt Kugeln statt Pfeile, im Dauerfeuer, mit 30er Magazin. Wechselt beim Nachladen das Magazin."));
			A.Rarity = ELARarity::Legendary; A.Color = FLinearColor(1.f, 0.8f, 0.25f); A.ShopCost = 0; A.QuiverCost = 1;
			A.ViewStyle = ELAWeaponStyle::Rifle; A.ProjectileKind = ELAProjectileKind::Bullet;
			A.bAutomatic = true; A.MagazineSize = 30; A.ReloadTime = 2.4f;
			A.FireIntervalFactor = 0.3f; A.ChargeTimeFactor = 0.1f;
			A.DirectDamageFactor = 0.3f; A.FixedProjectileSpeed = 16000.f; A.SpreadDeg = 1.4f;
			A.MaxWeaponLevel = 0;
		} },
		// Waffe: schwere Armbrust. Ein Schuss mit langer Nachladezeit (die Waffe rollt dabei), dafür viel Schaden und Durchschlag
		{ TEXT("DA_Arrow_Crossbow"), [](ULAArrowDefinition& A) {
			A.DisplayName = FText::FromString(TEXT("Armbrust"));
			A.Description = FText::FromString(TEXT("Schwerer Bolzen, der einen Gegner durchbohrt. Spannt fast sofort, lädt dafür lange nach."));
			A.Rarity = ELARarity::Rare; A.Color = FLinearColor(0.6f, 0.68f, 0.8f); A.ShopCost = 220; A.QuiverCost = 2;
			A.DirectDamageFactor = 2.4f; A.PierceCount = 1;
			A.ViewStyle = ELAWeaponStyle::Crossbow; A.FireIntervalFactor = 2.6f; A.ChargeTimeFactor = 0.3f;
			A.UpgradeBaseCost = 110;
			A.LevelModifiers = { Mod(ELAStat::Damage, ELAStatOp::Increase, 0.2f) };
			A.LevelText = FText::FromString(TEXT("+20 % Schaden"));
		} },
	};

	for (const FEntry& Entry : Entries)
	{
		ULAArrowDefinition* Asset = FindOrCreate(Entry.Name);
		Asset->LevelModifiers.Reset();   // jeder Lauf baut die Ausbau-Werte neu auf
		Entry.Fill(*Asset);
		if (Asset->LevelModifiers.IsEmpty())
		{
			// Standard-Ausbau jeder Waffe: +15 % Schaden pro Stufe
			Asset->LevelModifiers = { Mod(ELAStat::Damage, ELAStatOp::Increase, 0.15f) };
			Asset->LevelText = FText::FromString(TEXT("+15 % Schaden"));
		}
		if (!LAAsset::Save(Asset))
		{
			UE_LOG(LAAsset::LogLAAsset, Error, TEXT("%s konnte nicht gespeichert werden"), Entry.Name);
			return 4;
		}
		UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Pfeil: %s"), Entry.Name);
	}

	// Sortiment des Waffenhändlers
	{
		const FString CatalogPath = ArrowFolder + TEXT("DA_WeaponCatalog");
		ULAWeaponCatalog* Catalog = LoadObject<ULAWeaponCatalog>(nullptr, *(CatalogPath + TEXT(".DA_WeaponCatalog")), nullptr, LOAD_Quiet | LOAD_NoWarn);
		if (!Catalog)
		{
			UPackage* Package = CreatePackage(*CatalogPath);
			Catalog = NewObject<ULAWeaponCatalog>(Package, TEXT("DA_WeaponCatalog"), RF_Public | RF_Standalone);
			FAssetRegistryModule::AssetCreated(Catalog);
		}
		Catalog->Weapons.Reset();
		for (const TCHAR* Name : { TEXT("DA_Arrow_Crossbow"), TEXT("DA_Arrow_Musket"), TEXT("DA_Arrow_Triple"), TEXT("DA_Arrow_Piercing"), TEXT("DA_Arrow_Ricochet") })
		{
			Catalog->Weapons.Add(FindOrCreate(Name));
		}
		if (!LAAsset::Save(Catalog))
		{
			return 5;
		}
	}
	return 0;
}
