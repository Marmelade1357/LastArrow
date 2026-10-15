#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "World/LAScatterMath.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAScatterDistanceTest, "LastArrow.Scatter.DistanceToLanes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAScatterDistanceTest::RunTest(const FString& Parameters)
{
	const FVector2D A(0.0, 0.0);
	const FVector2D B(1000.0, 0.0);
	TestEqual(TEXT("neben der Mitte"), LAScatter::DistanceToSegment(FVector2D(500.0, 300.0), A, B), 300.0, 0.001);
	TestEqual(TEXT("vor dem Anfang: Abstand zum Endpunkt"), LAScatter::DistanceToSegment(FVector2D(-300.0, 400.0), A, B), 500.0, 0.001);
	TestEqual(TEXT("hinter dem Ende"), LAScatter::DistanceToSegment(FVector2D(1400.0, 300.0), A, B), 500.0, 0.001);
	TestEqual(TEXT("auf der Linie"), LAScatter::DistanceToSegment(FVector2D(250.0, 0.0), A, B), 0.0, 0.001);
	TestEqual(TEXT("Punktförmiges Stück"), LAScatter::DistanceToSegment(FVector2D(3.0, 4.0), A, A), 5.0, 0.001);

	const TArray<FVector2D> Path = { FVector2D(0.0, 0.0), FVector2D(1000.0, 0.0), FVector2D(1000.0, 1000.0) };
	TestEqual(TEXT("Kante 2 ist näher"), LAScatter::DistanceToPolyline(FVector2D(1200.0, 600.0), Path), 200.0, 0.001);
	TestEqual(TEXT("leerer Pfad ist unendlich weit"), LAScatter::DistanceToPolyline(FVector2D(0.0, 0.0), TArray<FVector2D>()) > 1.0e9, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAScatterClearTest, "LastArrow.Scatter.KeepsLanesCastleAndRiverFree",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAScatterClearTest::RunTest(const FString& Parameters)
{
	LAScatter::FRules Rules;
	Rules.Lanes.Add({ FVector2D(0.0, 0.0), FVector2D(-5000.0, 0.0) });
	Rules.LaneClearance = 450.0;
	Rules.Zones.Add({ FVector2D(-10700.0, -2200.0), FVector2D(-8200.0, 2200.0) });   // Burg
	Rules.Zones.Add({ FVector2D(-2900.0, -9500.0), FVector2D(-1100.0, 9500.0) });    // Fluss
	Rules.ZoneMargin = 100.0;

	TestFalse(TEXT("auf der Lane"), LAScatter::IsClear(FVector2D(-3000.0, 0.0), Rules));
	TestFalse(TEXT("knapp neben der Lane"), LAScatter::IsClear(FVector2D(-4000.0, 400.0), Rules));
	TestTrue(TEXT("weit weg von der Lane"), LAScatter::IsClear(FVector2D(-4000.0, 800.0), Rules));
	TestFalse(TEXT("in der Burg"), LAScatter::IsClear(FVector2D(-9500.0, 1000.0), Rules));
	TestFalse(TEXT("am Burgrand (Rand zählt)"), LAScatter::IsClear(FVector2D(-8150.0, 1000.0), Rules));
	TestTrue(TEXT("hinter dem Rand"), LAScatter::IsClear(FVector2D(-8000.0, 1000.0), Rules));
	TestFalse(TEXT("im Fluss"), LAScatter::IsClear(FVector2D(-2000.0, 5000.0), Rules));
	TestTrue(TEXT("am anderen Ufer weit weg"), LAScatter::IsClear(FVector2D(1500.0, 5000.0), Rules));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAScatterDeterministicTest, "LastArrow.Scatter.SeedGivesSamePlacement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAScatterDeterministicTest::RunTest(const FString& Parameters)
{
	LAScatter::FRules Rules;
	Rules.Lanes.Add({ FVector2D(0.0, 0.0), FVector2D(-5000.0, 0.0) });
	const FBox2D Area(FVector2D(-6000.0, -3000.0), FVector2D(1000.0, 3000.0));

	const TArray<FVector2D> First = LAScatter::Place(Area, 60, 1234, Rules);
	const TArray<FVector2D> Again = LAScatter::Place(Area, 60, 1234, Rules);
	const TArray<FVector2D> Other = LAScatter::Place(Area, 60, 99, Rules);

	TestEqual(TEXT("gewünschte Anzahl"), First.Num(), 60);
	TestEqual(TEXT("gleiche Zahl bei gleichem Seed"), Again.Num(), First.Num());
	bool bSame = true;
	for (int32 Index = 0; Index < First.Num(); ++Index)
	{
		bSame &= First[Index].Equals(Again[Index], 0.001);
	}
	TestTrue(TEXT("gleicher Seed = gleiche Plätze"), bSame);
	TestFalse(TEXT("anderer Seed = andere Plätze"), First[0].Equals(Other[0], 0.001) && First[1].Equals(Other[1], 0.001));

	for (const FVector2D& Point : First)
	{
		TestTrue(TEXT("jeder Platz ist frei"), LAScatter::IsClear(Point, Rules));
		TestTrue(TEXT("jeder Platz liegt im Gebiet"), Area.IsInside(Point));
	}

	// Ein komplett gesperrtes Gebiet liefert nichts, statt endlos zu suchen
	LAScatter::FRules Blocked;
	Blocked.Zones.Add({ FVector2D(-7000.0, -4000.0), FVector2D(2000.0, 4000.0) });
	TestEqual(TEXT("nichts frei: leeres Ergebnis"), LAScatter::Place(Area, 60, 1, Blocked).Num(), 0);
	return true;
}

#endif
