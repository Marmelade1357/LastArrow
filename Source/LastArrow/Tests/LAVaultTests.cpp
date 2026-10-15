#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/LATestWorld.h"
#include "Castle/LATreasureVault.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAVaultStealClampedTest, "LastArrow.Vault.StealIsClampedToStock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAVaultStealClampedTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	TestEqual(TEXT("Startgold"), Vault->GetGold(), 1000);
	TestEqual(TEXT("normaler Diebstahl"), Vault->StealGold(25), 25);
	TestEqual(TEXT("Bestand danach"), Vault->GetGold(), 975);
	TestEqual(TEXT("Diebstahl über Bestand"), Vault->StealGold(5000), 975);
	TestTrue(TEXT("leer"), Vault->IsEmpty());
	TestEqual(TEXT("aus leerer Kammer"), Vault->StealGold(10), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAVaultAddGoldTest, "LastArrow.Vault.AddGoldAlsoRefillsAnEmptyPurse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAVaultAddGoldTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	Vault->StealGold(100);
	Vault->AddGold(40);
	TestEqual(TEXT("zurückgebracht"), Vault->GetGold(), 940);
	Vault->StealGold(5000);
	Vault->AddGold(40);
	TestEqual(TEXT("leerer Beutel füllt sich wieder (das Herz ist das Leben)"), Vault->GetGold(), 40);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAVaultEmptiedStateTest, "LastArrow.Vault.EmptyAfterLastGold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAVaultEmptiedStateTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	Vault->StealGold(999);
	TestFalse(TEXT("1 Gold übrig"), Vault->IsEmpty());
	Vault->StealGold(1);
	TestTrue(TEXT("jetzt leer"), Vault->IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAVaultHeartTest, "LastArrow.Vault.HeartHasItsOwnHealthAndEndsTheRun",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAVaultHeartTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	const float Max = Vault->GetMaxHeart();
	TestEqual(TEXT("Herz voll"), Vault->GetHeart(), Max);

	// Gold ist Währung: leerer Beutel ändert am Herz nichts
	Vault->StealGold(100000);
	TestEqual(TEXT("Herz unberührt"), Vault->GetHeart(), Max);
	TestFalse(TEXT("kein Run-Ende durch leeren Beutel"), Vault->IsHeartDestroyed());

	TestEqual(TEXT("Schaden"), Vault->DamageHeart(30.f), 30.f);
	TestEqual(TEXT("Rest"), Vault->GetHeart(), Max - 30.f);
	TestEqual(TEXT("Heilung nur bis zum Maximum"), Vault->HealHeart(1000.f), 30.f);
	TestEqual(TEXT("wieder voll"), Vault->GetHeart(), Max);

	// Mehr Maximum füllt den Zuwachs auf
	Vault->SetMaxHeart(Max + 40.f, true);
	TestEqual(TEXT("neues Maximum"), Vault->GetMaxHeart(), Max + 40.f);
	TestEqual(TEXT("Zuwachs gefüllt"), Vault->GetHeart(), Max + 40.f);
	Vault->DamageHeart(10.f);
	Vault->SetMaxHeart(Max + 80.f, false);
	TestEqual(TEXT("ohne Heilung des Zuwachses"), Vault->GetHeart(), Max + 30.f);

	// Zerstören beendet den Run, danach geht nichts mehr
	TestFalse(TEXT("noch nicht zerstört"), Vault->IsHeartDestroyed());
	Vault->DamageHeart(100000.f);
	TestTrue(TEXT("Herz zerstört"), Vault->IsHeartDestroyed());
	TestEqual(TEXT("keine Heilung für ein totes Herz"), Vault->HealHeart(50.f), 0.f);
	return true;
}

#endif
