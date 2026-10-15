#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Weapons/LABallisticsMath.h"
#include "Weapons/LABowTypes.h"
#include "World/LALayout.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLABallisticsDropTest, "LastArrow.Ballistics.ArrowsDropVisibly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLABallisticsDropTest::RunTest(const FString& Parameters)
{
	const FLABowStats Stats;
	// Voll gespannt: auf 60 m (6000) fällt der Pfeil spürbar, auf 90 m deutlich mehr
	const float DropNear = LABallistics::FlatDrop(6000.f, Stats.MaxSpeed, Stats.MaxGravity);
	const float DropFar = LABallistics::FlatDrop(9000.f, Stats.MaxSpeed, Stats.MaxGravity);
	TestTrue(TEXT("auf 60 m mindestens 1,5 m Fall"), DropNear > 150.f);
	TestTrue(TEXT("auf 90 m deutlich mehr"), DropFar > DropNear * 2.f);
	// Ein schwach gespannter Schnellschuss fällt viel stärker
	TestTrue(TEXT("Schnellschuss fällt mehr"), LABallistics::FlatDrop(3000.f, Stats.MinSpeed, Stats.MinGravity) > LABallistics::FlatDrop(3000.f, Stats.MaxSpeed, Stats.MaxGravity) * 3.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLABallisticsRangeTest, "LastArrow.Ballistics.FortIsProtectedButGateIsInRange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLABallisticsRangeTest::RunTest(const FString& Parameters)
{
	// Vom östlichsten Punkt der Burg (Vordermauer x = -8500) bis zum Tor der Koboldburg
	const double Distance = LALayout::EnemyFortGateX - (-8500.0);
	TestTrue(TEXT("Wer das Tor verlässt, kann beschossen werden"), Distance < LABallistics::MaxRange);
	TestTrue(TEXT("aber nicht weiter als die Reichweite plus Puffer"), Distance > LABallistics::MaxRange * 0.7);
	TestTrue(TEXT("Kobold im Hof ist geschützt"), LALayout::InEnemyFort(500.0, 0.0));
	TestTrue(TEXT("Kobold am Thronturm ist geschützt"), LALayout::InEnemyFort(800.0, 1000.0));
	TestFalse(TEXT("Kobold vor dem Tor nicht"), LALayout::InEnemyFort(-700.0, 0.0));
	TestFalse(TEXT("Kobold an der Brücke nicht"), LALayout::InEnemyFort(-2000.0, 0.0));
	return true;
}

#endif
