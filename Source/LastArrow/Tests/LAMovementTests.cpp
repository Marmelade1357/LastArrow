#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/LADuckTestUtils.h"
#include "AIController.h"
#include "Castle/LADefenseStructure.h"
#include "Enemies/StateTree/LADuckMovement.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAForwardTargetTest, "LastArrow.Movement.ForwardTargetStopsAtGate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAForwardTargetTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADefenseStructure* Gate = W.Spawn<ALADefenseStructure>(FVector(1500, 0, 250));
	Lane->SetBlockingStructure(Gate);
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, LATest::MakeDuckType(), Lane, FVector(0, 0, 100));

	FVector Location;
	float Distance = 0.f;
	bool bGate = false;

	TestTrue(TEXT("vom Start"), LADuckMovement::PickForwardTarget(*Duck, Location, Distance, bGate));
	TestEqual(TEXT("erst Punkt 1"), Distance, 1000.f, 1.f);
	TestFalse(TEXT("noch nicht das Tor"), bGate);

	Duck->SetLaneProgress(1000.f);
	TestTrue(TEXT("ab Punkt 1"), LADuckMovement::PickForwardTarget(*Duck, Location, Distance, bGate));
	TestTrue(TEXT("jetzt das Tor"), bGate);
	TestEqual(TEXT("Angriffspunkt"), Distance, 1350.f, 1.f);

	// Review Focus 2: gefallenes Tor wird übersprungen
	Duck->SetLaneProgress(1350.f);
	Gate->DamageStructure(99999.f, nullptr);
	TestTrue(TEXT("nach dem Fall"), LADuckMovement::PickForwardTarget(*Duck, Location, Distance, bGate));
	TestFalse(TEXT("kein Tor-Ziel mehr"), bGate);
	TestEqual(TEXT("Punkt 2"), Distance, 2000.f, 1.f);

	Duck->SetLaneProgress(3000.f);
	TestFalse(TEXT("am Ende kein Ziel"), LADuckMovement::PickForwardTarget(*Duck, Location, Distance, bGate));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLABackwardTargetTest, "LastArrow.Movement.BackwardTargetToSpawn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLABackwardTargetTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, LATest::MakeDuckType(), Lane, FVector(3000, 0, 100));
	FVector Location;
	float Distance = 0.f;

	Duck->SetLaneProgress(3000.f);
	TestTrue(TEXT("vom Ende"), LADuckMovement::PickBackwardTarget(*Duck, Location, Distance));
	TestEqual(TEXT("Punkt 2"), Distance, 2000.f, 1.f);
	Duck->SetLaneProgress(0.f);
	TestFalse(TEXT("am Spawn kein Ziel"), LADuckMovement::PickBackwardTarget(*Duck, Location, Distance));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAPollReachTest, "LastArrow.Movement.PollReachedWithinRadius",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAPollReachTest::RunTest(const FString& Parameters)
{
	// Review Focus 1: im Gedränge zählt "nah genug" als angekommen
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, LATest::MakeDuckType(), Lane, FVector(1000, 0, 100));
	AAIController* Controller = W.Spawn<AAIController>();
	Controller->Possess(Duck);

	TestTrue(TEXT("350 uu weg, Radius 400"),
		LADuckMovement::Poll(*Controller, FVector(1350, 0, 0), 400.f) == LADuckMovement::EResult::Reached);
	TestTrue(TEXT("350 uu weg, Radius 150, steht"),
		LADuckMovement::Poll(*Controller, FVector(1350, 0, 0), 150.f) == LADuckMovement::EResult::Failed);
	return true;
}

#endif
