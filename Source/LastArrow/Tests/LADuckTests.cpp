#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/LADuckTestUtils.h"
#include "Castle/LADefenseStructure.h"
#include "Castle/LATreasureVault.h"
#include "Combat/LAHealthComponent.h"
#include "Enemies/LAEnemyRegistry.h"
#include "GameFramework/CharacterMovementComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLARegistryTest, "LastArrow.Registry.RegisterAndUnregister",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLARegistryTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ULAEnemyRegistry* Registry = W.World->GetSubsystem<ULAEnemyRegistry>();
	TestNotNull(TEXT("Registry existiert"), Registry);
	if (!Registry)
	{
		return false;
	}

	int32 Broadcasts = 0;
	int32 LastCount = -1;
	Registry->OnDuckCountChanged.AddLambda([&](int32 Num) { ++Broadcasts; LastCount = Num; });

	ULADuckTypeData* Type = LATest::MakeDuckType();
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADuckBase* A = LATest::SpawnIdleDuck(W, Type, Lane, FVector(0, 0, 100));
	ALADuckBase* B = LATest::SpawnIdleDuck(W, Type, Lane, FVector(300, 0, 100));
	TestEqual(TEXT("zwei Enten angemeldet"), Registry->GetNumDucks(), 2);
	TestEqual(TEXT("zwei Meldungen"), Broadcasts, 2);

	Registry->Register(A);
	TestEqual(TEXT("keine Doppelten"), Registry->GetNumDucks(), 2);
	TestEqual(TEXT("keine Meldung bei Doppeltem"), Broadcasts, 2);

	B->Destroy();
	TestEqual(TEXT("abgemeldet beim Entfernen"), Registry->GetNumDucks(), 1);
	TestEqual(TEXT("letzte Anzahl"), LastCount, 1);
	TestTrue(TEXT("A ist noch drin"), Registry->GetDucks().Contains(A));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLASpawnDuckTest, "LastArrow.Duck.SpawnAppliesTypeData",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLASpawnDuckTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ULADuckTypeData* Type = LATest::MakeDuckType();
	Type->MaxHealth = 200.f;
	Type->WalkSpeed = 500.f;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);

	ALADuckBase* Duck = ALADuckBase::SpawnDuck(W.World, Type, Lane, 1.5f);
	TestNotNull(TEXT("Ente gespawnt"), Duck);
	if (!Duck)
	{
		return false;
	}
	TestEqual(TEXT("MaxHealth × HealthMultiplier"), Duck->GetHealthComponent()->GetMaxHealth(), 300.f);
	TestEqual(TEXT("voll geheilt"), Duck->GetHealthComponent()->GetHealth(), 300.f);
	TestEqual(TEXT("Tempo"), Duck->GetCharacterMovement()->MaxWalkSpeed, 500.f);
	TestTrue(TEXT("Typdaten"), Duck->GetTypeData() == Type);
	TestTrue(TEXT("Lane"), Duck->GetLane() == Lane);
	TestTrue(TEXT("am Lane-Anfang (seitlich versetzt um höchstens 120)"), FVector::Dist2D(Duck->GetActorLocation(), FVector::ZeroVector) < 160.f);
	TestEqual(TEXT("in der Registry"), W.World->GetSubsystem<ULAEnemyRegistry>()->GetNumDucks(), 1);

	TestNull(TEXT("ohne Lane kein Spawn"), ALADuckBase::SpawnDuck(W.World, Type, nullptr, 1.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLADuckGateQueryTest, "LastArrow.Duck.BlockedByStructure",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLADuckGateQueryTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADefenseStructure* Gate = W.Spawn<ALADefenseStructure>(FVector(1500, 0, 250));
	Lane->SetBlockingStructure(Gate);
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, LATest::MakeDuckType(), Lane, FVector(0, 0, 100));

	TestFalse(TEXT("am Start nicht blockiert"), Duck->IsBlockedByStructure());
	Duck->SetLaneProgress(1350.f);
	TestTrue(TEXT("am Angriffspunkt blockiert"), Duck->IsBlockedByStructure());
	TestTrue(TEXT("blockierendes Tor"), Duck->GetBlockingStructure() == Gate);
	Gate->DamageStructure(99999.f, nullptr);
	TestFalse(TEXT("nach dem Fall nicht mehr blockiert"), Duck->IsBlockedByStructure());

	TestFalse(TEXT("nicht am Ende"), Duck->IsAtLaneEnd());
	Duck->SetLaneProgress(3000.f);
	TestTrue(TEXT("am Ende"), Duck->IsAtLaneEnd());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLADuckLootZoneTest, "LastArrow.Duck.LootZoneAndLoot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLADuckLootZoneTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAGameState* GameState = W.MakeGameState();
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>(FVector(5000, 0, 0));
	GameState->SetVault(Vault);
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, LATest::MakeDuckType(), Lane, FVector(0, 0, 100));

	TestTrue(TEXT("Kammer über GameState"), Duck->GetVault() == Vault);
	TestFalse(TEXT("weit weg"), Duck->IsInLootZone());
	Duck->SetActorLocation(FVector(5000, 100, 100));
	TestTrue(TEXT("in der LootZone"), Duck->IsInLootZone());

	TestFalse(TEXT("noch nicht geplündert"), Duck->HasLooted());
	Duck->SetLoot(25);
	TestTrue(TEXT("geplündert"), Duck->HasLooted());
	TestEqual(TEXT("trägt 25"), Duck->GetCarriedGold(), 25);

	// Review Focus 3: leere Kammer → 0 Beute, trotzdem geplündert (flieht)
	ALADuckBase* Unlucky = LATest::SpawnIdleDuck(W, LATest::MakeDuckType(), Lane, FVector(0, 300, 100));
	Unlucky->SetLoot(0);
	TestTrue(TEXT("leer geplündert zählt"), Unlucky->HasLooted());
	TestEqual(TEXT("trägt nichts"), Unlucky->GetCarriedGold(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLADuckStatsAndRushTest, "LastArrow.Duck.StatsAndRush",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLADuckStatsAndRushTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);

	ULADuckTypeData* Berserker = LATest::MakeDuckType();
	Berserker->WalkSpeed = 300.f;
	Berserker->RushDistance = 600.f;
	Berserker->StructureDamage = 10.f;
	Berserker->StructureDamageMultiplier = 4.f;
	Berserker->StealAmount = 25;
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, Berserker, Lane, FVector(0, 0, 100));

	TestEqual(TEXT("Schaden je Schlag"), Duck->GetStructureDamagePerHit(), 40.f);
	TestEqual(TEXT("Beute"), Duck->GetStealAmount(), 25);
	TestEqual(TEXT("Intervall"), Duck->GetAttackInterval(), 1.f);

	Duck->UpdateRush(FVector(1000, 0, 100));
	TestFalse(TEXT("weit weg: kein Ansturm"), Duck->IsRushing());
	TestEqual(TEXT("normales Tempo"), Duck->GetCharacterMovement()->MaxWalkSpeed, 300.f);
	Duck->UpdateRush(FVector(500, 0, 100));
	TestTrue(TEXT("nah: Ansturm"), Duck->IsRushing());
	TestEqual(TEXT("1,8-faches Tempo"), Duck->GetCharacterMovement()->MaxWalkSpeed, 540.f, 0.1f);
	Duck->SetRushing(false);
	TestEqual(TEXT("zurück auf normal"), Duck->GetCharacterMovement()->MaxWalkSpeed, 300.f);

	ALADuckBase* Standard = LATest::SpawnIdleDuck(W, LATest::MakeDuckType(), Lane, FVector(0, 300, 100));
	Standard->UpdateRush(FVector(10, 300, 100));
	TestFalse(TEXT("ohne RushDistance nie"), Standard->IsRushing());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLADuckEscapeTest, "LastArrow.Duck.EscapeRemovesDuck",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLADuckEscapeTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, LATest::MakeDuckType(), Lane, FVector(0, 0, 100));
	Duck->SetLoot(25);
	Duck->Escape();
	TestTrue(TEXT("entkommen"), Duck->HasEscaped());
	W.Tick(0.3f);
	TestFalse(TEXT("danach entfernt"), IsValid(Duck));
	TestEqual(TEXT("aus der Registry"), W.World->GetSubsystem<ULAEnemyRegistry>()->GetNumDucks(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLADuckHitPopTest, "LastArrow.Duck.HitPopsAndSettles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLADuckHitPopTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, LATest::MakeDuckType(), Lane, FVector(0, 0, 100));
	const FVector Base = Duck->GetBodyVisualScale();

	TestFalse(TEXT("zuerst kein Pop"), Duck->IsHitPopActive());
	Duck->GetHealthComponent()->ApplyDamage(10.f, nullptr, nullptr);
	TestTrue(TEXT("Treffer startet den Pop"), Duck->IsHitPopActive());
	W.Tick(0.07f);
	TestFalse(TEXT("mittendrin anders skaliert"), Duck->GetBodyVisualScale().Equals(Base, 0.001));
	W.Tick(0.5f);
	TestFalse(TEXT("danach vorbei"), Duck->IsHitPopActive());
	TestTrue(TEXT("Größe wieder wie vorher"), Duck->GetBodyVisualScale().Equals(Base, 0.001));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLADuckDeathShrinkTest, "LastArrow.Duck.DeathShrinksBeforeHiding",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLADuckDeathShrinkTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, LATest::MakeDuckType(), Lane, FVector(0, 0, 100));
	const FVector Base = Duck->GetBodyVisualScale();

	Duck->GetHealthComponent()->ApplyDamage(9999.f, nullptr, nullptr);
	TestTrue(TEXT("direkt nach dem Tod noch sichtbar"), Duck->IsBodyVisible());
	W.Tick(0.15f);
	if (Duck->UsesRig())
	{
		// Skelett-Kobold: erst fällt er um und liegt kurz, dann schrumpft er
		TestTrue(TEXT("liegt noch in voller Größe"), FMath::IsNearlyEqual(float(Duck->GetBodyVisualScale().Z), float(Base.Z), 0.001f));
		W.Tick(1.45f);   // Umfallen (0,55 s) plus Liegen (1 s) vorbei
	}
	TestTrue(TEXT("beim Schrumpfen kleiner"), Duck->GetBodyVisualScale().Z < Base.Z);
	TestTrue(TEXT("dabei noch sichtbar"), Duck->IsBodyVisible());
	W.Tick(0.6f);
	TestFalse(TEXT("danach unsichtbar"), Duck->IsBodyVisible());
	return true;
}

#endif
