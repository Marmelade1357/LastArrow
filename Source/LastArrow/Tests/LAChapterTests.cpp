#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Core/LAGameState.h"
#include "Enemies/LAEnemyLane.h"
#include "Castle/LADefenseStructure.h"
#include "Castle/LATreasureVault.h"
#include "Run/LAChapterMath.h"
#include "Run/LARunDirector.h"
#include "Run/LARunTypes.h"
#include "Tests/LADuckTestUtils.h"
#include "EngineUtils.h"
#include "Combat/LAHealthComponent.h"
#include "Enemies/LAEnemyRegistry.h"
#include "Enemies/LADuckBase.h"
#include "World/LALayout.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLALanesOrderTest, "LastArrow.Chapter.LaneIndexAndGateTable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLALanesOrderTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Index 0 ist die Mitte"), LALayout::SideOfLaneIndex(0), 0);
	TestEqual(TEXT("Index 1 ist Süd"), LALayout::SideOfLaneIndex(1), -1);
	TestEqual(TEXT("Index 2 ist Nord"), LALayout::SideOfLaneIndex(2), 1);
	TestEqual(TEXT("Index 3 ist Süd außen"), LALayout::SideOfLaneIndex(3), -2);
	TestEqual(TEXT("Index 6 ist Nord ganz außen"), LALayout::SideOfLaneIndex(6), 3);
	TestEqual(TEXT("Stufe 0: drei Wege"), LALayout::LaneCountForStage(0), 3);
	TestEqual(TEXT("Stufe 2: sieben Wege"), LALayout::LaneCountForStage(2), 7);
	TestEqual(TEXT("Stufe wird begrenzt"), LALayout::LaneCountForStage(9), 7);
	for (int32 Index = 0; Index < 7; ++Index)
	{
		const int32 Side = LALayout::SideOfLaneIndex(Index);
		const TArray<FVector2D> Lane = LALayout::Lane(Side);
		TestTrue(TEXT("Weg hat Punkte"), Lane.Num() > 10);
		TestEqual(TEXT("beginnt am Tor der Koboldburg"), Lane[0].X, LALayout::EnemySpawnX, 0.001);
		TestEqual(TEXT("endet vor dem passenden Tor"), Lane.Last().Y, LALayout::GateY(Side), 1.0);
	}
	TestTrue(TEXT("Tore liegen weiter auseinander"), LALayout::GateY(2) > LALayout::GateY(1) && LALayout::GateY(3) > LALayout::GateY(2));
	TestTrue(TEXT("Spielfeld wächst mit der Stufe"), LALayout::PlayMaxAbsYForStage(1) > LALayout::PlayMaxAbsYForStage(0) && LALayout::PlayMaxAbsYForStage(2) > LALayout::PlayMaxAbsYForStage(1));
	FVector Far(-5000.0, 6000.0, 0.0);
	TestTrue(TEXT("Stufe 0 hält den Spieler zurück"), LALayout::ClampToPlayArea(Far, 0));
	FVector Wide(-5000.0, 3600.0, 0.0);
	TestFalse(TEXT("Stufe 1 lässt ihn weiter hinaus"), LALayout::ClampToPlayArea(Wide, 1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAChapterBuildTest, "LastArrow.Chapter.NextChapterIsBiggerAndUsesNewLanes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAChapterBuildTest::RunTest(const FString& Parameters)
{
	ULADuckTypeData* Type = LATest::MakeDuckType();
	FLARunStep Wave;
	Wave.Type = ELARunStepType::Wave;
	Wave.Title = FText::FromString(TEXT("Welle 1"));
	Wave.HealthMultiplier = 1.f;
	Wave.BonusGold = 30;
	FLAWaveGroup Group;
	Group.Type = Type;
	Group.Count = 10;
	Group.Interval = 2.f;
	Wave.Groups.Add(Group);
	FLARunStep Reward;
	Reward.Type = ELARunStepType::Reward;
	Reward.Title = FText::FromString(TEXT("Belohnung"));
	const TArray<FLARunStep> Base = { Wave, Reward };

	const TArray<FLARunStep> One = LAChapter::Build(Base, 1);
	TestEqual(TEXT("Auftakt plus Grundplan"), One.Num(), 3);
	TestTrue(TEXT("Auftakt ist eine Belohnung"), One[0].Type == ELARunStepType::Reward);
	TestTrue(TEXT("zäher"), One[1].HealthMultiplier > Wave.HealthMultiplier);
	TestTrue(TEXT("mehr Gold"), One[1].BonusGold > Wave.BonusGold);
	TestTrue(TEXT("mehr Kobolde in der ersten Gruppe"), One[1].Groups[0].Count > Group.Count);
	TestTrue(TEXT("Gruppen für die zwei neuen Wege"), One[1].Groups.Num() == 3);
	TestEqual(TEXT("erster neuer Weg"), One[1].Groups[1].Lane, 3);
	TestEqual(TEXT("zweiter neuer Weg"), One[1].Groups[2].Lane, 4);
	TestEqual(TEXT("Belohnungen bleiben Belohnungen"), One[2].Groups.Num(), 0);

	const TArray<FLARunStep> Two = LAChapter::Build(Base, 2);
	TestEqual(TEXT("Kapitel 2: Wege 5 und 6"), Two[1].Groups.Last().Lane, 6);
	const TArray<FLARunStep> Three = LAChapter::Build(Base, 3);
	TestEqual(TEXT("Kapitel 3: keine neuen Wege mehr, nur mehr Gegner"), Three[1].Groups.Num(), 1);
	TestTrue(TEXT("immer größer"), Three[1].Groups[0].Count > Two[1].Groups[0].Count);
	TestTrue(TEXT("immer zäher"), LAChapter::HealthFactor(3) > LAChapter::HealthFactor(2));
	TestTrue(TEXT("mehr gleichzeitig"), LAChapter::MaxAliveFor(24, 2) > LAChapter::MaxAliveFor(24, 1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAEndlessRunTest, "LastArrow.Chapter.EndlessRunExpandsTheCastleAfterTheBoss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAEndlessRunTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAGameState* State = W.MakeGameState();
	LATest::MakeStraightLane(W);
	W.Spawn<ALATreasureVault>();
	ULADuckTypeData* Type = LATest::MakeDuckType();
	ULARunPlan* Plan = NewObject<ULARunPlan>(GetTransientPackage());
	FLARunStep Boss;
	Boss.Type = ELARunStepType::Boss;
	Boss.PrepTime = 0.f;
	FLAWaveGroup Group;
	Group.Type = Type;
	Group.Count = 1;
	Group.Interval = 0.1f;
	Boss.Groups.Add(Group);
	Plan->Steps = { Boss };
	Plan->MaxAlive = 8;
	ULALootPool* Pool = NewObject<ULALootPool>(GetTransientPackage());

	ALARunDirector* Director = W.Spawn<ALARunDirector>();
	Director->StartRun(Plan, Pool, true);
	TestEqual(TEXT("Stufe 0 am Anfang"), State->GetStage(), 0);
	TestEqual(TEXT("ein Weg im Test"), Director->GetStage(), 0);
	W.Tick(1.f);
	const int32 StepsBefore = Director->GetPlan()->Steps.Num();
	TestEqual(TEXT("Boss ist der einzige Schritt"), StepsBefore, 1);
	// Boss besiegen
	ULAEnemyRegistry* Registry = W.World->GetSubsystem<ULAEnemyRegistry>();
	TArray<ALADuckBase*> Ducks(Registry->GetDucks());
	for (ALADuckBase* Duck : Ducks)
	{
		Duck->GetHealthComponent()->ApplyDamage(100000.f, nullptr, nullptr);
	}
	W.Tick(0.5f);
	TestTrue(TEXT("das Gebiet ist nicht zu Ende"), State->GetRunPhase() != ELARunPhase::AreaComplete);
	TestEqual(TEXT("Burgstufe 1"), State->GetStage(), 1);
	TestEqual(TEXT("ein Kapitel geschafft"), State->GetChapter(), 1);
	TestTrue(TEXT("neue Schritte angehängt"), Director->GetPlan()->Steps.Num() > StepsBefore);
	int32 NewGates = 0;
	for (TActorIterator<ALADefenseStructure> It(W.World); It; ++It)
	{
		++NewGates;
	}
	TestEqual(TEXT("zwei neue Tore"), NewGates, 2);
	int32 Lanes = 0;
	for (TActorIterator<ALAEnemyLane> It(W.World); It; ++It)
	{
		++Lanes;
	}
	TestEqual(TEXT("ein Weg im Test plus zwei neue"), Lanes, 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLANoWayAroundTheDomeTest, "LastArrow.Chapter.PlayerCannotWalkAroundTheShield",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLANoWayAroundTheDomeTest::RunTest(const FString& Parameters)
{
	// Am Rand der Kuppel entlang nach Osten gehen darf nicht hinter die Koboldburg führen, auf keiner Burgstufe
	for (int32 Stage = 0; Stage <= LALayout::MaxStage; ++Stage)
	{
		for (const double Y : { 3050.0, 3150.0, 3600.0, 5000.0 })
		{
			FVector Beyond(2500.0, Y, 100.0);
			LALayout::ClampToPlayArea(Beyond, Stage);
			TestTrue(TEXT("nicht östlich der Kuppelmitte"), Beyond.X <= LALayout::ShieldCenterX + 0.01);
			FVector Mirror(2500.0, -Y, 100.0);
			LALayout::ClampToPlayArea(Mirror, Stage);
			TestTrue(TEXT("auch auf der anderen Seite nicht"), Mirror.X <= LALayout::ShieldCenterX + 0.01);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAJumpToChapterTest, "LastArrow.Chapter.DevCommandJumpsToAChapter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAJumpToChapterTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAGameState* State = W.MakeGameState();
	LATest::MakeStraightLane(W);
	W.Spawn<ALATreasureVault>();
	ULADuckTypeData* Type = LATest::MakeDuckType();
	ULARunPlan* Plan = NewObject<ULARunPlan>(GetTransientPackage());
	FLARunStep Wave;
	Wave.Type = ELARunStepType::Wave;
	Wave.PrepTime = 0.f;
	FLAWaveGroup Group;
	Group.Type = Type;
	Group.Count = 1;
	Group.Interval = 0.1f;
	Wave.Groups.Add(Group);
	FLARunStep Boss = Wave;
	Boss.Type = ELARunStepType::Boss;
	Plan->Steps = { Wave, Boss };
	Plan->MaxAlive = 8;
	ALARunDirector* Director = W.Spawn<ALARunDirector>();
	Director->StartRun(Plan, NewObject<ULALootPool>(GetTransientPackage()), true);
	W.Tick(0.5f);
	TestEqual(TEXT("Kapitel 1 am Anfang"), Director->GetChapterNumber(), 1);

	TestTrue(TEXT("zu Kapitel 3 springen"), Director->JumpToChapter(3));
	W.Tick(0.2f);
	TestEqual(TEXT("Kapitel 3"), Director->GetChapterNumber(), 3);
	TestEqual(TEXT("Burgstufe 2 wie nach zwei Bossen"), State->GetStage(), 2);
	TestEqual(TEXT("im Kapitel 3 (zwei Kapitel dahinter)"), State->GetChapter(), 2);

	// Zurück auf Kapitel 1 setzt den Plan an den Anfang, die Burg bleibt
	TestTrue(TEXT("zurück zu Kapitel 1"), Director->JumpToChapter(1));
	W.Tick(0.2f);
	TestEqual(TEXT("Burg bleibt ausgebaut"), State->GetStage(), 2);
	return true;
}

#endif
