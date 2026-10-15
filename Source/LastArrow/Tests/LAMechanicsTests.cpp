#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/LADuckTestUtils.h"
#include "Castle/LATreasureVault.h"
#include "Combat/LACombatLibrary.h"
#include "Combat/LAHealthComponent.h"
#include "EngineUtils.h"
#include "Enemies/LAEnemyRegistry.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Weapons/LAArrowProjectile.h"
#include "Weapons/LAProjectilePool.h"

namespace
{
	/** Startet einen Pfeil in +X-Richtung auf Körperhöhe (kein Kopftreffer). */
	ALAArrowProjectile* Shoot(FLATestWorld& W, const FVector& From, const FLAArrowPayload& Payload)
	{
		ULAProjectilePool* Pool = W.World->GetSubsystem<ULAProjectilePool>();
		ALAArrowProjectile* Arrow = Pool->Acquire(nullptr, nullptr);
		Arrow->Launch(From, FVector::ForwardVector, 6000.f, Payload, /*bCosmetic*/ false);
		return Arrow;
	}

	FLAArrowPayload BasePayload(float Damage = 10.f)
	{
		FLAArrowPayload Payload;
		Payload.Damage = Damage;
		Payload.GravityScale = 0.f;
		return Payload;
	}

	float Hurt(const ALADuckBase* Duck)
	{
		return Duck->GetHealthComponent()->GetMaxHealth() - Duck->GetHealthComponent()->GetHealth();
	}

	int32 CountFlying(FLATestWorld& W)
	{
		int32 Count = 0;
		for (TActorIterator<ALAArrowProjectile> It(W.World); It; ++It)
		{
			Count += It->IsInFlight() ? 1 : 0;
		}
		return Count;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAPierceTest, "LastArrow.Mechanics.PiercingArrowHitsTwoInARow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAPierceTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	W.MakeGameState();
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ULADuckTypeData* Type = LATest::MakeDuckType();
	ALADuckBase* A = LATest::SpawnIdleDuck(W, Type, Lane, FVector(-3000, 0, 100));
	ALADuckBase* B = LATest::SpawnIdleDuck(W, Type, Lane, FVector(-2700, 0, 100));

	FLAArrowPayload Payload = BasePayload();
	Payload.PierceLeft = 1;
	Shoot(W, FVector(-3500, 0, 60), Payload);
	W.Tick(0.4f);
	TestTrue(TEXT("erster Kobold getroffen"), Hurt(A) > 0.f);
	TestTrue(TEXT("zweiter Kobold durchschlagen getroffen"), Hurt(B) > 0.f);
	TestTrue(TEXT("durchgeschlagener Pfeil macht weniger Schaden"), Hurt(B) < Hurt(A));

	// Ohne Durchschlag bleibt der Pfeil im ersten stecken
	ALADuckBase* C = LATest::SpawnIdleDuck(W, Type, Lane, FVector(-5000, 0, 100));
	ALADuckBase* D = LATest::SpawnIdleDuck(W, Type, Lane, FVector(-4700, 0, 100));
	Shoot(W, FVector(-5500, 0, 60), BasePayload());
	W.Tick(0.4f);
	TestTrue(TEXT("erster getroffen"), Hurt(C) > 0.f);
	TestEqual(TEXT("zweiter unberührt"), Hurt(D), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLARicochetTest, "LastArrow.Mechanics.RicochetJumpsToTheNextKobold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLARicochetTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	W.MakeGameState();
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ULADuckTypeData* Type = LATest::MakeDuckType();
	ALADuckBase* A = LATest::SpawnIdleDuck(W, Type, Lane, FVector(-3000, 0, 100));
	ALADuckBase* B = LATest::SpawnIdleDuck(W, Type, Lane, FVector(-3000, 500, 100));   // seitlich, nicht im Weg
	ALADuckBase* Far = LATest::SpawnIdleDuck(W, Type, Lane, FVector(-3000, -3000, 100));

	FLAArrowPayload Payload = BasePayload(40.f);
	Payload.RicochetsLeft = 1;
	Payload.RicochetRadius = 900.f;
	Payload.RicochetDamageFalloff = 0.5f;
	Shoot(W, FVector(-3500, 0, 60), Payload);
	W.Tick(0.6f);
	TestTrue(TEXT("A getroffen"), Hurt(A) > 0.f);
	TestTrue(TEXT("B vom Abpraller getroffen"), Hurt(B) > 0.f);
	// Der Abpraller zielt auf den Kopf: halber Schaden, aber Kopftreffer x2
	TestEqual(*FString::Printf(TEXT("Abpraller: halber Schaden mal Kopftreffer (A %.1f, B %.1f)"), Hurt(A), Hurt(B)), Hurt(B), Hurt(A) * 0.5f * 2.f, 2.f);
	TestEqual(TEXT("zu weit entfernter Kobold unberührt"), Hurt(Far), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLASplitTest, "LastArrow.Mechanics.SplitArrowFansOutOnHit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLASplitTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	W.MakeGameState();
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ULADuckTypeData* Type = LATest::MakeDuckType();
	LATest::SpawnIdleDuck(W, Type, Lane, FVector(-3000, 0, 100));

	FLAArrowPayload Payload = BasePayload();
	Payload.SplitCount = 3;
	Payload.SplitGenerations = 1;
	Shoot(W, FVector(-3500, 0, 60), Payload);
	W.Tick(0.15f);   // bis kurz nach dem Treffer
	TestTrue(TEXT("drei Splitter fliegen"), CountFlying(W) >= 3);

	// Splitter teilen sich nicht noch einmal (Generation 1)
	W.Tick(0.3f);
	TestTrue(TEXT("nicht mehr als drei Splitter"), CountFlying(W) <= 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAChainDamageTest, "LastArrow.Mechanics.ChainLightningHitsNeighbours",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAChainDamageTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	W.MakeGameState();
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ULADuckTypeData* Type = LATest::MakeDuckType();
	ALADuckBase* A = LATest::SpawnIdleDuck(W, Type, Lane, FVector(-3000, 0, 100));
	ALADuckBase* B = LATest::SpawnIdleDuck(W, Type, Lane, FVector(-3000, 400, 100));
	ALADuckBase* C = LATest::SpawnIdleDuck(W, Type, Lane, FVector(-3000, 800, 100));
	ALADuckBase* Far = LATest::SpawnIdleDuck(W, Type, Lane, FVector(-3000, 4000, 100));

	FLAArrowPayload Payload = BasePayload(10.f);
	Payload.ChainJumps = 2;
	Payload.ChainDamage = 25.f;
	Payload.ChainRadius = 700.f;
	Shoot(W, FVector(-3500, 0, 60), Payload);
	W.Tick(0.4f);
	TestTrue(TEXT("A direkt getroffen"), Hurt(A) > 0.f);
	TestEqual(TEXT("B vom Blitz"), Hurt(B), 25.f, 0.5f);
	TestEqual(TEXT("C vom zweiten Sprung, etwas schwächer"), Hurt(C), 25.f * 0.9f, 0.5f);
	TestEqual(TEXT("Ferner unberührt"), Hurt(Far), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAMagnetTest, "LastArrow.Mechanics.MagnetPullsLightKobolds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAMagnetTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	W.MakeGameState();
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ULADuckTypeData* Type = LATest::MakeDuckType();
	ULADuckTypeData* Heavy = LATest::MakeDuckType();
	Heavy->BodyScale = 1.5f;
	ALADuckBase* Target = LATest::SpawnIdleDuck(W, Type, Lane, FVector(-3000, 0, 100));
	ALADuckBase* Light = LATest::SpawnIdleDuck(W, Type, Lane, FVector(-3000, 500, 100));
	ALADuckBase* Tank = LATest::SpawnIdleDuck(W, Heavy, Lane, FVector(-3000, -500, 100));

	FLAArrowPayload Payload = BasePayload();
	Payload.MagnetRadius = 900.f;
	Payload.MagnetStrength = 900.f;
	Shoot(W, FVector(-3500, 0, 60), Payload);
	W.Tick(0.4f);
	const FVector LightPull = Light->GetLastPull();
	TestTrue(*FString::Printf(TEXT("leichter Kobold wird zur Mitte gezogen (Zug Y %.1f)"), LightPull.Y), LightPull.Y < -300.0);
	TestTrue(TEXT("Tank bleibt stehen"), Tank->GetLastPull().IsNearlyZero());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAShieldTest, "LastArrow.Mechanics.ShieldBlocksFrontalBodyShots",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAShieldTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ULADuckTypeData* Type = LATest::MakeDuckType();
	Type->ShieldFrontFactor = 0.25f;
	Type->MaxHealth = 100000.f;
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, Type, Lane, FVector(-3000, 0, 100));   // blickt nach +X

	FLAArrowPayload Payload = BasePayload(40.f);
	// Pfeil fliegt nach -X: trifft von vorn
	const float Front = ULACombatLibrary::ApplyArrowHit(nullptr, Duck, Payload, false, FVector(-1, 0, 0)).Damage;
	TestEqual(TEXT("von vorn auf den Körper: Schild fängt 75 % ab"), Front, 10.f, 0.01f);
	// Pfeil fliegt nach +X: trifft den Rücken
	const float Back = ULACombatLibrary::ApplyArrowHit(nullptr, Duck, Payload, false, FVector(1, 0, 0)).Damage;
	TestEqual(TEXT("von hinten: voller Schaden"), Back, 40.f, 0.01f);
	// Kopftreffer ignorieren das Schild
	const float Head = ULACombatLibrary::ApplyArrowHit(nullptr, Duck, Payload, true, FVector(-1, 0, 0)).Damage;
	TestEqual(TEXT("Kopftreffer: doppelter Schaden ohne Schild"), Head, 80.f, 0.01f);
	// Durchschlag drückt das Schild halb weg
	FLAArrowPayload Piercing = Payload;
	Piercing.PierceLeft = 1;
	const float Pierce = ULACombatLibrary::ApplyArrowHit(nullptr, Duck, Piercing, false, FVector(-1, 0, 0)).Damage;
	TestTrue(TEXT("Durchschlag kommt besser durch"), Pierce > Front + 1.f && Pierce < 40.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLACritAndConditionTest, "LastArrow.Mechanics.CritAndFrozenBonusApply",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLACritAndConditionTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ULADuckTypeData* Type = LATest::MakeDuckType();
	Type->MaxHealth = 100000.f;
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, Type, Lane, FVector(-3000, 0, 100));

	FLAArrowPayload Crit = BasePayload(10.f);
	Crit.CritChance = 1.f;
	Crit.CritMultiplier = 3.f;
	const FLAHitInfo CritHit = ULACombatLibrary::ApplyArrowHit(nullptr, Duck, Crit, false);
	TestTrue(TEXT("Krit erkannt"), CritHit.bCrit);
	TestEqual(TEXT("Krit-Schaden x3"), CritHit.Damage, 30.f, 0.01f);

	FLAArrowPayload Conditional = BasePayload(10.f);
	FLAStatModifier Mod;
	Mod.Stat = ELAStat::Damage;
	Mod.Op = ELAStatOp::More;
	Mod.Value = 1.f;
	Mod.RequiredStatus = int32(ELATargetStatus::Frozen);
	Conditional.ConditionalDamage = { Mod };
	TestEqual(TEXT("ungefroren: normaler Schaden"), ULACombatLibrary::ApplyArrowHit(nullptr, Duck, Conditional, false).Damage, 10.f, 0.01f);
	Duck->ApplyFreeze(2.f);
	TestEqual(TEXT("gefroren: doppelter Schaden"), ULACombatLibrary::ApplyArrowHit(nullptr, Duck, Conditional, false).Damage, 20.f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAStatusEffectsTest, "LastArrow.Mechanics.BleedStacksAndFreezeStopsMovement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAStatusEffectsTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	W.MakeGameState();
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ULADuckTypeData* Type = LATest::MakeDuckType();
	Type->MaxHealth = 1000.f;
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, Type, Lane, FVector(-3000, 0, 100));
	const float BaseSpeed = Duck->GetCharacterMovement()->MaxWalkSpeed;

	// Blutung: zwei Treffer = zwei Stapel
	Duck->ApplyBleed(10.f, 3.f, 5, nullptr, false);
	Duck->ApplyBleed(10.f, 3.f, 5, nullptr, false);
	TestTrue(TEXT("blutet"), Duck->IsBleeding());
	W.Tick(1.f);
	TestEqual(TEXT("2 Stapel x 10 Schaden pro Sekunde"), Hurt(Duck), 20.f, 4.f);
	W.Tick(3.f);
	TestFalse(TEXT("Blutung endet nach der Dauer"), Duck->IsBleeding());
	const float AfterBleed = Hurt(Duck);
	W.Tick(1.f);
	TestEqual(TEXT("danach kein Schaden mehr"), Hurt(Duck), AfterBleed, 0.01f);

	// Einfrieren: steht still und taut auf
	Duck->ApplyFreeze(1.f);
	TestTrue(TEXT("gefroren"), Duck->IsFrozen());
	TestEqual(TEXT("steht still"), Duck->GetCharacterMovement()->MaxWalkSpeed, 0.f);
	W.Tick(1.3f);
	TestFalse(TEXT("aufgetaut"), Duck->IsFrozen());
	TestEqual(TEXT("läuft wieder"), Duck->GetCharacterMovement()->MaxWalkSpeed, BaseSpeed);

	// Betäuben: steht still, ohne Status-Flag
	Duck->ApplyStun(0.5f);
	TestEqual(TEXT("betäubt steht still"), Duck->GetCharacterMovement()->MaxWalkSpeed, 0.f);
	TestFalse(TEXT("kein Frost-Status"), Duck->IsFrozen());
	W.Tick(0.8f);
	TestEqual(TEXT("wieder beweglich"), Duck->GetCharacterMovement()->MaxWalkSpeed, BaseSpeed);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLABleedSpreadTest, "LastArrow.Mechanics.BleedSpreadsOnDeath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLABleedSpreadTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	W.MakeGameState();
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ULADuckTypeData* Type = LATest::MakeDuckType();
	ALADuckBase* Dying = LATest::SpawnIdleDuck(W, Type, Lane, FVector(-3000, 0, 100));
	ALADuckBase* Neighbour = LATest::SpawnIdleDuck(W, Type, Lane, FVector(-3000, 300, 100));

	Dying->ApplyBleed(5.f, 4.f, 5, nullptr, /*bSpread*/ true);
	TestFalse(TEXT("Nachbar blutet noch nicht"), Neighbour->IsBleeding());
	Dying->GetHealthComponent()->ApplyDamage(100000.f, nullptr, nullptr);
	TestTrue(TEXT("Blutung ist auf den Nachbarn gesprungen"), Neighbour->IsBleeding());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAHealerKillGoldTest, "LastArrow.Mechanics.HealerHealsAndKillsPayGold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAHealerKillGoldTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAGameState* State = W.MakeGameState();
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	State->SetVault(Vault);

	ULADuckTypeData* Healer = LATest::MakeDuckType();
	Healer->HealAmount = 20.f;
	Healer->HealInterval = 1.f;
	Healer->HealRadius = 600.f;
	ULADuckTypeData* Normal = LATest::MakeDuckType();
	Normal->MaxHealth = 100.f;
	Normal->KillGold = 7;
	ALADuckBase* HealerDuck = LATest::SpawnIdleDuck(W, Healer, Lane, FVector(-3000, 0, 100));
	ALADuckBase* Hurt1 = LATest::SpawnIdleDuck(W, Normal, Lane, FVector(-3000, 300, 100));
	ALADuckBase* FarAway = LATest::SpawnIdleDuck(W, Normal, Lane, FVector(-3000, 3000, 100));
	Hurt1->GetHealthComponent()->ApplyDamage(50.f, nullptr, nullptr);
	FarAway->GetHealthComponent()->ApplyDamage(50.f, nullptr, nullptr);
	W.Tick(2.2f);
	TestTrue(TEXT("Heiler heilt Nachbarn"), Hurt(Hurt1) < 50.f - 15.f);
	TestEqual(TEXT("Heiler heilt nicht aus der Ferne"), Hurt(FarAway), 50.f);
	TestEqual(TEXT("Heiler heilt sich nicht selbst"), Hurt(HealerDuck), 0.f);

	const int32 Before = Vault->GetGold();
	FarAway->GetHealthComponent()->ApplyDamage(100000.f, nullptr, nullptr);
	TestEqual(TEXT("Abschuss bringt Kill-Gold in die Schatzkammer"), Vault->GetGold(), Before + 7);
	return true;
}

#endif
