#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/LADuckTestUtils.h"
#include "Castle/LADefenseStructure.h"
#include "Castle/LATreasureVault.h"
#include "Combat/LAHealthComponent.h"
#include "Core/LAGameState.h"
#include "Run/LAChapterMath.h"
#include "Run/LARunDirector.h"
#include "Run/LARunMath.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLACastleSinkMathTest, "LastArrow.Run.CastleSinkPricesGrowAndBossesGrowSlower",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLACastleSinkMathTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("erste Herz-Stufe"), LARun::HeartUpgradeCost(0), 150);
	TestTrue(TEXT("Herz-Preise wachsen"), LARun::HeartUpgradeCost(5) > LARun::HeartUpgradeCost(4) * 1.2f);
	TestEqual(TEXT("erste Tor-Stufe"), LARun::GateUpgradeCost(0), 200);
	TestTrue(TEXT("Tor-Preise wachsen"), LARun::GateUpgradeCost(6) > LARun::GateUpgradeCost(5));
	TestTrue(TEXT("Torleben wächst je Stufe"), FMath::IsNearlyEqual(LARun::GateHealthFactor(4), 2.f));
	for (int32 Chapter = 1; Chapter < 8; ++Chapter)
	{
		TestTrue(TEXT("Boss wächst, aber langsamer als normale Kobolde"),
			LAChapter::BossHealthFactor(Chapter) > LAChapter::BossHealthFactor(Chapter - 1) && LAChapter::BossHealthFactor(Chapter) < LAChapter::HealthFactor(Chapter));
	}
	TArray<FLARunStep> Base;
	FLARunStep Wave;
	Wave.Type = ELARunStepType::Wave;
	Wave.HealthMultiplier = 1.f;
	FLARunStep Boss = Wave;
	Boss.Type = ELARunStepType::Boss;
	Base = { Wave, Boss };
	const TArray<FLARunStep> Built = LAChapter::Build(Base, 2);
	TestTrue(TEXT("Boss im Kapitel hat weniger Faktor als die Welle"), Built.Last().HealthMultiplier < Built[Built.Num() - 2].HealthMultiplier);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLACastleSinkBuyTest, "LastArrow.Run.CastleSinksCostGoldAndTakeEffect",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLACastleSinkBuyTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAGameState* State = W.MakeGameState();
	LATest::MakeStraightLane(W);
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	ALADefenseStructure* Gate = W.Spawn<ALADefenseStructure>(FVector(1500, 0, 250));
	ULARunPlan* Plan = NewObject<ULARunPlan>(GetTransientPackage());
	FLARunStep Reward;
	Reward.Type = ELARunStepType::Reward;
	Plan->Steps = { Reward, Reward };
	ALARunDirector* Director = W.Spawn<ALARunDirector>();
	Director->StartRun(Plan, NewObject<ULALootPool>(GetTransientPackage()), true);
	W.Tick(0.3f);

	Vault->AddGold(2000 - Vault->GetGold());
	const float Max = Vault->GetMaxHeart();
	TestFalse(TEXT("ein volles Herz muss nicht geheilt werden"), Director->BuyCastleUpgrade(0));

	Vault->DamageHeart(100.f);
	const int32 Gold0 = Vault->GetGold();
	TestTrue(TEXT("Herz heilen"), Director->BuyCastleUpgrade(0));
	TestEqual(TEXT("kostet Gold"), Vault->GetGold(), Gold0 - LARun::HeartHealCost);

	TestTrue(TEXT("Herz ausbauen"), Director->BuyCastleUpgrade(1));
	TestEqual(TEXT("mehr Höchstleben"), Vault->GetMaxHeart(), Max + LARun::HeartUpgradeAmount);
	TestEqual(TEXT("Stufe 1"), State->GetHeartLevel(), 1);

	const float GateBefore = Gate->GetHealth()->GetMaxHealth();
	TestTrue(TEXT("Tore verstärken"), Director->BuyCastleUpgrade(2));
	TestTrue(TEXT("mehr Torleben"), FMath::IsNearlyEqual(Gate->GetHealth()->GetMaxHealth(), GateBefore * 1.25f, 0.5f));
	TestEqual(TEXT("Torstufe 1"), State->GetGateLevel(), 1);

	Vault->SpendGold(Vault->GetGold(), 0);
	TestFalse(TEXT("ohne Gold geht nichts"), Director->BuyCastleUpgrade(2));
	TestEqual(TEXT("Stufe bleibt"), State->GetGateLevel(), 1);
	return true;
}

#endif
