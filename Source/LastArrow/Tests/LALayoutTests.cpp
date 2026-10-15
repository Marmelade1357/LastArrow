#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "World/LALayout.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLALayoutLaneTest, "LastArrow.Layout.LanesAreSmoothAndConnected",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLALayoutLaneTest::RunTest(const FString& Parameters)
{
	for (const int32 Side : { -1, 0, 1 })
	{
		const TArray<FVector2D> Lane = LALayout::Lane(Side);
		TestTrue(TEXT("Lane hat viele Stützpunkte"), Lane.Num() > 30);
		TestEqual(TEXT("beginnt am Tor der Koboldburg X"), Lane[0].X, LALayout::EnemySpawnX, 0.001);
		TestEqual(TEXT("beginnt in der Mitte Y"), Lane[0].Y, 0.0, 0.001);
		TestEqual(TEXT("endet vor dem Burgtor X"), Lane.Last().X, -8300.0, 0.001);
		TestEqual(TEXT("endet vor dem Burgtor Y"), Lane.Last().Y, 1200.0 * Side, 0.001);

		double MaxStep = 0.0;
		double MaxTurn = 0.0;
		for (int32 Index = 1; Index < Lane.Num(); ++Index)
		{
			MaxStep = FMath::Max(MaxStep, (Lane[Index] - Lane[Index - 1]).Size());
			if (Index >= 2)
			{
				const FVector2D A = (Lane[Index - 1] - Lane[Index - 2]).GetSafeNormal();
				const FVector2D B = (Lane[Index] - Lane[Index - 1]).GetSafeNormal();
				MaxTurn = FMath::Max(MaxTurn, FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector2D::DotProduct(A, B), -1.0, 1.0))));
			}
		}
		TestTrue(TEXT("Stützpunkte liegen dicht"), MaxStep < 400.0);
		TestTrue(TEXT("kein Knick über 30 Grad zwischen Stützpunkten"), MaxTurn < 30.0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLALayoutSharedTrunkTest, "LastArrow.Layout.LanesLeaveTheFortTogetherAndCrossTheRiverApart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLALayoutSharedTrunkTest::RunTest(const FString& Parameters)
{
	const TArray<FVector2D> Left = LALayout::Lane(-1);
	const TArray<FVector2D> Mid = LALayout::Lane(0);
	const TArray<FVector2D> Right = LALayout::Lane(1);
	TestEqual(TEXT("gleich viele Punkte"), Left.Num(), Right.Num());
	for (int32 Index = 0; Index < Left.Num() && Index < Right.Num(); ++Index)
	{
		TestEqual(TEXT("gespiegelt X"), Left[Index].X, Right[Index].X, 0.001);
		TestEqual(TEXT("gespiegelt Y"), Left[Index].Y, -Right[Index].Y, 0.001);
	}
	// Vor dem Tor der Koboldburg laufen alle drei zusammen
	for (const TArray<FVector2D>* Lane : { &Left, &Mid, &Right })
	{
		for (const FVector2D& Point : *Lane)
		{
			if (Point.X > -650.0)
			{
				TestTrue(TEXT("im Hof und vor dem Tor auf der Achse"), FMath::Abs(Point.Y) < 80.0);
			}
		}
	}
	// Mitte quert auf der Brücke (y nahe 0), die äußeren an den Furten (|y| um 1740)
	auto CrossesAt = [](const TArray<FVector2D>& Lane, double MinAbsY, double MaxAbsY)
	{
		for (const FVector2D& Point : Lane)
		{
			if (FMath::Abs(Point.X + 2200.0) < 350.0 && FMath::Abs(Point.Y) >= MinAbsY && FMath::Abs(Point.Y) <= MaxAbsY)
			{
				return true;
			}
		}
		return false;
	};
	TestTrue(TEXT("Mitte über die Brücke"), CrossesAt(Mid, 0.0, 150.0));
	TestTrue(TEXT("Nordweg an der Furt"), CrossesAt(Right, 1450.0, 2050.0));
	TestTrue(TEXT("Südweg an der Furt"), CrossesAt(Left, 1450.0, 2050.0));
	TestFalse(TEXT("Außenwege nicht an der Brücke"), CrossesAt(Right, 0.0, 800.0));
	return true;
}

#endif
