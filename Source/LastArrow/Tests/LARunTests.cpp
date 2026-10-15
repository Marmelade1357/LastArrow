#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/LADuckTestUtils.h"
#include "Arrows/LALoadoutComponent.h"
#include "Arrows/LAUpgradeDefinition.h"
#include "Castle/LAGoldMine.h"
#include "Castle/LATreasureVault.h"
#include "EngineUtils.h"
#include "Core/LAGameState.h"
#include "Combat/LAHealthComponent.h"
#include "Enemies/LAEnemyRegistry.h"
#include "Run/LARunDirector.h"
#include "Run/LARunMath.h"

using namespace LARun;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAWaveScheduleTest, "LastArrow.Run.ScheduleIsSortedAndSpreadsOverLanes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAWaveScheduleTest::RunTest(const FString& Parameters)
{
	FSchedGroup A; A.Count = 3; A.StartDelay = 0.f; A.Interval = 2.f;
	FSchedGroup B; B.Count = 2; B.StartDelay = 1.f; B.Interval = 2.f; B.Lane = 2;
	const TArray<FSpawnEvent> Events = BuildSchedule({ A, B }, 3);
	TestEqual(TEXT("fünf Spawns"), Events.Num(), 5);
	for (int32 i = 1; i < Events.Num(); ++i)
	{
		TestTrue(TEXT("nach Zeit sortiert"), Events[i].Time >= Events[i - 1].Time);
	}
	// Gruppe A läuft reihum über die Wege 0, 1, 2; Gruppe B bleibt auf Weg 2
	TArray<int32> LanesOfA;
	for (const FSpawnEvent& E : Events)
	{
		if (E.Group == 0) { LanesOfA.Add(E.Lane); }
		else { TestEqual(TEXT("feste Lane"), E.Lane, 2); }
	}
	TestEqual(TEXT("reihum"), LanesOfA, TArray<int32>({ 0, 1, 2 }));
	TestEqual(TEXT("keine Lanes: alles auf Weg 0"), BuildSchedule({ A }, 0)[1].Lane, 0);
	TestEqual(TEXT("Lane außerhalb wird begrenzt"), BuildSchedule({ B }, 2)[0].Lane, 1);

	// Gleichzeitige Spawns werden auseinandergezogen
	FSchedGroup C1; C1.Count = 3; C1.StartDelay = 0.f; C1.Interval = 2.f;
	FSchedGroup C2; C2.Count = 3; C2.StartDelay = 0.f; C2.Interval = 2.f;
	const TArray<FSpawnEvent> Tied = BuildSchedule({ C1, C2 }, 3);
	for (int32 i = 1; i < Tied.Num(); ++i)
	{
		TestTrue(TEXT("mindestens MinSpawnGap Abstand"), Tied[i].Time - Tied[i - 1].Time >= MinSpawnGap - 0.001f);
	}

	TestEqual(TEXT("Uhr läuft"), AdvanceClock(1.f, 0.5f, 3, 5), 1.5f);
	TestEqual(TEXT("Uhr hält bei vollem Limit"), AdvanceClock(1.f, 0.5f, 5, 5), 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAOfferRollTest, "LastArrow.Run.RollGivesDistinctCardsWithControlledRandomness",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAOfferRollTest::RunTest(const FString& Parameters)
{
	TArray<FCandidate> Candidates;
	for (int32 i = 0; i < 12; ++i)
	{
		Candidates.Add({ i, i < 6 ? ELARarity::Common : (i < 9 ? ELARarity::Uncommon : (i < 11 ? ELARarity::Rare : ELARarity::Legendary)), 1.f });
	}
	FRandomStream Rng(1234);

	// Immer verschieden, immer die gewünschte Zahl
	for (int32 Round = 0; Round < 50; ++Round)
	{
		const TArray<int32> Picked = Roll(Candidates, 3, Rng, {}, 0.f, false);
		TestEqual(TEXT("drei Karten"), Picked.Num(), 3);
		TSet<int32> Unique(Picked);
		TestEqual(TEXT("alle verschieden"), Unique.Num(), 3);
	}

	// Kürzlich Gezeigtes fehlt, solange genug andere da sind
	const TArray<int32> Recent = { 0, 1, 2, 3, 4, 5, 6, 7 };
	for (int32 Round = 0; Round < 30; ++Round)
	{
		for (const int32 Key : Roll(Candidates, 3, Rng, Recent, 0.f, false))
		{
			TestFalse(TEXT("nicht kürzlich gezeigt"), Recent.Contains(Key));
		}
	}
	// Zu wenig Frisches: Kürzliches wird wieder zugelassen
	TestEqual(TEXT("trotzdem drei Karten"), Roll(Candidates, 3, Rng, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 }, 0.f, false).Num(), 3);

	// Pity: mindestens eine seltene Karte
	for (int32 Round = 0; Round < 50; ++Round)
	{
		bool bRare = false;
		for (const int32 Key : Roll(Candidates, 3, Rng, {}, 0.f, true))
		{
			bRare |= Candidates[Key].Rarity >= ELARarity::Rare;
		}
		TestTrue(TEXT("garantiert selten"), bRare);
	}

	// Seltenheit: häufige Karten sind früh viel wahrscheinlicher; Seltenes wächst mit dem Fortschritt
	TestTrue(TEXT("Common häufiger als Rare"), RarityWeight(ELARarity::Common, 0.f) > RarityWeight(ELARarity::Rare, 0.f) * 4.f);
	TestTrue(TEXT("Rare später wahrscheinlicher"), RarityWeight(ELARarity::Rare, 1.f) > RarityWeight(ELARarity::Rare, 0.f) * 2.f);
	TestEqual(TEXT("Common bleibt gleich"), RarityWeight(ELARarity::Common, 1.f), RarityWeight(ELARarity::Common, 0.f));

	// leere Kandidaten
	TestEqual(TEXT("nichts zu ziehen"), Roll({}, 3, Rng, {}, 0.f, true).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAShopRulesTest, "LastArrow.Run.PricesAndReserveMakeBuyingRisky",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAShopRulesTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Common kostet Basispreis"), PriceFor(100, ELARarity::Common), 100);
	TestEqual(TEXT("Legendary 2.5x"), PriceFor(100, ELARarity::Legendary), 250);
	TestTrue(TEXT("teurer mit Seltenheit"), PriceFor(100, ELARarity::Rare) > PriceFor(100, ELARarity::Uncommon));
	TestTrue(TEXT("Reserve bleibt"), CanAfford(500, 350, 150));
	TestFalse(TEXT("nicht unter die Reserve"), CanAfford(500, 351, 150));
	TestEqual(TEXT("Kill-Gold mit Bonus"), KillGold(5, 1.2f), 6);
	TestEqual(TEXT("mindestens 1"), KillGold(1, 0.1f), 1);
	TestEqual(TEXT("ohne Basis nichts"), KillGold(0, 5.f), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAVaultSpendTest, "LastArrow.Vault.SpendKeepsTheReserve",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAVaultSpendTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	const int32 Start = Vault->GetGold();
	TestFalse(TEXT("zu teuer"), Vault->SpendGold(Start, 100));
	TestEqual(TEXT("nichts abgezogen"), Vault->GetGold(), Start);
	TestTrue(TEXT("mit Reserve möglich"), Vault->SpendGold(Start - 100, 100));
	TestEqual(TEXT("Reserve bleibt"), Vault->GetGold(), 100);
	TestFalse(TEXT("nicht darunter"), Vault->SpendGold(1, 100));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLARunDirectorTest, "LastArrow.Run.DirectorRunsWaveRewardShopToTheEnd",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLARunDirectorTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAGameState* State = W.MakeGameState();
	LATest::MakeStraightLane(W);
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	ULAEnemyRegistry* Registry = W.World->GetSubsystem<ULAEnemyRegistry>();

	// Kleiner Plan: Welle (2 Kobolde), Belohnung, Shop
	ULADuckTypeData* Type = LATest::MakeDuckType();
	ULARunPlan* Plan = NewObject<ULARunPlan>(GetTransientPackage());
	FLARunStep Wave;
	Wave.Type = ELARunStepType::Wave;
	Wave.PrepTime = 0.f;
	Wave.BonusGold = 40;
	FLAWaveGroup Group;
	Group.Type = Type;
	Group.Count = 2;
	Group.Interval = 0.1f;
	Wave.Groups.Add(Group);
	FLARunStep Reward;
	Reward.Type = ELARunStepType::Reward;
	Reward.OfferCount = 2;
	FLARunStep Shop;
	Shop.Type = ELARunStepType::Shop;
	Shop.OfferCount = 2;
	Plan->Steps = { Wave, Reward, Shop };
	Plan->MaxAlive = 10;

	ULALootPool* Pool = NewObject<ULALootPool>(GetTransientPackage());
	for (int32 i = 0; i < 3; ++i)
	{
		ULAUpgradeDefinition* Upgrade = NewObject<ULAUpgradeDefinition>(GetTransientPackage());
		Upgrade->ShopCost = 100;
		Pool->Upgrades.Add(Upgrade);
	}

	AActor* Buyer = W.Spawn<AActor>();
	ULALoadoutComponent* Loadout = NewObject<ULALoadoutComponent>(Buyer);
	Loadout->RegisterComponent();

	ALARunDirector* Director = W.Spawn<ALARunDirector>();
	Director->StartRun(Plan, Pool);
	TestEqual(TEXT("Welle läuft sofort ohne Vorbereitung"), State->GetRunPhase(), ELARunPhase::Wave);

	W.Tick(1.f);
	TestEqual(TEXT("beide Kobolde gespawnt"), Registry->GetNumDucks(), 2);
	TestEqual(TEXT("Anzeige: 2 übrig"), State->GetEnemiesRemaining(), 2);
	TestEqual(TEXT("noch in der Welle"), State->GetRunPhase(), ELARunPhase::Wave);

	const int32 GoldBefore = Vault->GetGold();
	TArray<ALADuckBase*> Ducks(Registry->GetDucks());
	for (ALADuckBase* Duck : Ducks)
	{
		Duck->GetHealthComponent()->ApplyDamage(100000.f, nullptr, nullptr);
	}
	W.Tick(0.5f);
	TestEqual(TEXT("Belohnung nach der Welle"), State->GetRunPhase(), ELARunPhase::Reward);
	TestTrue(TEXT("Bonusgold und Kill-Gold gutgeschrieben"), Vault->GetGold() >= GoldBefore + 40);
	TestEqual(TEXT("zwei Karten"), State->GetOffers().Num(), 2);

	TestFalse(TEXT("ungültige Karte"), Director->ChooseOffer(Buyer, 5));
	TestTrue(TEXT("Karte wählen"), Director->ChooseOffer(Buyer, 0));
	TestEqual(TEXT("eine Stufe im Run"), Loadout->GetUpgrades().Num(), 1);
	TestEqual(TEXT("danach Shop"), State->GetRunPhase(), ELARunPhase::Shop);
	TestEqual(TEXT("Shop bietet zwei"), State->GetOffers().Num(), 2);
	TestTrue(TEXT("Shop-Karten kosten Gold"), State->GetOffers()[0].Cost > 0);

	// Kaufen
	const int32 Price = State->GetOffers()[0].Cost;
	const int32 Before = Vault->GetGold();
	TestTrue(TEXT("kaufen"), Director->ChooseOffer(Buyer, 0));
	TestEqual(TEXT("Gold abgezogen"), Vault->GetGold(), Before - Price);
	TestTrue(TEXT("als verkauft markiert"), State->GetOffers()[0].bSold);
	TestFalse(TEXT("nicht zweimal"), Director->ChooseOffer(Buyer, 0));
	TestEqual(TEXT("Shop bleibt offen"), State->GetRunPhase(), ELARunPhase::Shop);

	Director->ContinueFromShop();
	TestEqual(TEXT("Gebiet geschafft"), State->GetRunPhase(), ELARunPhase::AreaComplete);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAHeartShopTest, "LastArrow.Run.ShopSellsHeartHealingMaxHeartAndMines",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAHeartShopTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAGameState* State = W.MakeGameState();
	LATest::MakeStraightLane(W);
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	State->SetVault(Vault);

	// Drei Karten im Shop: Heilung (Sofort-Effekt), stärkeres Herz, Goldmine
	ULAUpgradeDefinition* Heal = NewObject<ULAUpgradeDefinition>(GetTransientPackage());
	Heal->HealHeart = 40.f;
	Heal->ShopCost = 50;
	ULAUpgradeDefinition* MaxHeart = NewObject<ULAUpgradeDefinition>(GetTransientPackage());
	MaxHeart->Scope = ELAUpgradeScope::Global;
	MaxHeart->ShopCost = 100;
	FLAStatModifier Mod;
	Mod.Stat = ELAStat::MaxHealth;
	Mod.Op = ELAStatOp::Add;
	Mod.Value = 30.f;
	MaxHeart->Modifiers = { Mod };
	ULAUpgradeDefinition* Mine = NewObject<ULAUpgradeDefinition>(GetTransientPackage());
	Mine->Scope = ELAUpgradeScope::Global;
	Mine->ShopCost = 100;
	Mine->MaxStacks = 2;
	Mine->GrantsFlag = TEXT("GoldMine");
	ULALootPool* Pool = NewObject<ULALootPool>(GetTransientPackage());
	Pool->Upgrades = { Heal, MaxHeart, Mine };

	ULARunPlan* Plan = NewObject<ULARunPlan>(GetTransientPackage());
	FLARunStep Shop;
	Shop.Type = ELARunStepType::Shop;
	Shop.OfferCount = 3;
	Plan->Steps = { Shop };

	AActor* Buyer = W.Spawn<AActor>();
	ULALoadoutComponent* Loadout = NewObject<ULALoadoutComponent>(Buyer);
	Loadout->RegisterComponent();
	ALARunDirector* Director = W.Spawn<ALARunDirector>();
	Director->SetLoadoutOverride(Loadout);
	Director->StartRun(Plan, Pool);
	Vault->AddGold(1000);   // Startgold kommt aus DA_Balance und ändert sich beim Balancing
	TestEqual(TEXT("Shop offen"), State->GetRunPhase(), ELARunPhase::Shop);

	const float BaseMax = Vault->GetMaxHeart();
	// Voll geheilt gibt es keine Heilkarte zu kaufen
	const TArray<FLAOffer> Offers = State->GetOffers();
	TestEqual(TEXT("zwei Karten: die Heilung wird bei vollem Herz nicht angeboten"), Offers.Num(), 2);
	int32 HealIndex = INDEX_NONE;
	int32 MaxIndex = INDEX_NONE;
	int32 MineIndex = INDEX_NONE;
	for (int32 i = 0; i < Offers.Num(); ++i)
	{
		HealIndex = Offers[i].Item == Heal ? i : HealIndex;
		MaxIndex = Offers[i].Item == MaxHeart ? i : MaxIndex;
		MineIndex = Offers[i].Item == Mine ? i : MineIndex;
	}
	TestTrue(TEXT("Heilkarte im Angebot (Herz noch heil: wird gar nicht gezogen)"), HealIndex == INDEX_NONE);
	TestTrue(TEXT("Stärkeres Herz und Mine im Angebot"), MaxIndex != INDEX_NONE && MineIndex != INDEX_NONE);

	// Herz verletzen, nächster Shop würde die Heilung zeigen; hier direkt kaufen: stärkeres Herz
	Vault->DamageHeart(50.f);
	const int32 GoldBefore = Vault->GetGold();
	TestTrue(TEXT("stärkeres Herz kaufen"), Director->ChooseOffer(Buyer, MaxIndex));
	TestTrue(TEXT("Gold bezahlt"), Vault->GetGold() < GoldBefore);
	W.Tick(0.3f);
	TestEqual(TEXT("Maximum steigt"), Vault->GetMaxHeart(), BaseMax + 30.f);
	TestEqual(TEXT("Zuwachs sofort aufgefüllt, Schaden bleibt"), Vault->GetHeart(), BaseMax - 50.f + 30.f);

	// Goldmine kaufen: ein Gebäude entsteht und zahlt Gold
	TestEqual(TEXT("noch keine Mine"), Director->GetNumMines(), 0);
	TestTrue(TEXT("Goldmine kaufen"), Director->ChooseOffer(Buyer, MineIndex));
	W.Tick(0.3f);
	TestEqual(TEXT("eine Goldmine steht"), Director->GetNumMines(), 1);
	int32 Mines = 0;
	for (TActorIterator<ALAGoldMine> It(W.World); It; ++It)
	{
		++Mines;
	}
	TestEqual(TEXT("als Actor im Level"), Mines, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAHeartHealTest, "LastArrow.Run.HealingCardHealsTheHeartAndStaysUnlimited",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAHeartHealTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAGameState* State = W.MakeGameState();
	LATest::MakeStraightLane(W);
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	State->SetVault(Vault);

	ULAUpgradeDefinition* Heal = NewObject<ULAUpgradeDefinition>(GetTransientPackage());
	Heal->HealHeart = 30.f;
	Heal->ShopCost = 40;
	ULALootPool* Pool = NewObject<ULALootPool>(GetTransientPackage());
	Pool->Upgrades = { Heal };
	ULARunPlan* Plan = NewObject<ULARunPlan>(GetTransientPackage());
	FLARunStep Shop;
	Shop.Type = ELARunStepType::Shop;
	Shop.OfferCount = 1;
	Plan->Steps = { Shop, Shop };   // der erste Shop wird übersprungen, damit das Herz erst nach dem Start verletzt werden kann

	AActor* Buyer = W.Spawn<AActor>();
	ULALoadoutComponent* Loadout = NewObject<ULALoadoutComponent>(Buyer);
	Loadout->RegisterComponent();
	ALARunDirector* Director = W.Spawn<ALARunDirector>();
	Director->SetLoadoutOverride(Loadout);
	Director->StartRun(Plan, Pool);
	Vault->DamageHeart(80.f);
	Director->ContinueFromShop();
	TestEqual(TEXT("Heilkarte angeboten"), State->GetOffers().Num(), 1);

	const float HeartBefore = Vault->GetHeart();
	const int32 GoldBefore = Vault->GetGold();
	TestTrue(TEXT("kaufen"), Director->ChooseOffer(Buyer, 0));
	TestEqual(TEXT("Herz +30"), Vault->GetHeart(), HeartBefore + 30.f);
	TestEqual(TEXT("40 Gold bezahlt"), Vault->GetGold(), GoldBefore - 40);
	TestEqual(TEXT("nicht im Run gespeichert"), Loadout->GetUpgrades().Num(), 0);

	// Nicht kaufbar, wenn das Gold fehlt
	ALARunDirector* Poor = W.Spawn<ALARunDirector>();
	Vault->SpendGold(Vault->GetGold(), 0);
	TestEqual(TEXT("Beutel leer"), Vault->GetGold(), 0);
	TestFalse(TEXT("ohne Gold keine Heilung"), Director->ChooseOffer(Buyer, 0));
	(void)Poor;
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAGoldMineTest, "LastArrow.Run.GoldMinePaysGoldWhileTheRunIsActive",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAGoldMineTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAGameState* State = W.MakeGameState();
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	State->SetVault(Vault);
	ALAGoldMine* Mine = W.Spawn<ALAGoldMine>(FVector(2000, 0, 0));
	Mine->InitMine(Vault, 5, 1.f);

	const int32 Start = Vault->GetGold();
	State->SetRunState(ELARunPhase::Wave, 0, 1, 1, TEXT("Test"), 0.0);
	W.Tick(3.3f);
	TestEqual(TEXT("drei Auszahlungen à 5 Gold"), Vault->GetGold(), Start + 15);
	TestEqual(TEXT("Statistik"), Mine->GetTotalPaid(), 15);

	// Im Shop pausiert die Mine
	State->SetRunState(ELARunPhase::Shop, 0, 1, 1, TEXT("Shop"), 0.0);
	W.Tick(3.f);
	TestEqual(TEXT("im Shop keine Auszahlung"), Vault->GetGold(), Start + 15);

	// Mit zerstörtem Herz ist der Run vorbei
	State->SetRunState(ELARunPhase::Wave, 0, 1, 1, TEXT("Test"), 0.0);
	Vault->DamageHeart(1000000.f);
	W.Tick(3.f);
	TestEqual(TEXT("ohne Herz keine Auszahlung"), Vault->GetGold(), Start + 15);
	return true;
}

#endif
