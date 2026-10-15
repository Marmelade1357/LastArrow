#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "World/LATerrainMath.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLATerrainValleyTest, "LastArrow.Terrain.ValleyIsFlatHillsRiseOutside",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLATerrainValleyTest::RunTest(const FString& Parameters)
{
	// Spielfeld: Burg, Hof, Spawn, Lanes liegen exakt auf Höhe 0
	TestEqual(TEXT("Burghof"), LATerrain::Height(-9500.0, 0.0), 0.0, 0.001);
	TestEqual(TEXT("Burg-Ecke"), LATerrain::Height(-10700.0, 2000.0), 0.0, 0.001);
	TestEqual(TEXT("vor dem Tor"), LATerrain::Height(-7600.0, -1500.0), 0.0, 0.001);
	TestEqual(TEXT("Spawn"), LATerrain::Height(200.0, 0.0), 0.0, 0.001);
	TestEqual(TEXT("Mittelweg"), LATerrain::Height(-6000.0, 220.0), 0.0, 0.001);
	TestEqual(TEXT("Hof der Koboldburg"), LATerrain::Height(500.0, 800.0), 0.0, 0.001);
	TestEqual(TEXT("Vorplatz der Koboldburg"), LATerrain::Height(-800.0, 1200.0), 0.0, 0.001);
	TestTrue(TEXT("Ruinenhügel"), LATerrain::Height(LATerrain::RuinHillX, LATerrain::RuinHillY) > 400.0);
	TestEqual(TEXT("Brückenende"), LATerrain::Height(-2000.0 + 700.0, 0.0), 0.0, 0.001);

	// Zwischen den Wegen rollt der Boden, aber nur sanft
	double Lowest = 1.0e9;
	double Highest = -1.0e9;
	for (double X = -6800.0; X <= -4000.0; X += 200.0)
	{
		for (double Y = 5400.0; Y <= 6400.0; Y += 200.0)
		{
			Lowest = FMath::Min(Lowest, LATerrain::Height(X, Y));
			Highest = FMath::Max(Highest, LATerrain::Height(X, Y));
		}
	}
	TestTrue(TEXT("Boden hat Unebenheit"), Highest - Lowest > 40.0);
	TestTrue(TEXT("Unebenheit bleibt sanft"), Highest < 200.0 && Lowest >= 0.0);

	// Außerhalb steigen die Hügel an
	TestTrue(TEXT("Hügel nördlich"), LATerrain::Height(-5000.0, 11000.0) > 300.0);
	TestTrue(TEXT("Hügel südlich"), LATerrain::Height(-5000.0, -11000.0) > 300.0);
	TestTrue(TEXT("Hügel hinter der Burg"), LATerrain::Height(-16000.0, 0.0) > 300.0);
	TestTrue(TEXT("Hügel im Osten"), LATerrain::Height(7000.0, 0.0) > 300.0);
	TestTrue(TEXT("steigt mit dem Abstand"), LATerrain::Height(-5000.0, 11000.0) > LATerrain::Height(-5000.0, 8000.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLATerrainBoundsTest, "LastArrow.Terrain.HeightStaysInRangeAndIsSmooth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLATerrainBoundsTest::RunTest(const FString& Parameters)
{
	FRandomStream Random(5);
	double Lowest = 1.0e9;
	double Highest = -1.0e9;
	double MaxJump = 0.0;
	for (int32 Sample = 0; Sample < 4000; ++Sample)
	{
		const double X = Random.FRandRange(-20000.f, 12000.f);
		const double Y = Random.FRandRange(-14000.f, 14000.f);
		const double H = LATerrain::Height(X, Y);
		Lowest = FMath::Min(Lowest, H);
		Highest = FMath::Max(Highest, H);
		// Stetigkeit: 10 Einheiten daneben springt die Höhe nicht
		MaxJump = FMath::Max(MaxJump, FMath::Abs(LATerrain::Height(X + 10.0, Y) - H));
		MaxJump = FMath::Max(MaxJump, FMath::Abs(LATerrain::Height(X, Y + 10.0) - H));
	}
	TestTrue(TEXT("nie tiefer als das Flussbett"), Lowest >= -LATerrain::RiverDepth - 0.001);
	TestTrue(TEXT("Hügel bleiben unter 1000"), Highest < 1000.0);
	TestTrue(TEXT("es gibt hohe Hügel"), Highest > 500.0);
	TestTrue(TEXT("keine Sprünge"), MaxJump < 25.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLATerrainRiverTest, "LastArrow.Terrain.RiverIsCarvedWithBanks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLATerrainRiverTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Flussmitte"), LATerrain::Height(-2000.0, 0.0), -LATerrain::RiverDepth, 0.001);
	TestEqual(TEXT("Flussrand"), LATerrain::Height(-2000.0 + LATerrain::RiverHalfWidth, 0.0), -LATerrain::RiverDepth, 0.001);
	const double Bank = LATerrain::Height(-2000.0 + LATerrain::RiverHalfWidth + 150.0, 0.0);
	TestTrue(TEXT("Uferböschung dazwischen"), Bank > -LATerrain::RiverDepth + 1.0 && Bank < -1.0);
	TestEqual(TEXT("jenseits des Ufers wieder Ebene"), LATerrain::Height(-2000.0 + LATerrain::RiverHalfWidth + 400.0, 0.0), 0.0, 0.001);
	TestEqual(TEXT("auch links vom Fluss"), LATerrain::Height(-3000.0, 0.0), 0.0, 0.001);

	// Der Fluss folgt seiner Kurve und liegt mit seiner Mitte im Bett
	for (const double Y : { -9000.0, -4000.0, 0.0, 3000.0, 8000.0 })
	{
		TestEqual(*FString::Printf(TEXT("Flussmitte bei Y=%.0f"), Y), LATerrain::Height(LATerrain::RiverCenterX(Y), Y), LATerrain::RiverBedZ(Y), 0.001);
	}
	TestTrue(TEXT("der Fluss schlängelt sich"), FMath::Abs(LATerrain::RiverCenterX(5000.0) - LATerrain::RiverCenterX(0.0)) > 300.0);
	TestEqual(TEXT("an der Brücke gerade"), LATerrain::RiverCenterX(0.0), LATerrain::RiverX, 0.001);

	// Er kommt vom Berg (Quelle im Norden hoch) und verlässt die Karte tief im Süden
	TestTrue(TEXT("Quelle liegt hoch"), LATerrain::RiverBedZ(11000.0) > 200.0);
	TestTrue(TEXT("fließt bergab"), LATerrain::RiverBedZ(11000.0) > LATerrain::RiverBedZ(7000.0) && LATerrain::RiverBedZ(7000.0) > LATerrain::RiverBedZ(1000.0));
	TestEqual(TEXT("Austritt im Süden tief"), LATerrain::RiverBedZ(-13000.0), -LATerrain::RiverDepth, 0.001);
	TestTrue(TEXT("Wasser läuft bis zum Kartenrand"), LATerrain::RiverWeight(LATerrain::RiverCenterX(-13900.0), -13900.0) > 0.99);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLATerrainSlopeTest, "LastArrow.Terrain.SlopeFlatInValleySteepOnHills",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLATerrainSlopeTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Tal ist eben"), LATerrain::Slope(-6000.0, 0.0), 0.0, 0.001);
	double Steepest = 0.0;
	for (double X = -16000.0; X <= -12000.0; X += 100.0)
	{
		Steepest = FMath::Max(Steepest, LATerrain::Slope(X, 1500.0));
	}
	TestTrue(TEXT("am Hang gibt es Gefälle"), Steepest > 0.05);
	TestTrue(TEXT("aber keine Wände"), Steepest < 1.5);
	return true;
}

#endif
