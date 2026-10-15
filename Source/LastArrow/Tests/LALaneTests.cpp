#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/LATestWorld.h"
#include "Castle/LADefenseStructure.h"
#include "Combat/LACombatTarget.h"
#include "Combat/LAHealthComponent.h"
#include "Components/BoxComponent.h"
#include "Enemies/LAEnemyLane.h"

namespace
{
	/** Gerade Lane entlang X: Punkte bei 0, 1000, 2000, 3000. */
	ALAEnemyLane* MakeLane(FLATestWorld& W)
	{
		ALAEnemyLane* Lane = W.Spawn<ALAEnemyLane>();
		Lane->SetLanePoints({ FVector(0, 0, 0), FVector(1000, 0, 0), FVector(2000, 0, 0), FVector(3000, 0, 0) });
		return Lane;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAStructureDamageTest, "LastArrow.Structure.DestroyedAtZeroHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAStructureDamageTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALADefenseStructure* Gate = W.Spawn<ALADefenseStructure>();
	TestEqual(TEXT("Start-HP"), Gate->GetHealth()->GetHealth(), 1000.f);
	TestEqual(TEXT("Teilschaden"), Gate->DamageStructure(400.f, nullptr), 400.f);
	TestFalse(TEXT("steht noch"), Gate->IsDestroyed());
	Gate->DamageStructure(5000.f, nullptr);
	TestTrue(TEXT("zerstört"), Gate->IsDestroyed());
	TestTrue(TEXT("keine Kollision mehr"), Gate->GetBlocker()->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	TestFalse(TEXT("nicht mehr navigationsrelevant"), Gate->GetBlocker()->CanEverAffectNavigation());
	TestEqual(TEXT("kein Schaden nach Zerstörung"), Gate->DamageStructure(10.f, nullptr), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAStructureNoArrowTargetTest, "LastArrow.Structure.IsNotACombatTarget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAStructureNoArrowTargetTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALADefenseStructure* Gate = W.Spawn<ALADefenseStructure>();
	TestNull(TEXT("Pfeile dürfen das Tor nicht verletzen"), Cast<ILACombatTarget>(Gate));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLALanePointsTest, "LastArrow.Lane.PointSearch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLALanePointsTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = MakeLane(W);
	TestEqual(TEXT("Länge"), Lane->GetLength(), 3000.f, 1.f);
	TestEqual(TEXT("Punkte"), Lane->GetNumPoints(), 4);
	TestEqual(TEXT("next(0)"), Lane->FindNextPointIndex(0.f), 1);
	TestEqual(TEXT("next(1000)"), Lane->FindNextPointIndex(1000.f), 2);
	TestEqual(TEXT("next(1500)"), Lane->FindNextPointIndex(1500.f), 2);
	TestEqual(TEXT("next(Ende)"), Lane->FindNextPointIndex(3000.f), INDEX_NONE);
	TestEqual(TEXT("prev(Ende)"), Lane->FindPrevPointIndex(3000.f), 2);
	TestEqual(TEXT("prev(1000)"), Lane->FindPrevPointIndex(1000.f), 0);
	TestEqual(TEXT("prev(0)"), Lane->FindPrevPointIndex(0.f), INDEX_NONE);
	TestTrue(TEXT("Punkt 2"), Lane->GetPointLocation(2).Equals(FVector(2000, 0, 0), 1.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLALaneGateTest, "LastArrow.Lane.GateDistanceAndBlocking",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLALaneGateTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = MakeLane(W);
	TestEqual(TEXT("ohne Tor"), Lane->GetGateDistance(), -1.f);
	TestFalse(TEXT("ohne Tor blockiert nichts"), Lane->IsGateBlocking());

	ALADefenseStructure* Gate = W.Spawn<ALADefenseStructure>(FVector(1500, 0, 250));
	Lane->SetBlockingStructure(Gate);
	TestEqual(TEXT("Tor-Distanz"), Lane->GetGateDistance(), 1500.f, 1.f);
	TestEqual(TEXT("Angriffspunkt 150 davor"), Lane->GetGateAttackDistance(), 1350.f, 1.f);
	TestTrue(TEXT("Angriffsort"), Lane->GetGateAttackLocation().Equals(FVector(1350, 0, 0), 1.f));
	TestEqual(TEXT("Reichweite im Gedränge"), Lane->GetGateReachRadius(), 400.f);
	TestTrue(TEXT("blockiert"), Lane->IsGateBlocking());

	Gate->DamageStructure(99999.f, nullptr);
	TestFalse(TEXT("gefallenes Tor blockiert nicht"), Lane->IsGateBlocking());
	return true;
}

#endif
