#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Arrows/LAArrowEffectMath.h"

using namespace LAArrowFx;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAChainOrderTest, "LastArrow.Arrows.ChainJumpsToNearestWithinRange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAChainOrderTest::RunTest(const FString& Parameters)
{
	// A (Start) - B - C - D auf einer Linie, E weit weg
	const TArray<FVector> Points = { FVector(0, 0, 0), FVector(300, 0, 0), FVector(600, 0, 0), FVector(900, 0, 0), FVector(5000, 0, 0) };
	const TArray<int32> Chain = ChainOrder(Points, 0, 5, 400.f);
	TestEqual(TEXT("drei Sprünge, dann ist niemand mehr in Reichweite"), Chain.Num(), 3);
	if (Chain.Num() == 3)
	{
		TestEqual(TEXT("erst B"), Chain[0], 1);
		TestEqual(TEXT("dann C"), Chain[1], 2);
		TestEqual(TEXT("dann D"), Chain[2], 3);
	}
	TestEqual(TEXT("begrenzt durch Sprungzahl"), ChainOrder(Points, 0, 2, 400.f).Num(), 2);
	TestEqual(TEXT("ungültiger Start"), ChainOrder(Points, 9, 2, 400.f).Num(), 0);

	// Ein Ziel springt nie zurück zu schon getroffenen
	const TArray<FVector> Two = { FVector(0, 0, 0), FVector(100, 0, 0) };
	TestEqual(TEXT("kein Zurückspringen"), ChainOrder(Two, 0, 4, 400.f).Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLANearestTargetTest, "LastArrow.Arrows.RicochetPicksNearestUnhitTarget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLANearestTargetTest::RunTest(const FString& Parameters)
{
	const TArray<FVector> Points = { FVector(100, 0, 0), FVector(300, 0, 0), FVector(2000, 0, 0) };
	TestEqual(TEXT("nächstes Ziel"), NearestTarget(FVector::ZeroVector, Points, {}, 900.f), 0);
	TestEqual(TEXT("getroffene werden übersprungen"), NearestTarget(FVector::ZeroVector, Points, { true, false, false }, 900.f), 1);
	TestEqual(TEXT("außerhalb des Radius"), NearestTarget(FVector::ZeroVector, Points, { true, true, false }, 900.f), INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLASplitDirectionsTest, "LastArrow.Arrows.SplitFansOutAroundTheFlightDirection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLASplitDirectionsTest::RunTest(const FString& Parameters)
{
	const FVector Dir = FVector::ForwardVector;
	const TArray<FVector> Out = SplitDirections(Dir, 3, 60.f);
	TestEqual(TEXT("drei Richtungen"), Out.Num(), 3);
	float MaxAngle = 0.f;
	for (const FVector& D : Out)
	{
		TestTrue(TEXT("normiert"), FMath::IsNearlyEqual(D.Size(), 1.f, 0.001f));
		TestTrue(TEXT("zeigt grob nach vorn"), D.X > 0.7f);
		MaxAngle = FMath::Max(MaxAngle, FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(D, Dir))));
	}
	TestTrue(TEXT("Fächer ist breit genug, aber nicht breiter als der Kegel"), MaxAngle > 20.f && MaxAngle < 40.f);
	TestTrue(TEXT("links und rechts verschieden"), !Out[0].Equals(Out[2], 0.05f));
	TestEqual(TEXT("keine Richtungen bei 0"), SplitDirections(Dir, 0, 60.f).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAEffectNumbersTest, "LastArrow.Arrows.FalloffBleedAndPullNumbers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAEffectNumbersTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("nach 2 Sprüngen mit 0.75"), AfterSteps(100.f, 0.75f, 2), 56.25f, 0.01f);
	TestEqual(TEXT("0 Schritte = voller Schaden"), AfterSteps(100.f, 0.75f, 0), 100.f);
	TestEqual(TEXT("Blutung stapelt"), BleedDps(4.f, 3, 5), 12.f);
	TestEqual(TEXT("Blutung hat ein Maximum"), BleedDps(4.f, 9, 5), 20.f);

	const FVector Pull = PullVelocity(FVector(500, 0, 0), FVector::ZeroVector, 800.f, 900.f);
	TestTrue(TEXT("zieht zur Mitte"), Pull.X < -300.f);
	TestEqual(TEXT("waagerecht"), float(Pull.Z), 0.f);
	TestTrue(TEXT("außerhalb des Radius kein Zug"), PullVelocity(FVector(2000, 0, 0), FVector::ZeroVector, 800.f, 900.f).IsNearlyZero());
	TestTrue(TEXT("in der Mitte kein Zug"), PullVelocity(FVector(5, 0, 0), FVector::ZeroVector, 800.f, 900.f).IsNearlyZero());
	return true;
}

#endif
