#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/LADuckTestUtils.h"
#include "Castle/LAGoldPile.h"
#include "Castle/LATreasureVault.h"
#include "Combat/LAHealthComponent.h"
#include "Enemies/LAEnemyRegistry.h"
#include "EngineUtils.h"

namespace
{
	int32 CountPiles(UWorld* World, int32* OutAmount = nullptr)
	{
		int32 Count = 0;
		for (TActorIterator<ALAGoldPile> It(World); It; ++It)
		{
			if (IsValid(*It))
			{
				++Count;
				if (OutAmount)
				{
					*OutAmount = It->GetAmount();
				}
			}
		}
		return Count;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAGoldPileReturnTest, "LastArrow.GoldPile.ReturnsGoldToVault",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAGoldPileReturnTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	Vault->StealGold(100);
	ALAGoldPile* Pile = W.Spawn<ALAGoldPile>(FVector(600, 0, 100));
	Pile->InitPile(100, Vault);
	const TWeakObjectPtr<ALAGoldPile> WeakPile = Pile;

	W.Tick(0.5f);
	TestTrue(TEXT("wartet erst"), Pile->GetActorLocation().Equals(FVector(600, 0, 100), 1.f));
	TestEqual(TEXT("noch nicht zurück"), Vault->GetGold(), 900);

	W.Tick(2.5f);
	TestEqual(TEXT("Gold zurück"), Vault->GetGold(), 1000);
	TestFalse(TEXT("Pile verschwunden"), WeakPile.IsValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAGoldPileEmptyVaultTest, "LastArrow.GoldPile.RecoveredLootRefillsAnEmptyPurse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAGoldPileEmptyVaultTest::RunTest(const FString& Parameters)
{
	// Gold ist nur Währung: ein leerer Beutel füllt sich wieder. Ist das Herz zerstört, ist der Run vorbei und nichts ändert sich mehr.
	FLATestWorld W;
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	Vault->StealGold(5000);
	ALAGoldPile* Pile = W.Spawn<ALAGoldPile>(FVector(300, 0, 100));
	Pile->InitPile(50, Vault);
	const TWeakObjectPtr<ALAGoldPile> WeakPile = Pile;
	W.Tick(3.f);
	TestEqual(TEXT("Beute füllt den leeren Beutel"), Vault->GetGold(), 50);
	TestFalse(TEXT("Pile weg"), WeakPile.IsValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLACarrierDropTest, "LastArrow.GoldPile.DeadCarrierDropsOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLACarrierDropTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAGameState* GameState = W.MakeGameState();
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>(FVector(5000, 0, 0));
	GameState->SetVault(Vault);
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, LATest::MakeDuckType(), Lane, FVector(0, 0, 100));
	Duck->SetLoot(25);

	Duck->GetHealthComponent()->ApplyDamage(9999.f, nullptr, nullptr);
	TestTrue(TEXT("stirbt"), Duck->IsDying());
	int32 Amount = 0;
	TestEqual(TEXT("ein Pile"), CountPiles(W.World, &Amount), 1);
	TestEqual(TEXT("mit der Beute"), Amount, 25);
	TestEqual(TEXT("Sack ist leer"), Duck->GetCarriedGold(), 0);
	TestEqual(TEXT("aus der Registry"), W.World->GetSubsystem<ULAEnemyRegistry>()->GetNumDucks(), 0);

	// Review Focus 4: Schaden nach dem Tod erzeugt keinen zweiten Pile
	Duck->GetHealthComponent()->ApplyDamage(9999.f, nullptr, nullptr);
	TestEqual(TEXT("immer noch ein Pile"), CountPiles(W.World), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAEmptyHandedDropTest, "LastArrow.GoldPile.EmptyHandedDropsNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAEmptyHandedDropTest::RunTest(const FString& Parameters)
{
	// Review Focus 3: Ente aus leerer Kammer lässt nichts fallen
	FLATestWorld W;
	ALAGameState* GameState = W.MakeGameState();
	GameState->SetVault(W.Spawn<ALATreasureVault>(FVector(5000, 0, 0)));
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, LATest::MakeDuckType(), Lane, FVector(0, 0, 100));
	Duck->SetLoot(0);
	Duck->GetHealthComponent()->ApplyDamage(9999.f, nullptr, nullptr);
	TestEqual(TEXT("kein Pile"), CountPiles(W.World), 0);
	return true;
}

#endif
