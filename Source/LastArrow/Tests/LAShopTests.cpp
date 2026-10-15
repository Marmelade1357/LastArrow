#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Arrows/LALoadoutComponent.h"
#include "Arrows/LAUpgradeDefinition.h"
#include "Castle/LATreasureVault.h"
#include "Core/LAGameState.h"
#include "Run/LARunDirector.h"
#include "Run/LARunMath.h"
#include "Run/LARunTypes.h"
#include "Tests/LADuckTestUtils.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAShopMathTest, "LastArrow.Run.ShopPriceMath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAShopMathTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Verkauf: die Hälfte"), LARun::SellPrice(115, 0.5f), 57);
	TestEqual(TEXT("Verkauf: nichts ist nichts"), LARun::SellPrice(0, 0.5f), 0);
	TestEqual(TEXT("Verkauf: Anteil begrenzt"), LARun::SellPrice(100, 3.f), 100);
	TestEqual(TEXT("Erneuern: Grundpreis"), LARun::RerollPrice(40, 20, 0), 40);
	TestEqual(TEXT("Erneuern: jedes Mal teurer"), LARun::RerollPrice(40, 20, 3), 100);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAMerchantOnlyTowersTest, "LastArrow.Run.ShopBuyRerollSellAnytime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAMerchantOnlyTowersTest::RunTest(const FString& Parameters)
{
	// Der Händler verkauft nur noch Türme: keine Pfeile, keine Bogenverbesserungen, kein Erneuern, kein Verkaufen von Stufen.
	// Verbesserungen des Bogens gibt es nur als Belohnung nach einem Sieg.
	FLATestWorld W;
	ALAGameState* State = W.MakeGameState();
	LATest::MakeStraightLane(W);
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	State->SetVault(Vault);

	ULALootPool* Pool = NewObject<ULALootPool>(GetTransientPackage());
	for (int32 i = 0; i < 4; ++i)
	{
		ULAUpgradeDefinition* Upgrade = NewObject<ULAUpgradeDefinition>(GetTransientPackage());
		Upgrade->ShopCost = 100;
		Upgrade->MaxStacks = 3;
		Pool->Upgrades.Add(Upgrade);
	}
	ULARunPlan* Plan = NewObject<ULARunPlan>(GetTransientPackage());
	FLARunStep Wave;
	Wave.Type = ELARunStepType::Wave;
	Wave.PrepTime = 0.f;
	Plan->Steps = { Wave };
	AActor* Buyer = W.Spawn<AActor>();
	ULALoadoutComponent* Loadout = NewObject<ULALoadoutComponent>(Buyer);
	Loadout->RegisterComponent();

	ALARunDirector* Director = W.Spawn<ALARunDirector>();
	Director->StartRun(Plan, Pool);
	Vault->AddGold(2000);
	TestEqual(TEXT("mitten in der Welle"), State->GetRunPhase(), ELARunPhase::Wave);
	TestEqual(TEXT("der Händler hat keine Bogenwaren"), State->GetShopOffers().Num(), 0);
	const int32 Gold = Vault->GetGold();
	TestFalse(TEXT("kaufen geht nicht"), Director->ShopBuy(Buyer, 0));
	TestFalse(TEXT("erneuern geht nicht"), Director->ShopReroll());
	TestFalse(TEXT("verkaufen geht nicht"), Director->ShopSell(Buyer, false, 0));
	TestEqual(TEXT("Gold unberührt"), Vault->GetGold(), Gold);
	TestEqual(TEXT("nichts im Köcher"), Loadout->GetUpgrades().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAManualWaveStartTest, "LastArrow.Run.WaveWaitsForPlayerStart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAManualWaveStartTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAGameState* State = W.MakeGameState();
	LATest::MakeStraightLane(W);
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	State->SetVault(Vault);
	ULARunPlan* Plan = NewObject<ULARunPlan>(GetTransientPackage());
	FLARunStep Wave;
	Wave.Type = ELARunStepType::Wave;
	Wave.PrepTime = 5.f;
	Plan->Steps = { Wave };
	ALARunDirector* Director = W.Spawn<ALARunDirector>();
	Director->StartRun(Plan, nullptr);
	TestEqual(TEXT("Vorbereitung"), State->GetRunPhase(), ELARunPhase::Prep);
	TestEqual(TEXT("kein Countdown"), State->GetPhaseEndTime(), 0.0);
	W.Tick(30.f);
	TestEqual(TEXT("wartet auch nach langer Zeit"), State->GetRunPhase(), ELARunPhase::Prep);
	Director->SkipPhase();
	TestEqual(TEXT("Klick startet die Welle"), State->GetRunPhase(), ELARunPhase::Wave);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAShieldOpensForEliteTest, "LastArrow.Run.ShieldOpensForEliteWave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAShieldOpensForEliteTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAGameState* State = W.MakeGameState();
	LATest::MakeStraightLane(W);
	State->SetVault(W.Spawn<ALATreasureVault>());
	ULARunPlan* Plan = NewObject<ULARunPlan>(GetTransientPackage());
	FLARunStep Elite;
	Elite.Type = ELARunStepType::Elite;
	Elite.PrepTime = 0.f;
	FLAWaveGroup Group;
	Group.Type = LATest::MakeDuckType();
	Group.Count = 1;
	Elite.Groups.Add(Group);
	Plan->Steps = { Elite };
	ALARunDirector* Director = W.Spawn<ALARunDirector>();
	Director->StartRun(Plan, nullptr);
	TestTrue(TEXT("Schild offen zu Beginn der Elitewelle"), State->IsShieldOpen());
	W.Tick(10.f);
	TestTrue(TEXT("nach 10 s noch offen"), State->IsShieldOpen());
	W.Tick(20.f);
	TestFalse(TEXT("nach 30 s wieder zu"), State->IsShieldOpen());
	return true;
}

#endif
