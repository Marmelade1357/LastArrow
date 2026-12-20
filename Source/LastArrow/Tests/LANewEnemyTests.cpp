#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/LADuckTestUtils.h"
#include "Castle/LADefenseStructure.h"
#include "Combat/LAHealthComponent.h"
#include "Enemies/LAEnemyRegistry.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLASummonerTest, "LastArrow.Duck.SummonerCallsReinforcementsUpToItsLimit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLASummonerTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ULADuckTypeData* Minion = LATest::MakeDuckType();
	ULADuckTypeData* Summoner = LATest::MakeDuckType();
	Summoner->SummonType = Minion;
	Summoner->SummonInterval = 1.f;
	Summoner->SummonCount = 2;
	Summoner->SummonLimit = 3;
	ALADuckBase* Boss = LATest::SpawnIdleDuck(W, Summoner, Lane, FVector(800, 0, 100));
	Boss->SetLaneProgress(800.f);
	ULAEnemyRegistry* Registry = W.World->GetSubsystem<ULAEnemyRegistry>();

	W.Tick(0.5f);
	TestEqual(TEXT("noch niemand gerufen"), Registry->GetNumDucks(), 1);
	W.Tick(0.7f);
	TestEqual(TEXT("zwei Kobolde gerufen"), Registry->GetNumDucks(), 3);
	TestEqual(TEXT("gezählt"), Boss->GetSummonedTotal(), 2);
	W.Tick(1.2f);
	TestEqual(TEXT("der dritte füllt das Limit"), Boss->GetSummonedTotal(), 3);
	W.Tick(3.f);
	TestEqual(TEXT("danach ruft er nicht mehr"), Boss->GetSummonedTotal(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLASummonerStartsFarTest, "LastArrow.Duck.SummonerWaitsUntilItIsInTheField",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLASummonerStartsFarTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ULADuckTypeData* Summoner = LATest::MakeDuckType();
	Summoner->SummonType = LATest::MakeDuckType();
	Summoner->SummonInterval = 0.5f;
	ALADuckBase* Boss = LATest::SpawnIdleDuck(W, Summoner, Lane, FVector(0, 0, 100));
	W.Tick(2.f);
	TestEqual(TEXT("am Start ruft er nicht"), Boss->GetSummonedTotal(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLADiggerTest, "LastArrow.Duck.DiggerSurfacesBehindTheGate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLADiggerTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADefenseStructure* Gate = W.Spawn<ALADefenseStructure>(FVector(1500, 0, 250));
	Lane->SetBlockingStructure(Gate);
	ULADuckTypeData* Type = LATest::MakeDuckType();
	Type->DigStartDistance = 450.f;
	Type->DigTime = 1.f;
	ALADuckBase* Digger = LATest::SpawnIdleDuck(W, Type, Lane, FVector(500, 0, 100));
	Digger->SetLaneProgress(500.f);

	W.Tick(0.1f);
	TestFalse(TEXT("weit vom Tor: er läuft noch"), Digger->IsDigging());

	Digger->SetActorLocation(FVector(1100, 0, 100));
	Digger->SetLaneProgress(1100.f);
	W.Tick(0.1f);
	TestTrue(TEXT("nah am Tor: er gräbt"), Digger->IsDigging());
	TestFalse(TEXT("unter der Erde nicht zu treffen"), Digger->IsShootable());
	TestTrue(TEXT("unsichtbar"), Digger->IsHidden());

	W.Tick(1.2f);
	TestFalse(TEXT("danach gräbt er nicht mehr"), Digger->IsDigging());
	TestTrue(TEXT("hinter dem Tor"), Digger->IsPastGate());
	TestTrue(TEXT("weiter als das Tor"), Digger->GetActorLocation().X > 1500.f);
	TestFalse(TEXT("wieder sichtbar"), Digger->IsHidden());
	TestFalse(TEXT("das Tor hält ihn nicht mehr auf"), Digger->IsBlockedByStructure());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLADiggerOpenGateTest, "LastArrow.Duck.DiggerWalksThroughAnOpenGate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLADiggerOpenGateTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADefenseStructure* Gate = W.Spawn<ALADefenseStructure>(FVector(1500, 0, 250));
	Lane->SetBlockingStructure(Gate);
	Gate->DamageStructure(99999.f, nullptr);
	ULADuckTypeData* Type = LATest::MakeDuckType();
	Type->DigStartDistance = 450.f;
	ALADuckBase* Digger = LATest::SpawnIdleDuck(W, Type, Lane, FVector(1100, 0, 100));
	Digger->SetLaneProgress(1100.f);
	W.Tick(0.5f);
	TestFalse(TEXT("ein gefallenes Tor braucht keinen Tunnel"), Digger->IsDigging());
	return true;
}

#endif
