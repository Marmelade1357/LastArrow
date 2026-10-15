#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Core/LAMusic.h"
#include "Settings/LAKeys.h"
#include "Settings/LASettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLASettingsSanitizeTest, "LastArrow.Settings.Sanitize",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLASettingsSanitizeTest::RunTest(const FString& Parameters)
{
	FLASettings S;
	S.MasterVolume = 7.f;
	S.SfxVolume = -1.f;
	S.Fov = 400.f;
	S.MouseSensitivity = 0.f;
	S.AimSensitivity = 99.f;
	S.Sanitize();
	TestEqual(TEXT("Lautstärke nach oben begrenzt"), S.MasterVolume, 1.f);
	TestEqual(TEXT("Lautstärke nach unten begrenzt"), S.SfxVolume, 0.f);
	TestEqual(TEXT("Blickfeld begrenzt"), S.Fov, FLASettings::MaxFov);
	TestEqual(TEXT("Empfindlichkeit nicht null"), S.MouseSensitivity, FLASettings::MinSensitivity);
	TestEqual(TEXT("Zielempfindlichkeit begrenzt"), S.AimSensitivity, FLASettings::MaxSensitivity);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLASettingsFovTest, "LastArrow.Settings.FovScale",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLASettingsFovTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Grundblickfeld bleibt unverändert bei Standard"), LASettingsMath::ScaleFov(90.f, 90.f, 90.f), 90.f);
	TestEqual(TEXT("Zielen behält das Verhältnis"), LASettingsMath::ScaleFov(70.f, 90.f, 108.f), 84.f);
	TestEqual(TEXT("Ungültiger Entwurf bleibt wie er ist"), LASettingsMath::ScaleFov(70.f, 0.f, 108.f), 70.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLASettingsDefaultsTest, "LastArrow.Settings.DefaultsWithoutInstance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLASettingsDefaultsTest::RunTest(const FString& Parameters)
{
	const FLASettings& S = ULASettingsSubsystem::Get(nullptr);
	TestTrue(TEXT("Fadenkreuz an"), S.bCrosshair);
	TestFalse(TEXT("Zielen halten, nicht umschalten"), S.bAimToggle);
	TestEqual(TEXT("Normale Lautstärke"), S.SfxVolume, 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAKeysTest, "LastArrow.Settings.KeyTable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAKeysTest::RunTest(const FString& Parameters)
{
	TSet<FName> Ids;
	TSet<FKey> Defaults;
	for (const LAKeys::FAction& Action : LAKeys::All())
	{
		TestFalse(*FString::Printf(TEXT("Aktion %s nur einmal"), *Action.Id.ToString()), Ids.Contains(Action.Id));
		TestFalse(*FString::Printf(TEXT("Standardtaste von %s nur einmal"), *Action.Id.ToString()), Defaults.Contains(Action.Default));
		TestTrue(TEXT("Standardtaste gültig"), Action.Default.IsValid());
		Ids.Add(Action.Id);
		Defaults.Add(Action.Default);
	}
	FLASettings S;
	S.KeyOverrides.Add(TEXT("Jump"), EKeys::J);
	S.KeyOverrides.Add(TEXT("Fire"), FKey());
	S.Sanitize();
	TestEqual(TEXT("Ungültige Taste entfernt, gültige bleibt"), S.KeyOverrides.Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAMusicChooseTest, "LastArrow.Settings.MusicChoice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAMusicChooseTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Menü schlägt alles"), LAMusicMath::Choose(true, true) == ELAMusicTrack::Menu);
	TestTrue(TEXT("Welle"), LAMusicMath::Choose(false, true) == ELAMusicTrack::Wave);
	TestTrue(TEXT("Pause zwischen den Wellen"), LAMusicMath::Choose(false, false) == ELAMusicTrack::Prep);
	return true;
}

#endif
