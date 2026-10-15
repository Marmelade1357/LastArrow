#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "UI/LAHitFeedbackMath.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAMarkerStyleTest, "LastArrow.HitFeedback.MarkerStyleByHit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAMarkerStyleTest::RunTest(const FString& Parameters)
{
	FLAHitInfo Normal;
	FLAHitInfo Head;
	Head.bWeakSpot = true;
	FLAHitInfo Kill;
	Kill.bKilled = true;
	Kill.bWeakSpot = true;   // Abschuss schlägt Kopftreffer

	const LAHitFeedback::FMarkerStyle N = LAHitFeedback::MarkerStyle(Normal);
	const LAHitFeedback::FMarkerStyle H = LAHitFeedback::MarkerStyle(Head);
	const LAHitFeedback::FMarkerStyle K = LAHitFeedback::MarkerStyle(Kill);
	TestTrue(TEXT("normal: weiß"), N.Color.R > 0.9f && N.Color.G > 0.9f && N.Color.B > 0.9f);
	TestTrue(TEXT("Kopf: gelb (wenig Blau)"), H.Color.R > 0.9f && H.Color.G > 0.7f && H.Color.B < 0.3f);
	TestTrue(TEXT("Abschuss: rot (wenig Grün)"), K.Color.R > 0.9f && K.Color.G < 0.3f);
	TestTrue(TEXT("Größe steigt: normal < Kopf < Abschuss"), N.Size < H.Size && H.Size < K.Size);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAFadeTest, "LastArrow.HitFeedback.MarkerFadesOut",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAFadeTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Start voll"), LAHitFeedback::FadeAlpha(0.f, 0.25f), 1.f);
	TestEqual(TEXT("Mitte halb"), LAHitFeedback::FadeAlpha(0.125f, 0.25f), 0.5f, 0.001f);
	TestEqual(TEXT("Ende weg"), LAHitFeedback::FadeAlpha(0.25f, 0.25f), 0.f);
	TestEqual(TEXT("danach weg"), LAHitFeedback::FadeAlpha(1.f, 0.25f), 0.f);
	TestEqual(TEXT("Dauer 0 ist sofort weg"), LAHitFeedback::FadeAlpha(0.f, 0.f), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLANumberTest, "LastArrow.HitFeedback.DamageNumberRisesAndFades",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLANumberTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Start unten"), LAHitFeedback::NumberRisePixels(0.f), 0.f);
	TestTrue(TEXT("steigt"), LAHitFeedback::NumberRisePixels(0.3f) > LAHitFeedback::NumberRisePixels(0.1f));
	TestEqual(TEXT("Ende oben"), LAHitFeedback::NumberRisePixels(LAHitFeedback::NumberLifetime), 70.f, 0.01f);
	TestEqual(TEXT("anfangs voll sichtbar"), LAHitFeedback::NumberAlpha(0.1f), 1.f);
	TestEqual(TEXT("am Ende weg"), LAHitFeedback::NumberAlpha(LAHitFeedback::NumberLifetime), 0.f, 0.001f);
	const float Mid = LAHitFeedback::NumberAlpha(LAHitFeedback::NumberLifetime * 0.8f);
	TestTrue(TEXT("dazwischen blasser"), Mid > 0.1f && Mid < 0.9f);

	FLAHitInfo Normal;
	FLAHitInfo Head;
	Head.bWeakSpot = true;
	FLAHitInfo Kill;
	Kill.bKilled = true;
	TestTrue(TEXT("Zahl wächst mit Treffer-Art"),
		LAHitFeedback::NumberScale(Normal) < LAHitFeedback::NumberScale(Head) && LAHitFeedback::NumberScale(Head) < LAHitFeedback::NumberScale(Kill));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAPopTest, "LastArrow.HitFeedback.PopAndShrinkScales",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAPopTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Pop Start = 1"), LAHitFeedback::PopScale(0.f, 0.14f, 1.f).Equals(FVector::OneVector, 0.001));
	TestTrue(TEXT("Pop Ende = 1"), LAHitFeedback::PopScale(0.14f, 0.14f, 1.f).Equals(FVector::OneVector, 0.001));
	TestTrue(TEXT("Pop danach = 1"), LAHitFeedback::PopScale(5.f, 0.14f, 1.f).Equals(FVector::OneVector, 0.001));
	const FVector Mid = LAHitFeedback::PopScale(0.07f, 0.14f, 1.f);
	TestTrue(TEXT("Pop Mitte: breiter"), Mid.X > 1.2);
	TestTrue(TEXT("Pop Mitte: gestaucht"), Mid.Z < 0.85);
	TestTrue(TEXT("stärkerer Treffer poppt mehr"), LAHitFeedback::PopScale(0.07f, 0.14f, 2.f).X > Mid.X);

	TestEqual(TEXT("Schrumpfen Start"), LAHitFeedback::ShrinkScale(0.f, 0.3f), 1.f);
	TestEqual(TEXT("Schrumpfen Ende"), LAHitFeedback::ShrinkScale(0.3f, 0.3f), 0.f);
	TestTrue(TEXT("Schrumpfen fällt"), LAHitFeedback::ShrinkScale(0.1f, 0.3f) > LAHitFeedback::ShrinkScale(0.2f, 0.3f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAShotKickTest, "LastArrow.HitFeedback.ShotKickGrowsWithCharge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAShotKickTest::RunTest(const FString& Parameters)
{
	const LAHitFeedback::FKick Quick = LAHitFeedback::KickFor(0.f);
	const LAHitFeedback::FKick Full = LAHitFeedback::KickFor(1.f);
	TestTrue(TEXT("Schnellschuss ruckt schon"), Quick.PitchDegrees > 0.5f);
	TestTrue(TEXT("voller Schuss ruckt mehr"), Full.PitchDegrees > Quick.PitchDegrees);
	TestTrue(TEXT("Blickfeld-Puls wächst"), Full.FovDegrees > Quick.FovDegrees);
	TestEqual(TEXT("über 1 wird begrenzt"), LAHitFeedback::KickFor(5.f).PitchDegrees, Full.PitchDegrees);
	return true;
}

#endif
