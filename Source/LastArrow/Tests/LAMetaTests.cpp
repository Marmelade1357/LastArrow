#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Meta/LAMetaMath.h"
#include "Meta/LAMetaSubsystem.h"
#include "Meta/LAMetaTypes.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAMetaMathTest, "LastArrow.Meta.RewardAndCostRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAMetaMathTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("verlorener Run bringt etwas"), LAMeta::RunReward(4, 40, false), 4 * 5 + 10);
	TestEqual(TEXT("Sieg bringt 50 extra"), LAMeta::RunReward(13, 100, true), 13 * 5 + 25 + 50);
	TestEqual(TEXT("nie negativ"), LAMeta::RunReward(-3, -9, false), 0);
	TestEqual(TEXT("Stufe 1 kostet Basis"), LAMeta::CostForNextLevel(30, 1.5f, 0), 30);
	TestEqual(TEXT("Stufe 2 teurer"), LAMeta::CostForNextLevel(30, 1.5f, 1), 45);
	TestTrue(TEXT("wächst weiter"), LAMeta::CostForNextLevel(30, 1.5f, 3) > LAMeta::CostForNextLevel(30, 1.5f, 2));
	TestTrue(TEXT("kaufbar"), LAMeta::CanBuy(50, 1, 5, 45));
	TestFalse(TEXT("zu wenig Scherben"), LAMeta::CanBuy(40, 1, 5, 45));
	TestFalse(TEXT("Maximum erreicht"), LAMeta::CanBuy(500, 5, 5, 10));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAMetaProfileTest, "LastArrow.Meta.PurchasesUnlockArrowsAndBoostStats",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAMetaProfileTest::RunTest(const FString& Parameters)
{
	UGameInstance* GameInstance = NewObject<UGameInstance>(GEngine);   // Untersysteme brauchen eine GameInstance als Besitzer
	ULAMetaSubsystem* Meta = NewObject<ULAMetaSubsystem>(GameInstance);
	Meta->ResetProfile(false);   // frisches Profil, nichts speichern

	ULAArrowDefinition* Locked = NewObject<ULAArrowDefinition>(GetTransientPackage());
	ULAArrowDefinition* Free = NewObject<ULAArrowDefinition>(GetTransientPackage());

	ULAMetaUpgradeDefinition* Unlock = NewObject<ULAMetaUpgradeDefinition>(GetTransientPackage());
	Unlock->MaxLevel = 1;
	Unlock->BaseCost = 60;
	Unlock->UnlocksArrow = Locked;
	ULAMetaUpgradeDefinition* Gold = NewObject<ULAMetaUpgradeDefinition>(GetTransientPackage());
	Gold->MaxLevel = 3;
	Gold->BaseCost = 30;
	Gold->CostGrowth = 2.f;
	FLAStatModifier Mod;
	Mod.Stat = ELAStat::StartGold;
	Mod.Op = ELAStatOp::Increase;
	Mod.Value = 0.1f;
	Gold->ModifiersPerLevel = { Mod };

	ULAMetaCatalog* Catalog = NewObject<ULAMetaCatalog>(GetTransientPackage());
	Catalog->Upgrades = { Unlock, Gold };
	Meta->SetCatalog(Catalog);

	TestFalse(TEXT("gesperrter Pfeil"), Meta->IsArrowUnlocked(Locked));
	TestTrue(TEXT("freier Pfeil"), Meta->IsArrowUnlocked(Free));
	TestFalse(TEXT("ohne Scherben nichts kaufen"), Meta->Purchase(Unlock));

	// Ein Run bringt Scherben
	const int32 Reward = Meta->AwardRun(6, 80, false);
	TestEqual(TEXT("Scherben gutgeschrieben"), Meta->GetShards(), Reward);
	TestEqual(TEXT("Runs gezählt"), Meta->GetSave()->Runs, 1);
	TestEqual(TEXT("bester Schritt"), Meta->GetSave()->BestStep, 6);

	// Kaufen: Gold-Upgrade dreimal (30, 60, 120)
	Meta->AwardRun(13, 200, true);
	const int32 Before = Meta->GetShards();
	TestTrue(TEXT("Stufe 1"), Meta->Purchase(Gold));
	TestEqual(TEXT("30 bezahlt"), Meta->GetShards(), Before - 30);
	TestTrue(TEXT("Stufe 2"), Meta->Purchase(Gold));
	TestEqual(TEXT("Stufe 2 kostet 60"), Meta->GetShards(), Before - 90);
	TestEqual(TEXT("Startgold +20 %"), Meta->ResolveStat(ELAStat::StartGold, 1000.f), 1200.f, 0.01f);

	// Freischalten
	TestTrue(TEXT("Pfeil kaufen"), Meta->Purchase(Unlock));
	TestTrue(TEXT("Pfeil jetzt frei"), Meta->IsArrowUnlocked(Locked));
	TestFalse(TEXT("nicht zweimal"), Meta->Purchase(Unlock));
	return true;
}

#endif
