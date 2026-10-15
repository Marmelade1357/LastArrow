#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Kismet/GameplayStatics.h"
#include "Run/LARunSave.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLARunSaveRoundTripTest, "LastArrow.Run.SaveRoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLARunSaveRoundTripTest::RunTest(const FString& Parameters)
{
	// Einen vorhandenen Spielstand des Entwicklers nicht zerstören
	ULARunSave* Backup = ULARunSave::LoadSaved();

	ULARunSave* Save = Cast<ULARunSave>(UGameplayStatics::CreateSaveGameObject(ULARunSave::StaticClass()));
	Save->Area = 1;
	Save->Chapter = 3;
	Save->Step = 17;
	Save->Wave = 12;
	Save->Gold = 456;
	Save->Heart = 77.5f;
	Save->Arrows = {TEXT("/Game/Test/A.A"), FString(), TEXT("/Game/Test/B.B")};
	Save->Upgrades = {TEXT("/Game/Test/U.U")};
	Save->UpgradeStacks = {3};
	FLASavedTower& Tower = Save->Towers.AddDefaulted_GetRef();
	Tower.Site = FVector2D(1200.f, -340.f);
	Tower.Kind = 2;
	Tower.Rapid = 1;
	Tower.Power = 3;
	Tower.Target = 2;
	TestTrue(TEXT("Schreiben"), Save->Write());
	TestTrue(TEXT("Speicherstand existiert"), ULARunSave::Exists());

	const ULARunSave* Loaded = ULARunSave::LoadSaved();
	if (TestNotNull(TEXT("Laden"), Loaded))
	{
		TestEqual(TEXT("Kapitel"), Loaded->Chapter, 3);
		TestEqual(TEXT("Schritt"), Loaded->Step, 17);
		TestEqual(TEXT("Gold"), Loaded->Gold, 456);
		TestEqual(TEXT("Herz"), Loaded->Heart, 77.5f);
		TestEqual(TEXT("Pfeil-Slots"), Loaded->Arrows.Num(), 3);
		TestTrue(TEXT("Lücke bleibt leer"), Loaded->Arrows[1].IsEmpty());
		TestEqual(TEXT("Verbesserungsstufe"), Loaded->UpgradeStacks[0], 3);
		if (TestEqual(TEXT("Türme"), Loaded->Towers.Num(), 1))
		{
			TestEqual(TEXT("Turmart"), int32(Loaded->Towers[0].Kind), 2);
			TestEqual(TEXT("Turm Kraft"), int32(Loaded->Towers[0].Power), 3);
			TestEqual(TEXT("Turm Platz"), Loaded->Towers[0].Site, FVector2D(1200.f, -340.f));
		}
	}

	ULARunSave::Delete();
	TestFalse(TEXT("Gelöscht"), ULARunSave::Exists());
	if (Backup)
	{
		Backup->Write();
	}
	return true;
}

#endif
