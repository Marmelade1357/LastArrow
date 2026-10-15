#if WITH_DEV_AUTOMATION_TESTS

#include "Towers/LATowerMath.h"
#include "Misc/AutomationTest.h"
#include "World/LAAmbience.h"
#include "World/LAWeather.h"
#include "World/LALayout.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAAmbienceSpotsTest, "LastArrow.World.AmbienceAvoidsRoadsRiverAndCastle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAAmbienceSpotsTest::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("nicht auf dem Mittelweg"), ALAAmbience::IsFreeSpot(-5000.0, -100.0));
	TestFalse(TEXT("nicht im Fluss"), ALAAmbience::IsFreeSpot(-2000.0, 1500.0));
	TestFalse(TEXT("nicht vor der Menschenburg"), ALAAmbience::IsFreeSpot(-8400.0, 900.0));
	TestFalse(TEXT("nicht in der Schildkuppel"), ALAAmbience::IsFreeSpot(LALayout::ShieldCenterX, 0.0));
	// Bei den Turmplätzen (alle Burgstufen) wächst nichts: von oben sähen Pilze und Büsche sonst wie Bauplätze aus
	for (int32 Side = -3; Side <= 3; ++Side)
	{
		for (const FVector2D& Spot : LATower::SitesForSide(Side))
		{
			TestFalse(TEXT("nicht auf oder neben einem Turmplatz"), ALAAmbience::IsFreeSpot(Spot.X, Spot.Y));
			TestFalse(TEXT("auch nicht direkt daneben"), ALAAmbience::IsFreeSpot(Spot.X + 250.0, Spot.Y + 200.0));
		}
	}
	TestTrue(TEXT("freie Wiese"), ALAAmbience::IsFreeSpot(-6200.0, 600.0) || ALAAmbience::IsFreeSpot(-6200.0, 2600.0) || ALAAmbience::IsFreeSpot(-4200.0, -2700.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAWeatherLookTest, "LastArrow.World.WeatherLooks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAWeatherLookTest::RunTest(const FString& Parameters)
{
	const LAWeatherMath::FLook Clear = LAWeatherMath::LookOf(ELAWeather::Clear);
	TestEqual(TEXT("klar: normal"), Clear.LightScale, 1.f);
	TestEqual(TEXT("klar: kein Regen"), Clear.Rain, 0.f);
	TestTrue(TEXT("Nebel: dichter"), LAWeatherMath::LookOf(ELAWeather::Fog).FogScale > 5.f);
	TestEqual(TEXT("Regen: kein Vorhang mehr (nur dunkel und grau)"), LAWeatherMath::LookOf(ELAWeather::Rain).Rain, 0.f);
	TestTrue(TEXT("Regen: dunkler"), LAWeatherMath::LookOf(ELAWeather::Rain).LightScale < 0.7f);
	TestEqual(TEXT("Abend: tiefe Sonne"), LAWeatherMath::LookOf(ELAWeather::Dusk).SunPitchBlend, 1.f);
	return true;
}

#endif
