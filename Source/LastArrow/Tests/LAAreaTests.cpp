#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Data/LADuckTypeData.h"
#include "Run/LARunTypes.h"
#include "World/LAAreaDressing.h"
#include "World/LAWeather.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAAreaTableTest, "LastArrow.Area.ThemeTables",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAAreaTableTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Wald bleibt unverändert (Mesh)"), LAAreaTheme::MeshFor(ELAArea::Forest, TEXT("SM_LATreePine")), FString());
	TestEqual(TEXT("Wald bleibt unverändert (Material)"), LAAreaTheme::MaterialFor(ELAArea::Forest, TEXT("M_LAGrass")), FString());
	TestEqual(TEXT("Sumpf: Kiefer wird tot"), LAAreaTheme::MeshFor(ELAArea::Swamp, TEXT("SM_LATreePine")), FString(TEXT("SM_LATreeDead")));
	TestEqual(TEXT("Sumpf: Blumen werden Schilf"), LAAreaTheme::MeshFor(ELAArea::Swamp, TEXT("SM_LAFlowerBlue")), FString(TEXT("SM_LAReed")));
	TestEqual(TEXT("Sumpf: Gras wird Moor"), LAAreaTheme::MaterialFor(ELAArea::Swamp, TEXT("M_LAGrass")), FString(TEXT("M_LASwampMoss")));
	TestEqual(TEXT("Sumpf: Wasser trüb"), LAAreaTheme::MaterialFor(ELAArea::Swamp, TEXT("M_LAWater")), FString(TEXT("M_LASwampWater")));
	TestEqual(TEXT("Unbekanntes bleibt"), LAAreaTheme::MaterialFor(ELAArea::Swamp, TEXT("M_LAHeart")), FString());
	TestTrue(TEXT("Ungültiger Index fällt auf den Wald zurück"), LAArea::FromIndex(99) == ELAArea::Forest);
	TestTrue(TEXT("Index 1 ist der Sumpf"), LAArea::FromIndex(1) == ELAArea::Swamp);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAAreaWeatherTest, "LastArrow.Area.SwampMood",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAAreaWeatherTest::RunTest(const FString& Parameters)
{
	const LAWeatherMath::FLook Clear = LAWeatherMath::LookOf(ELAWeather::Clear);
	const LAWeatherMath::FLook Forest = LAWeatherMath::ApplyArea(Clear, ELAArea::Forest);
	const LAWeatherMath::FLook Swamp = LAWeatherMath::ApplyArea(Clear, ELAArea::Swamp);
	TestEqual(TEXT("Wald unverändert"), Forest.FogScale, Clear.FogScale);
	TestTrue(TEXT("Sumpf dichter im Nebel"), Swamp.FogScale > Clear.FogScale * 3.f);
	TestTrue(TEXT("Sumpf dunkler"), Swamp.LightScale < Clear.LightScale);
	TestEqual(TEXT("Sumpflicht"), Swamp.GreenBlend, 1.f);
	const LAWeatherMath::FLook Fog = LAWeatherMath::ApplyArea(LAWeatherMath::LookOf(ELAWeather::Fog), ELAArea::Swamp);
	TestTrue(TEXT("Nebelwelle bleibt dichter als der Grundnebel"), Fog.FogScale >= Swamp.FogScale);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAAreaPlansTest, "LastArrow.Area.PlansAreComplete",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAAreaPlansTest::RunTest(const FString& Parameters)
{
	for (int32 i = 0; i < int32(ELAArea::Count); ++i)
	{
		const ELAArea Area = ELAArea(i);
		const ULARunPlan* Plan = LoadObject<ULARunPlan>(nullptr, LAArea::PlanPath(Area), nullptr, LOAD_Quiet | LOAD_NoWarn);
		if (!TestNotNull(*FString::Printf(TEXT("Plan für %s vorhanden"), LAArea::Name(Area)), Plan))
		{
			continue;
		}
		TestTrue(TEXT("mindestens zehn Schritte"), Plan->Steps.Num() >= 10);
		int32 Bosses = 0;
		for (const FLARunStep& Step : Plan->Steps)
		{
			if (Step.Type == ELARunStepType::Boss)
			{
				++Bosses;
			}
			if (Step.Type == ELARunStepType::Wave || Step.Type == ELARunStepType::Elite || Step.Type == ELARunStepType::Boss)
			{
				TestTrue(TEXT("Kampfschritt hat Gegner"), Step.Groups.Num() > 0);
				for (const FLAWaveGroup& Group : Step.Groups)
				{
					TestNotNull(TEXT("Gruppe hat eine Koboldart"), Group.Type.Get());
				}
			}
		}
		TestEqual(TEXT("genau ein Boss"), Bosses, 1);
		TestTrue(TEXT("Boss am Ende"), Plan->Steps.Last().Type == ELARunStepType::Boss);
	}
	return true;
}

#endif
