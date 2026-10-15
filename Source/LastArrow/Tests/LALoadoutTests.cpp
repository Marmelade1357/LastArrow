#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Arrows/LALoadoutComponent.h"
#include "Arrows/LAArrowDefinition.h"
#include "Arrows/LAUpgradeDefinition.h"

namespace
{
	ULAArrowDefinition* MakeArrow() { return NewObject<ULAArrowDefinition>(GetTransientPackage()); }

	ULAUpgradeDefinition* MakeUpgrade(ELAUpgradeScope Scope, ELAStat Stat, ELAStatOp Op, float Value, int32 MaxStacks = 5)
	{
		ULAUpgradeDefinition* Upgrade = NewObject<ULAUpgradeDefinition>(GetTransientPackage());
		Upgrade->Scope = Scope;
		Upgrade->MaxStacks = MaxStacks;
		FLAStatModifier Mod;
		Mod.Stat = Stat;
		Mod.Op = Op;
		Mod.Value = Value;
		Upgrade->Modifiers.Add(Mod);
		return Upgrade;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLALoadoutSlotRulesTest, "LastArrow.Loadout.SlotHelpersFindFreeAndNextSlot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLALoadoutSlotRulesTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("erster freier Slot"), LALoadout::FirstFreeSlot({ true, false, true }), 1);
	TestEqual(TEXT("alle belegt"), LALoadout::FirstFreeSlot({ true, true, true }), INDEX_NONE);
	TestEqual(TEXT("weiter über leeren Slot"), LALoadout::NextOccupied({ true, false, true }, 0, 1), 2);
	TestEqual(TEXT("rückwärts mit Umbruch"), LALoadout::NextOccupied({ true, false, true }, 0, -1), 2);
	TestEqual(TEXT("vorwärts mit Umbruch"), LALoadout::NextOccupied({ true, false, true }, 2, 1), 0);
	TestEqual(TEXT("einziger Slot bleibt"), LALoadout::NextOccupied({ true, false, false }, 0, 1), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLALoadoutArrowsTest, "LastArrow.Loadout.ThreeSlotsMeanRealDecisions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLALoadoutArrowsTest::RunTest(const FString& Parameters)
{
	ULALoadoutComponent* Loadout = NewObject<ULALoadoutComponent>(GetTransientPackage());
	ULAArrowDefinition* A = MakeArrow();
	ULAArrowDefinition* B = MakeArrow();
	ULAArrowDefinition* C = MakeArrow();
	ULAArrowDefinition* D = MakeArrow();

	TestEqual(TEXT("A in Slot 0"), Loadout->GiveArrow(A), 0);
	TestEqual(TEXT("B in Slot 1"), Loadout->GiveArrow(B), 1);
	TestEqual(TEXT("derselbe Pfeil nicht doppelt"), Loadout->GiveArrow(A), INDEX_NONE);
	TestEqual(TEXT("C in Slot 2"), Loadout->GiveArrow(C), 2);
	TestFalse(TEXT("alle Slots belegt"), Loadout->HasFreeSlot());
	TestEqual(TEXT("voll: kein vierter Pfeil"), Loadout->GiveArrow(D), INDEX_NONE);

	// Entscheidung: B durch D ersetzen
	TestTrue(TEXT("ersetzen"), Loadout->SetSlot(1, D));
	TestEqual(TEXT("D steht in Slot 1"), Loadout->FindSlot(D), 1);
	TestEqual(TEXT("B ist weg"), Loadout->FindSlot(B), INDEX_NONE);
	TestFalse(TEXT("derselbe Pfeil nicht in zwei Slots"), Loadout->SetSlot(2, D));
	TestFalse(TEXT("ungültiger Slot"), Loadout->SetSlot(3, A));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLALoadoutUpgradesTest, "LastArrow.Loadout.UpgradesStackAndTargetTheirArrow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLALoadoutUpgradesTest::RunTest(const FString& Parameters)
{
	ULALoadoutComponent* Loadout = NewObject<ULALoadoutComponent>(GetTransientPackage());
	ULAArrowDefinition* Explosive = MakeArrow();
	ULAArrowDefinition* Frost = MakeArrow();

	ULAUpgradeDefinition* BowDamage = MakeUpgrade(ELAUpgradeScope::Bow, ELAStat::Damage, ELAStatOp::Increase, 0.1f, 3);
	ULAUpgradeDefinition* Radius = MakeUpgrade(ELAUpgradeScope::Arrow, ELAStat::ExplosionRadius, ELAStatOp::Increase, 0.25f);
	Radius->TargetArrow = Explosive;
	ULAUpgradeDefinition* Gold = MakeUpgrade(ELAUpgradeScope::Global, ELAStat::GoldFromKills, ELAStatOp::Increase, 0.2f);
	ULAUpgradeDefinition* Legend = MakeUpgrade(ELAUpgradeScope::Bow, ELAStat::Damage, ELAStatOp::Add, 0.f, 1);
	Legend->GrantsFlag = TEXT("ChainReaction");

	TestTrue(TEXT("Schaden 1"), Loadout->AddUpgrade(BowDamage));
	TestTrue(TEXT("Schaden 2"), Loadout->AddUpgrade(BowDamage));
	TestTrue(TEXT("Schaden 3"), Loadout->AddUpgrade(BowDamage));
	TestFalse(TEXT("Stufenlimit 3"), Loadout->AddUpgrade(BowDamage));
	TestEqual(TEXT("drei Stufen"), Loadout->GetStacks(BowDamage), 3);
	Loadout->AddUpgrade(Radius);
	Loadout->AddUpgrade(Gold);

	TArray<FLAStatModifier> ForExplosive;
	Loadout->GatherModifiers(Explosive, ForExplosive);
	TArray<FLAStatModifier> ForFrost;
	Loadout->GatherModifiers(Frost, ForFrost);
	TestEqual(TEXT("Explosionspfeil: 3x Schaden, Radius, Gold"), ForExplosive.Num(), 5);
	TestEqual(TEXT("Frostpfeil: ohne den Radius-Bonus"), ForFrost.Num(), 4);
	TestEqual(TEXT("Radius +25 % nur für den Explosionspfeil"), LAStats::Resolve(100.f, ForExplosive, ELAStat::ExplosionRadius), 125.f, 0.01f);
	TestEqual(TEXT("Radius für Frost unverändert"), LAStats::Resolve(100.f, ForFrost, ELAStat::ExplosionRadius), 100.f, 0.01f);
	TestEqual(TEXT("Schaden +30 % durch drei Stufen"), LAStats::Resolve(100.f, ForFrost, ELAStat::Damage), 130.f, 0.01f);

	TestEqual(TEXT("Gold pro Kill +20 %"), Loadout->ResolveGlobal(ELAStat::GoldFromKills, 10.f), 12.f, 0.01f);

	TestFalse(TEXT("Flag fehlt"), Loadout->HasFlag(TEXT("ChainReaction")));
	Loadout->AddUpgrade(Legend);
	TestTrue(TEXT("Flag da"), Loadout->HasFlag(TEXT("ChainReaction")));
	return true;
}

#endif
