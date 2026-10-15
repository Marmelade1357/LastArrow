#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "UI/LAGoldBarMath.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAGoldBarColorTest, "LastArrow.GoldBar.ColorByRatio",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAGoldBarColorTest::RunTest(const FString& Parameters)
{
	const FLinearColor Full = LAGoldBar::BarColor(1.f);
	const FLinearColor Low = LAGoldBar::BarColor(0.2f);
	const FLinearColor Critical = LAGoldBar::BarColor(0.05f);
	TestTrue(TEXT("voll: gelb-gold"), Full.R > 0.9f && Full.G > 0.7f && Full.B < 0.3f);
	TestTrue(TEXT("unter 30 %: orange"), Low.R > 0.9f && Low.G > 0.4f && Low.G < 0.65f);
	TestTrue(TEXT("unter 10 %: rot"), Critical.R > 0.9f && Critical.G < 0.3f);
	TestTrue(TEXT("Grenze 30 % ist noch gold"), LAGoldBar::BarColor(0.3f).G > 0.7f);
	TestTrue(TEXT("Grenze 10 % ist noch orange"), LAGoldBar::BarColor(0.1f).G > 0.4f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAGoldBarPulseTest, "LastArrow.GoldBar.PulsesOnlyWhenCritical",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAGoldBarPulseTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("gesund: kein Puls"), LAGoldBar::PulseAlpha(0.8f, 0.37f), 1.f);
	TestEqual(TEXT("niedrig: kein Puls"), LAGoldBar::PulseAlpha(0.2f, 0.37f), 1.f);
	bool bSawDim = false;
	bool bSawBright = false;
	for (int32 Step = 0; Step < 100; ++Step)
	{
		const float Alpha = LAGoldBar::PulseAlpha(0.05f, Step * 0.05f);
		TestTrue(TEXT("Puls bleibt sichtbar"), Alpha >= 0.3f && Alpha <= 1.0001f);
		bSawDim |= Alpha < 0.75f;
		bSawBright |= Alpha > 0.95f;
	}
	TestTrue(TEXT("kritisch: pulsiert hell und dunkel"), bSawDim && bSawBright);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAGoldBarShakeTest, "LastArrow.GoldBar.ShakeDiesOut",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAGoldBarShakeTest::RunTest(const FString& Parameters)
{
	float Largest = 0.f;
	for (int32 Step = 0; Step < 20; ++Step)
	{
		Largest = FMath::Max(Largest, FMath::Abs(LAGoldBar::ShakeOffset(Step * 0.01f, 0.4f, 8.f)));
	}
	TestTrue(TEXT("wackelt"), Largest > 2.f);
	TestTrue(TEXT("nicht über die Stärke"), Largest <= 8.f);
	TestEqual(TEXT("danach ruhig"), LAGoldBar::ShakeOffset(0.4f, 0.4f, 8.f), 0.f);
	TestEqual(TEXT("lange danach ruhig"), LAGoldBar::ShakeOffset(5.f, 0.4f, 8.f), 0.f);

	TestTrue(TEXT("Verlust blitzt rot"), LAGoldBar::FlashColor(-25).R > 0.9f && LAGoldBar::FlashColor(-25).G < 0.4f);
	TestTrue(TEXT("Gewinn blitzt grün"), LAGoldBar::FlashColor(25).G > 0.9f && LAGoldBar::FlashColor(25).R < 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAGoldBarCountTest, "LastArrow.GoldBar.DisplayedGoldCountsToTarget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAGoldBarCountTest::RunTest(const FString& Parameters)
{
	float Shown = 1000.f;
	// Die Zahl zählt herunter, ohne das Ziel zu überschreiten
	for (int32 Frame = 0; Frame < 600; ++Frame)
	{
		const float Next = LAGoldBar::SmoothCount(Shown, 750.f, 1.f / 60.f);
		TestTrue(TEXT("nie unter dem Ziel"), Next >= 750.f);
		TestTrue(TEXT("bewegt sich nur Richtung Ziel"), Next <= Shown);
		Shown = Next;
	}
	TestEqual(TEXT("erreicht das Ziel"), Shown, 750.f);

	TestEqual(TEXT("steigend, ohne Überschwingen"), LAGoldBar::SmoothCount(740.f, 750.f, 5.f), 750.f);
	TestEqual(TEXT("schon am Ziel"), LAGoldBar::SmoothCount(750.f, 750.f, 0.016f), 750.f);
	// Große Sprünge zählen schneller als kleine, bleiben aber sichtbar (nicht sofort)
	const float Big = 1000.f - LAGoldBar::SmoothCount(1000.f, 0.f, 0.1f);
	const float Small = 1000.f - LAGoldBar::SmoothCount(1000.f, 950.f, 0.1f);
	TestTrue(TEXT("großer Sprung zählt schneller"), Big > Small);
	TestTrue(TEXT("aber nicht sofort"), Big < 1000.f);
	return true;
}

#endif
