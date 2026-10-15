#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/LADuckTestUtils.h"
#include "Debug/LATestSpawner.h"
#include "Enemies/LAEnemyRegistry.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLASpawnerTest, "LastArrow.Spawner.RespectsMaxAliveAndRunOver",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLASpawnerTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAGameState* GameState = W.MakeGameState();
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALATestSpawner* Spawner = W.Spawn<ALATestSpawner>();
	FLATestSpawnEntry Entry;
	Entry.Type = LATest::MakeDuckType();
	Entry.Lane = Lane;
	Spawner->SetEntries({ Entry });
	Spawner->SetMaxAlive(2);
	ULAEnemyRegistry* Registry = W.World->GetSubsystem<ULAEnemyRegistry>();

	TestNotNull(TEXT("1. Ente"), Spawner->SpawnStep());
	ALADuckBase* Second = Spawner->SpawnStep();
	TestNotNull(TEXT("2. Ente"), Second);
	TestNull(TEXT("MaxAlive erreicht"), Spawner->SpawnStep());
	TestEqual(TEXT("zwei leben"), Registry->GetNumDucks(), 2);

	Second->Destroy();
	GameState->SetRunOver();
	TestNull(TEXT("Run vorbei: kein Spawn mehr"), Spawner->SpawnStep());
	TestEqual(TEXT("eine lebt"), Registry->GetNumDucks(), 1);
	return true;
}

#endif
