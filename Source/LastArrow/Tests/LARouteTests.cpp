#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Arrows/LALoadoutComponent.h"
#include "Arrows/LAUpgradeDefinition.h"
#include "Castle/LATreasureVault.h"
#include "Combat/LAHealthComponent.h"
#include "Core/LAGameState.h"
#include "Enemies/LAEnemyRegistry.h"
#include "Run/LARunDirector.h"
#include "Run/LARunMath.h"
#include "Run/LARunTypes.h"
#include "Tests/LADuckTestUtils.h"
#include "UI/LAIcons.h"

namespace
{
	ULARunPlan* MakeRoutePlan(ULADuckTypeData* Normal, ULADuckTypeData* Extra)
	{
		ULARunPlan* Plan = NewObject<ULARunPlan>(GetTransientPackage());
		FLARunStep Wave;
		Wave.Type = ELARunStepType::Wave;
		Wave.PrepTime = 5.f;
		Wave.BonusGold = 100;
		FLAWaveGroup Group;
		Group.Type = Normal;
		Group.Count = 10;
		Group.Interval = 0.1f;
		Wave.Groups.Add(Group);
		FLAWaveGroup Special;
		Special.Type = Extra;
		Special.Count = 2;
		Special.Interval = 0.1f;
		Wave.HardGroups.Add(Special);
		FLARunStep Reward;
		Reward.Type = ELARunStepType::Reward;
		Reward.OfferCount = 3;
		Plan->Steps = { Wave, Reward };
		Plan->MaxAlive = 60;
		return Plan;
	}

	ULALootPool* MakePool(int32 Commons, int32 Rares)
	{
		ULALootPool* Pool = NewObject<ULALootPool>(GetTransientPackage());
		for (int32 i = 0; i < Commons + Rares; ++i)
		{
			ULAUpgradeDefinition* Upgrade = NewObject<ULAUpgradeDefinition>(GetTransientPackage());
			Upgrade->ShopCost = 100;
			Upgrade->Rarity = i < Commons ? ELARarity::Common : ELARarity::Rare;
			Pool->Upgrades.Add(Upgrade);
		}
		return Pool;
	}

	int32 SpawnedAfterRoute(FAutomationTestBase& Test, bool bHard)
	{
		FLATestWorld W;
		ALAGameState* State = W.MakeGameState();
		LATest::MakeStraightLane(W);
		ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
		State->SetVault(Vault);
		ULADuckTypeData* Normal = LATest::MakeDuckType();
		ULADuckTypeData* Extra = LATest::MakeDuckType();
		ALARunDirector* Director = W.Spawn<ALARunDirector>();
		Director->StartRun(MakeRoutePlan(Normal, Extra), MakePool(4, 2));
		Test.TestTrue(TEXT("Routenwahl offen"), State->IsRoutePending());
		Test.TestFalse(TEXT("leichte Beschreibung gefüllt"), State->GetRouteEasyText().IsEmpty());
		Test.TestFalse(TEXT("schwere Beschreibung gefüllt"), State->GetRouteHardText().IsEmpty());
		Test.TestTrue(TEXT("Wahl klappt"), Director->ChooseRoute(bHard));
		Test.TestFalse(TEXT("nur einmal"), Director->ChooseRoute(!bHard));
		Test.TestFalse(TEXT("Wahl geschlossen"), State->IsRoutePending());
		Director->SkipPhase();
		W.Tick(8.f);
		return W.World->GetSubsystem<ULAEnemyRegistry>()->GetNumDucks();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLARouteMathTest, "LastArrow.Run.RouteCountScaling",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLARouteMathTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("leicht: 80 %"), LARun::ScaleCount(10, 0.8f), 8);
	TestEqual(TEXT("schwer: 130 %"), LARun::ScaleCount(10, 1.3f), 13);
	TestEqual(TEXT("mindestens einer"), LARun::ScaleCount(1, 0.3f), 1);
	TestEqual(TEXT("leere Gruppe bleibt leer"), LARun::ScaleCount(0, 2.f), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLARouteChoiceTest, "LastArrow.Run.RouteChangesWaveSize",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLARouteChoiceTest::RunTest(const FString& Parameters)
{
	const int32 Easy = SpawnedAfterRoute(*this, false);
	const int32 Hard = SpawnedAfterRoute(*this, true);
	TestEqual(TEXT("leicht: 8 Kobolde"), Easy, 8);
	TestEqual(TEXT("schwer: 13 plus 2 Zusatzgegner"), Hard, 15);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLARouteRewardTest, "LastArrow.Run.HardRouteGivesRarerRewardAndMoreGold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLARouteRewardTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAGameState* State = W.MakeGameState();
	LATest::MakeStraightLane(W);
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	State->SetVault(Vault);
	ULADuckTypeData* Normal = LATest::MakeDuckType();
	ALARunDirector* Director = W.Spawn<ALARunDirector>();
	Director->StartRun(MakeRoutePlan(Normal, Normal), MakePool(9, 2));
	Director->ChooseRoute(true);
	Director->SkipPhase();
	W.Tick(8.f);
	const int32 GoldBefore = Vault->GetGold();
	ULAEnemyRegistry* Registry = W.World->GetSubsystem<ULAEnemyRegistry>();
	TArray<ALADuckBase*> Ducks(Registry->GetDucks());
	for (ALADuckBase* Duck : Ducks)
	{
		Duck->GetHealthComponent()->ApplyDamage(100000.f, nullptr, nullptr);
	}
	W.Tick(0.5f);
	TestEqual(TEXT("Belohnung"), State->GetRunPhase(), ELARunPhase::Reward);
	TestTrue(TEXT("Bonusgold +50 %: mindestens 150"), Vault->GetGold() >= GoldBefore + 150);
	bool bRare = false;
	for (const FLAOffer& Offer : State->GetOffers())
	{
		bRare |= Offer.Rarity >= ELARarity::Rare;
	}
	TestTrue(TEXT("mindestens eine seltene Karte"), bRare);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLARewardRerollTest, "LastArrow.Run.RewardCardRerollsOncePerCard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLARewardRerollTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAGameState* State = W.MakeGameState();
	LATest::MakeStraightLane(W);
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	State->SetVault(Vault);
	ULARunPlan* Plan = NewObject<ULARunPlan>(GetTransientPackage());
	FLARunStep Reward;
	Reward.Type = ELARunStepType::Reward;
	Reward.OfferCount = 3;
	Plan->Steps = { Reward };
	AActor* Buyer = W.Spawn<AActor>();
	ULALoadoutComponent* Loadout = NewObject<ULALoadoutComponent>(Buyer);
	Loadout->RegisterComponent();
	ALARunDirector* Director = W.Spawn<ALARunDirector>();
	Director->StartRun(Plan, MakePool(10, 0));
	TestEqual(TEXT("drei Karten"), State->GetOffers().Num(), 3);

	const UObject* Old = State->GetOffers()[1].Item;
	TestFalse(TEXT("noch nicht gewürfelt"), State->GetOffers()[1].bRerolled);
	TestTrue(TEXT("neu würfeln"), Director->RerollOffer(1));
	TestTrue(TEXT("Karte ist markiert"), State->GetOffers()[1].bRerolled);
	TestTrue(TEXT("andere Karte als vorher"), State->GetOffers()[1].Item != Old);
	TestFalse(TEXT("jede Karte nur einmal"), Director->RerollOffer(1));
	TestFalse(TEXT("andere Karten sind unberührt"), State->GetOffers()[0].bRerolled);
	TestTrue(TEXT("andere Karte geht noch"), Director->RerollOffer(0));
	TestEqual(TEXT("keine Karte doppelt im Angebot"), State->GetOffers()[0].Item == State->GetOffers()[1].Item ? 1 : 0, 0);
	TestFalse(TEXT("ungültiger Index"), Director->RerollOffer(7));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLARerollIconTest, "LastArrow.UI.RerollIconShape",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLARerollIconTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Mitte ist leer (Ring)"), LAIcons::RerollCoverage(32.f, 32.f), 0.f);
	TestTrue(TEXT("links auf dem Ring"), LAIcons::RerollCoverage(32.f - 21.f, 32.f) > 0.9f);
	TestEqual(TEXT("Lücke rechts oben"), LAIcons::RerollCoverage(52.7f, 28.4f), 0.f);
	TestEqual(TEXT("außen ist leer"), LAIcons::RerollCoverage(1.f, 1.f), 0.f);
	return true;
}

#endif
