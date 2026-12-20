#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Enemies/LAAffix.h"
#include "Run/LAChapterMath.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAAffixRollTest, "LastArrow.Affix.RollFollowsTheChapterAndRank",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAAffixRollTest::RunTest(const FString& Parameters)
{
	FRandomStream Rng(7);
	int32 FirstChapter = 0;
	int32 Elite = 0;
	int32 Boss = 0;
	int32 Late = 0;
	int32 Doubles = 0;
	for (int32 i = 0; i < 400; ++i)
	{
		FirstChapter += LAAffix::Roll(0, 0, Rng) != 0 ? 1 : 0;
		Boss += LAAffix::Roll(5, 2, Rng) != 0 ? 1 : 0;
		Elite += LAAffix::Roll(1, 1, Rng) != 0 ? 1 : 0;
		const uint8 Mask = LAAffix::Roll(4, 0, Rng);
		Late += Mask != 0 ? 1 : 0;
		Doubles += LAAffix::BitCount(Mask) >= 2 ? 1 : 0;
		TestTrue(TEXT("nur gültige Bits"), (Mask & ~LAAffix::AllBits) == 0);
	}
	TestEqual(TEXT("im ersten Kapitel keine Eigenschaften"), FirstChapter, 0);
	TestEqual(TEXT("Bosse bekommen nie welche"), Boss, 0);
	TestEqual(TEXT("Elite-Kobolde ab Kapitel 2 immer"), Elite, 400);
	TestTrue(TEXT("später trägt etwa jeder dritte welche"), Late > 100 && Late < 220);
	TestTrue(TEXT("manche tragen zwei"), Doubles > 0);
	TestTrue(TEXT("Chance steigt und bleibt gedeckelt"), LAAffix::Chance(2) > LAAffix::Chance(1) && LAAffix::Chance(20) <= 0.4f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAAreaRotationTest, "LastArrow.Chapter.AreaChangesAfterEveryBoss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAAreaRotationTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Kapitel 1 im Startgebiet"), LAArea::InChapter(ELAArea::Forest, 0), ELAArea::Forest);
	TestEqual(TEXT("danach der Sumpf"), LAArea::InChapter(ELAArea::Forest, 1), ELAArea::Swamp);
	TestEqual(TEXT("danach Frostland"), LAArea::InChapter(ELAArea::Forest, 2), ELAArea::Frost);
	TestEqual(TEXT("danach Aschland"), LAArea::InChapter(ELAArea::Forest, 3), ELAArea::Ember);
	TestEqual(TEXT("dann wieder der Wald"), LAArea::InChapter(ELAArea::Forest, 4), ELAArea::Forest);
	TestEqual(TEXT("Start im Sumpf"), LAArea::InChapter(ELAArea::Swamp, 1), ELAArea::Frost);
	for (int32 Chapter = 0; Chapter < 12; ++Chapter)
	{
		TestTrue(TEXT("jedes Kapitel ein anderes Gebiet als das davor"), LAArea::InChapter(ELAArea::Forest, Chapter) != LAArea::InChapter(ELAArea::Forest, Chapter + 1));
	}
	TestTrue(TEXT("Leben wachsen nach Kapitel 4 langsamer"),
		LAChapter::HealthFactor(6) / LAChapter::HealthFactor(5) < LAChapter::HealthFactor(2) / LAChapter::HealthFactor(1));
	return true;
}

#endif
