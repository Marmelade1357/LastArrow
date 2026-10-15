#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "UI/LACrosshairMath.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLACrosshairGapTest, "LastArrow.Crosshair.GapShrinksWithCharge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLACrosshairGapTest::RunTest(const FString& Parameters)
{
	const FLACrosshairSettings Settings;
	const FLACrosshair Idle = LACrosshair::Compute(Settings, 0.f, false, false);
	TestEqual(TEXT("Ruhe: weite Lücke"), Idle.Gap, Settings.IdleGap);

	const FLACrosshair Charged = LACrosshair::Compute(Settings, 1.f, true, false);
	TestEqual(TEXT("voll gespannt: enge Lücke"), Charged.Gap, Settings.FullChargeGap, 0.001f);

	const FLACrosshair Half = LACrosshair::Compute(Settings, 0.5f, true, false);
	TestTrue(TEXT("halb gespannt: dazwischen"), Half.Gap < Idle.Gap && Half.Gap > Charged.Gap);

	// Die Spannung zählt nur beim Spannen
	TestEqual(TEXT("ohne Spannen ignoriert"), LACrosshair::Compute(Settings, 1.f, false, false).Gap, Settings.IdleGap);

	TestTrue(TEXT("Zielen verengt"), LACrosshair::Compute(Settings, 0.f, false, true).Gap < Idle.Gap);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLACrosshairColorTest, "LastArrow.Crosshair.TurnsGoldAtFullCharge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLACrosshairColorTest::RunTest(const FString& Parameters)
{
	const FLACrosshairSettings Settings;
	TestTrue(TEXT("normal: weiß"), LACrosshair::Compute(Settings, 0.5f, true, false).Color.Equals(Settings.NormalColor));
	TestTrue(TEXT("voll gespannt: gold"), LACrosshair::Compute(Settings, 1.f, true, false).Color.Equals(Settings.FullChargeColor));
	TestTrue(TEXT("Spannung ohne Spannen: weiß"), LACrosshair::Compute(Settings, 1.f, false, false).Color.Equals(Settings.NormalColor));
	return true;
}

#endif
