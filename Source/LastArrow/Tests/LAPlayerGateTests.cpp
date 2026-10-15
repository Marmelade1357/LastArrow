#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/LADuckTestUtils.h"
#include "Castle/LADefenseStructure.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "LastArrow.h"
#include "Player/LAPlayerCharacter.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAGatePlayerPassTest, "LastArrow.Gate.PlayerWalksThroughDucksDoNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAGatePlayerPassTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALADefenseStructure* Gate = W.Spawn<ALADefenseStructure>();
	const UBoxComponent* Blocker = Gate->GetBlocker();

	// Der Spieler wäre sonst im Schloss gefangen: Das geschlossene Tor lässt ihn durch, Enten und Pfeile nicht
	TestTrue(TEXT("Spieler geht durch"), Blocker->GetCollisionResponseToChannel(ECC_LA_Player) == ECR_Ignore);
	TestTrue(TEXT("Enten werden aufgehalten"), Blocker->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block);
	TestTrue(TEXT("Pfeile bleiben stecken"), Blocker->GetCollisionResponseToChannel(ECC_LA_Projectile) == ECR_Block);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAPlayerChannelTest, "LastArrow.Gate.PlayerHasOwnChannel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAPlayerChannelTest::RunTest(const FString& Parameters)
{
	const ALAPlayerCharacter* Player = GetDefault<ALAPlayerCharacter>();
	const UCapsuleComponent* PlayerCapsule = Player->GetCapsuleComponent();
	TestTrue(TEXT("Spieler ist ein eigener Objekttyp"), PlayerCapsule->GetCollisionObjectType() == ECC_LA_Player);
	TestTrue(TEXT("Pfeile ignorieren den Spieler weiter"), PlayerCapsule->GetCollisionResponseToChannel(ECC_LA_Projectile) == ECR_Ignore);
	TestTrue(TEXT("Welt blockiert den Spieler"), PlayerCapsule->GetCollisionResponseToChannel(ECC_WorldStatic) == ECR_Block);
	TestTrue(TEXT("Enten blockieren den Spieler nicht"), PlayerCapsule->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block);

	const ALADuckBase* Duck = GetDefault<ALADuckBase>();
	TestTrue(TEXT("Enten blockieren den Spieler nicht (Gegenrichtung)"),
		Duck->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_LA_Player) != ECR_Block);
	return true;
}

#endif
