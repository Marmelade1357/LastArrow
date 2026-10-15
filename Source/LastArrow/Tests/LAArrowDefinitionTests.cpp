#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Arrows/LAArrowDefinition.h"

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAArrowDefinitionPayloadTest, "LastArrow.Arrows.DefinitionFillsPayloadAndUpgradesStack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAArrowDefinitionPayloadTest::RunTest(const FString& Parameters)
{
	ULAArrowDefinition* Piercing = NewObject<ULAArrowDefinition>(GetTransientPackage());
	Piercing->PierceCount = 2;
	Piercing->RicochetCount = 1;
	Piercing->SplitCount = 3;
	Piercing->ChainJumps = 2;

	FLAArrowPayload Payload;
	Payload.Damage = 40.f;
	Piercing->ApplyTo(Payload, {});
	TestTrue(TEXT("Definition erkannt"), Payload.bHasDefinition);
	TestEqual(TEXT("Durchschlag"), Payload.PierceLeft, 2);
	TestEqual(TEXT("Abpraller"), Payload.RicochetsLeft, 1);
	TestEqual(TEXT("Split"), Payload.SplitCount, 3);
	TestEqual(TEXT("Split-Generation mindestens 1"), Payload.SplitGenerations, 1);
	TestEqual(TEXT("Kette"), Payload.ChainJumps, 2);
	TestEqual(TEXT("Schaden ohne Modifikatoren unverändert"), Payload.Damage, 40.f);

	// Run-Upgrades obendrauf: +1 Durchschlag, +25 % Schaden, +10 % Krit
	FLAArrowPayload Upgraded;
	Upgraded.Damage = 40.f;
	Piercing->ApplyTo(Upgraded, { Mod(ELAStat::PierceCount, ELAStatOp::Add, 1.f), Mod(ELAStat::Damage, ELAStatOp::Increase, 0.25f), Mod(ELAStat::CritChance, ELAStatOp::Add, 0.1f) });
	TestEqual(TEXT("Durchschlag + 1"), Upgraded.PierceLeft, 3);
	TestEqual(TEXT("Schaden + 25 %"), Upgraded.Damage, 50.f, 0.01f);
	TestEqual(TEXT("Krit-Chance"), Upgraded.CritChance, 0.1f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAArrowConditionalTest, "LastArrow.Arrows.ConditionalDamageStaysOutOfBaseDamage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAArrowConditionalTest::RunTest(const FString& Parameters)
{
	ULAArrowDefinition* Frost = NewObject<ULAArrowDefinition>(GetTransientPackage());
	Frost->Modifiers = { Mod(ELAStat::Damage, ELAStatOp::More, 0.5f, int32(ELATargetStatus::Frozen)) };
	FLAArrowPayload Payload;
	Payload.Damage = 20.f;
	Frost->ApplyTo(Payload, {});
	TestEqual(TEXT("Grundschaden ohne Bonus"), Payload.Damage, 20.f);
	TestEqual(TEXT("Bedingung wird mitgegeben"), Payload.ConditionalDamage.Num(), 1);
	TestEqual(TEXT("gegen Gefrorene +50 %"), LAStats::Resolve(Payload.Damage, Payload.ConditionalDamage, ELAStat::Damage, int32(ELATargetStatus::Frozen)), 30.f, 0.01f);
	TestEqual(TEXT("gegen Normale nichts"), LAStats::Resolve(Payload.Damage, Payload.ConditionalDamage, ELAStat::Damage, 0), 20.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAArrowRunOnlyTest, "LastArrow.Arrows.UpgradesWorkWithoutDefinition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAArrowRunOnlyTest::RunTest(const FString& Parameters)
{
	FLAArrowPayload Payload;
	Payload.Damage = 25.f;
	Payload.ExplosionRadius = 350.f;
	Payload.ExplosionDamage = 70.f;
	ULAArrowDefinition::ResolveModifiers(Payload, { Mod(ELAStat::ExplosionRadius, ELAStatOp::Increase, 0.25f), Mod(ELAStat::CritChance, ELAStatOp::Add, 5.f), Mod(ELAStat::Range, ELAStatOp::Increase, 0.1f) });
	TestEqual(TEXT("Explosionsradius + 25 %"), Payload.ExplosionRadius, 437.5f, 0.1f);
	TestEqual(TEXT("Explosionsschaden unverändert"), Payload.ExplosionDamage, 70.f);
	TestEqual(TEXT("Krit-Chance höchstens 100 %"), Payload.CritChance, 1.f);
	TestEqual(TEXT("Reichweite + 10 %"), Payload.RangeMultiplier, 1.1f, 0.001f);

	FLAArrowPayload NoExplosion;
	ULAArrowDefinition::ResolveModifiers(NoExplosion, { Mod(ELAStat::ExplosionRadius, ELAStatOp::Add, 200.f) });
	TestEqual(TEXT("ohne Explosion bleibt der Radius 0"), NoExplosion.ExplosionRadius, 0.f);
	return true;
}

#endif
