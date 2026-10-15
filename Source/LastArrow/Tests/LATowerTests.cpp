#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Castle/LATreasureVault.h"
#include "Combat/LAHealthComponent.h"
#include "Core/LAGameState.h"
#include "Enemies/LADuckBase.h"
#include "Enemies/LAEnemyLane.h"
#include "Enemies/LAEnemyRegistry.h"
#include "Tests/LADuckTestUtils.h"
#include "Towers/LATower.h"
#include "Towers/LATowerMath.h"
#include "Towers/LATowerSite.h"
#include "World/LALayout.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLATowerRulesTest, "LastArrow.Tower.UpgradeRulesAndStats",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLATowerRulesTest::RunTest(const FString& Parameters)
{
	using namespace LATower;
	TestTrue(TEXT("am Anfang geht jeder Weg"), CanUpgrade(0, 0, EPath::Rapid) && CanUpgrade(0, 0, EPath::Power));
	TestFalse(TEXT("Stufe 3 ist das Ende"), CanUpgrade(3, 0, EPath::Rapid));
	TestTrue(TEXT("der andere Weg darf bis 2"), CanUpgrade(3, 1, EPath::Power));
	TestFalse(TEXT("aber nicht auf 3"), CanUpgrade(3, 2, EPath::Power));
	TestFalse(TEXT("beide Wege gleichzeitig auf 3 gibt es nicht"), CanUpgrade(2, 3, EPath::Rapid));

	const FStats Base = Resolve(EKind::Bow, 0, 0);
	TestEqual(TEXT("ein Pfeil in der Grundausführung"), Base.Arrows, 1);
	TestTrue(TEXT("Schnellfeuer feuert schneller"), Resolve(EKind::Bow, 1, 0).Interval < Base.Interval);
	TestEqual(TEXT("Doppelschuss ab Stufe 2"), Resolve(EKind::Bow, 2, 0).Arrows, 2);
	TestTrue(TEXT("Dauerfeuer schlägt alles"), ArrowsPerSecond(Resolve(EKind::Bow, 3, 0)) > 3.f * ArrowsPerSecond(Base));
	TestTrue(TEXT("Durchschlag macht mehr Schaden"), Resolve(EKind::Bow, 0, 1).Damage > Base.Damage);
	TestTrue(TEXT("Feuerpfeile brennen"), Resolve(EKind::Bow, 0, 2).BurnDps > 0.f);
	TestTrue(TEXT("Stufe 3 explodiert"), Resolve(EKind::Bow, 0, 3).ExplosionRadius > 0.f);
	TestEqual(TEXT("Grundausführung ohne Zusatz"), Base.ExplosionRadius, 0.f);
	TestEqual(TEXT("Stufen werden begrenzt"), Resolve(EKind::Bow, 9, 9).Arrows, 2);

	TestEqual(TEXT("Gesamtkosten"), SpentGold(EKind::Bow, 1, 1), BuildCost(EKind::Bow) + UpgradeCost(EPath::Rapid, 1) + UpgradeCost(EPath::Power, 1));
	TestTrue(TEXT("Verkauf bringt weniger als Kauf"), SellValue(EKind::Bow, 2, 1) < SpentGold(EKind::Bow, 2, 1));
	for (int32 Side = -3; Side <= 3; ++Side)
	{
		TestEqual(TEXT("zwei Plätze je Tor"), SitesForSide(Side).Num(), 2);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLATowerTargetTest, "LastArrow.Tower.PicksTheRightTarget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLATowerTargetTest::RunTest(const FString& Parameters)
{
	TArray<ALATower::FCandidate> Candidates;
	Candidates.Add({ 0, 1500.f, 100.f, 30.f });    // nah, hinten, schwach
	Candidates.Add({ 1, 1000.f, 900.f, 20.f });    // am weitesten gelaufen
	Candidates.Add({ 2, 1700.f, 400.f, 250.f });   // am zähesten
	TestEqual(TEXT("Erster = weitester Fortschritt"), ALATower::PickTarget(Candidates, LATower::ETarget::First), 1);
	TestEqual(TEXT("Stärkster = meiste Leben"), ALATower::PickTarget(Candidates, LATower::ETarget::Strong), 2);
	TestEqual(TEXT("Nächster = kleinste Entfernung"), ALATower::PickTarget(Candidates, LATower::ETarget::Close), 1);
	TestEqual(TEXT("ohne Ziele nichts"), ALATower::PickTarget({}, LATower::ETarget::First), INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLATowerSiteTest, "LastArrow.Tower.SiteBuildsUpgradesAndSells",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLATowerSiteTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAGameState* State = W.MakeGameState();
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	State->SetVault(Vault);
	Vault->AddGold(5000 - Vault->GetGold());
	ALATowerSite* Site = W.Spawn<ALATowerSite>();

	TestFalse(TEXT("ohne Turm kein Upgrade"), Site->Perform(ELATowerAction::UpgradeRapid));
	TestTrue(TEXT("bauen"), Site->Perform(ELATowerAction::Build));
	TestEqual(TEXT("Gold abgezogen"), Vault->GetGold(), 5000 - LATower::BuildCost(LATower::EKind::Bow));
	TestNotNull(TEXT("Turm steht"), Site->GetTower());
	TestFalse(TEXT("nicht zweimal bauen"), Site->Perform(ELATowerAction::Build));

	const int32 Before = Vault->GetGold();
	TestTrue(TEXT("Schnellfeuer 1"), Site->Perform(ELATowerAction::UpgradeRapid));
	TestEqual(TEXT("Stufe gestiegen"), Site->GetTower()->GetTier(LATower::EPath::Rapid), 1);
	TestEqual(TEXT("Gold bezahlt"), Vault->GetGold(), Before - LATower::UpgradeCost(LATower::EPath::Rapid, 1));
	TestTrue(TEXT("Schnellfeuer 2"), Site->Perform(ELATowerAction::UpgradeRapid));
	TestTrue(TEXT("Schnellfeuer 3"), Site->Perform(ELATowerAction::UpgradeRapid));
	TestFalse(TEXT("Stufe 4 gibt es nicht"), Site->Perform(ELATowerAction::UpgradeRapid));
	TestTrue(TEXT("Durchschlag 1"), Site->Perform(ELATowerAction::UpgradePower));
	TestTrue(TEXT("Durchschlag 2"), Site->Perform(ELATowerAction::UpgradePower));
	TestFalse(TEXT("Durchschlag 3 geht nicht neben Schnellfeuer 3"), Site->Perform(ELATowerAction::UpgradePower));

	const LATower::ETarget Mode = Site->GetTower()->GetTargetMode();
	TestTrue(TEXT("Zielwahl wechseln"), Site->Perform(ELATowerAction::CycleTarget));
	TestTrue(TEXT("Zielwahl hat sich geändert"), Site->GetTower()->GetTargetMode() != Mode);

	const int32 Value = Site->GetTower()->GetSellValue();
	const int32 GoldNow = Vault->GetGold();
	TestTrue(TEXT("verkaufen"), Site->Perform(ELATowerAction::Sell));
	TestEqual(TEXT("Verkaufsgold gutgeschrieben"), Vault->GetGold(), GoldNow + Value);
	TestNull(TEXT("Platz ist wieder frei"), Site->GetTower());

	// Arm kann sich nichts leisten
	Vault->SpendGold(Vault->GetGold(), 0);
	TestFalse(TEXT("ohne Gold kein Turm"), Site->Perform(ELATowerAction::Build));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLATowerShootsTest, "LastArrow.Tower.ShootsAtDucksInRange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLATowerShootsTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAGameState* State = W.MakeGameState();
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	State->SetVault(Vault);
	ALATower* Tower = W.World->SpawnActor<ALATower>(FVector(-8000.0, 0.0, 0.0), FRotator::ZeroRotator);
	Tower->Setup(LATower::EKind::Bow);
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ULADuckTypeData* Type = LATest::MakeDuckType();
	// Kobold weit weg: kein Schuss; Kobold in Reichweite: Schuss
	LATest::SpawnIdleDuck(W, Type, Lane, FVector(-3000.0, 0.0, 100.0));
	W.Tick(1.f);
	TestEqual(TEXT("kein Ziel in Reichweite, kein Schuss"), Tower->GetShotsFired(), 0);
	LATest::SpawnIdleDuck(W, Type, Lane, FVector(-6600.0, 0.0, 100.0));
	for (int32 Frame = 0; Frame < 80; ++Frame)
	{
		W.Tick(0.05f);
	}
	TestTrue(TEXT("Kobold in Reichweite wird beschossen"), Tower->GetShotsFired() > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLATowerUpgradeAllTest, "LastArrow.Tower.UpgradeAllRaisesEveryTower",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLATowerUpgradeAllTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAGameState* State = W.MakeGameState();
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	State->SetVault(Vault);
	Vault->AddGold(2000 - Vault->GetGold());
	ALATowerSite* A = W.Spawn<ALATowerSite>();
	ALATowerSite* B = W.Spawn<ALATowerSite>();
	A->Perform(ELATowerAction::Build);
	B->Perform(ELATowerAction::Build);
	B->Perform(ELATowerAction::UpgradeRapid);   // B ist schon eine Stufe weiter

	int32 Count = 0;
	int32 Cost = 0;
	ALATowerSite::CountUpgradable(W.World, LATower::EPath::Rapid, Count, Cost);
	TestEqual(TEXT("beide koennen verbessert werden"), Count, 2);
	TestEqual(TEXT("Gesamtkosten"), Cost, LATower::UpgradeCost(LATower::EPath::Rapid, 1) + LATower::UpgradeCost(LATower::EPath::Rapid, 2));

	TestTrue(TEXT("alle Tuerme Schnellfeuer +1"), A->Perform(ELATowerAction::UpgradeAllRapid));
	TestEqual(TEXT("A auf Stufe 1"), A->GetTower()->GetTier(LATower::EPath::Rapid), 1);
	TestEqual(TEXT("B auf Stufe 2"), B->GetTower()->GetTier(LATower::EPath::Rapid), 2);

	// Ohne Gold geschieht nichts
	Vault->SpendGold(Vault->GetGold(), 0);
	TestFalse(TEXT("ohne Gold keine Verbesserung"), A->Perform(ELATowerAction::UpgradeAllPower));
	return true;
}

#endif
