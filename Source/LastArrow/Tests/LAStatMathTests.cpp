#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Arrows/LAStatMath.h"

namespace
{
	FLAStatModifier Mod(ELAStat Stat, ELAStatOp Op, float Value, int32 Required = 0)
	{
		FLAStatModifier M;
		M.Stat = Stat;
		M.Op = Op;
		M.Value = Value;
		M.RequiredStatus = Required;
		return M;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAStatOrderTest, "LastArrow.Arrows.StatsAddThenIncreaseThenMore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAStatOrderTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("ohne Modifikatoren unverändert"), LAStats::Resolve(25.f, {}, ELAStat::Damage), 25.f);

	// (25 + 5) × (1 + 0.1 + 0.2) × 1.5 × 1.5
	const TArray<FLAStatModifier> Mods = {
		Mod(ELAStat::Damage, ELAStatOp::Add, 5.f),
		Mod(ELAStat::Damage, ELAStatOp::Increase, 0.1f),
		Mod(ELAStat::Damage, ELAStatOp::Increase, 0.2f),
		Mod(ELAStat::Damage, ELAStatOp::More, 0.5f),
		Mod(ELAStat::Damage, ELAStatOp::More, 0.5f),
		Mod(ELAStat::PierceCount, ELAStatOp::Add, 3.f)   // anderer Wert, zählt nicht
	};
	TestEqual(TEXT("Add, dann Increase addiert, dann More einzeln"), LAStats::Resolve(25.f, Mods, ELAStat::Damage), 30.f * 1.3f * 2.25f, 0.01f);
	TestEqual(TEXT("anderer Wert getrennt"), LAStats::Resolve(0.f, Mods, ELAStat::PierceCount), 3.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAStatConditionTest, "LastArrow.Arrows.StatConditionsNeedTargetStatus",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAStatConditionTest::RunTest(const FString& Parameters)
{
	const int32 Frozen = int32(ELATargetStatus::Frozen);
	const int32 FrozenAndBleeding = Frozen | int32(ELATargetStatus::Bleeding);
	const TArray<FLAStatModifier> Mods = { Mod(ELAStat::Damage, ELAStatOp::More, 1.f, Frozen) };

	TestEqual(TEXT("normales Ziel: kein Bonus"), LAStats::Resolve(10.f, Mods, ELAStat::Damage, 0), 10.f);
	TestEqual(TEXT("gefrorenes Ziel: doppelter Schaden"), LAStats::Resolve(10.f, Mods, ELAStat::Damage, Frozen), 20.f);
	TestEqual(TEXT("mehrere Status: Bedingung bleibt erfüllt"), LAStats::Resolve(10.f, Mods, ELAStat::Damage, FrozenAndBleeding), 20.f);

	const TArray<FLAStatModifier> Both = { Mod(ELAStat::Damage, ELAStatOp::More, 1.f, FrozenAndBleeding) };
	TestEqual(TEXT("beide Status nötig: nur einer reicht nicht"), LAStats::Resolve(10.f, Both, ELAStat::Damage, Frozen), 10.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAStatCountTest, "LastArrow.Arrows.CountsRoundAndNeverGoNegative",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAStatCountTest::RunTest(const FString& Parameters)
{
	const TArray<FLAStatModifier> Mods = { Mod(ELAStat::RicochetCount, ELAStatOp::Add, 2.f), Mod(ELAStat::RicochetCount, ELAStatOp::Increase, 0.25f) };
	TestEqual(TEXT("(0 + 2) × 1.25 = 2.5 → 3"), LAStats::ResolveCount(0.f, Mods, ELAStat::RicochetCount), 3);
	const TArray<FLAStatModifier> Down = { Mod(ELAStat::PierceCount, ELAStatOp::Add, -5.f) };
	TestEqual(TEXT("nie unter 0"), LAStats::ResolveCount(1.f, Down, ELAStat::PierceCount), 0);
	const TArray<FLAStatModifier> Crazy = { Mod(ELAStat::Damage, ELAStatOp::Increase, -3.f) };
	TestEqual(TEXT("Increase kann den Wert höchstens auf 0 drücken"), LAStats::Resolve(10.f, Crazy, ELAStat::Damage), 0.f);
	return true;
}

#endif
