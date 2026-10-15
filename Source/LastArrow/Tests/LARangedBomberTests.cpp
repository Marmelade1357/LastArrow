#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Castle/LADefenseStructure.h"
#include "Combat/LAHealthComponent.h"
#include "Enemies/LAEnemyArrow.h"
#include "Enemies/LAKoboldRigMath.h"
#include "Tests/LADuckTestUtils.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAEnemyArrowBallisticsTest, "LastArrow.Enemies.ArrowLandsOnTarget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAEnemyArrowBallisticsTest::RunTest(const FString& Parameters)
{
	const FVector From(900.0, 100.0, 300.0);
	const FVector To(0.0, -40.0, 150.0);
	const float T = ALAEnemyArrow::FlightTimeFor(FVector::Dist(From, To));
	TestTrue(TEXT("Flugzeit begrenzt"), T >= 0.45f && T <= 1.8f);
	const FVector V = ALAEnemyArrow::LaunchVelocity(From, To, T);
	const FVector Landing = From + V * T - FVector(0.0, 0.0, 0.5 * 980.0 * T * T);
	TestTrue(TEXT("landet auf dem Ziel"), Landing.Equals(To, 0.5));
	TestEqual(TEXT("lange Wege: gedeckelt"), ALAEnemyArrow::FlightTimeFor(100000.f), 1.8f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLABomberFuseTest, "LastArrow.Enemies.BomberFusesAndBlastsGate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLABomberFuseTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADefenseStructure* Gate = W.Spawn<ALADefenseStructure>();
	Gate->SetActorLocation(FVector(200.0, 0.0, 0.0));
	const float GateBefore = Gate->GetHealth()->GetHealth();

	ULADuckTypeData* Bomber = LATest::MakeDuckType();
	Bomber->FuseTime = 0.3f;
	Bomber->FuseBlastDamage = 300.f;
	Bomber->DeathExplosionRadius = 500.f;
	Bomber->DeathExplosionStructureDamage = 50.f;
	Bomber->KillGold = 7;
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, Bomber, Lane, FVector(150.0, 0.0, 100.0));

	Duck->StartFuse();
	TestTrue(TEXT("Lunte brennt"), Duck->IsFusing());
	W.Tick(0.1f);
	TestTrue(TEXT("lebt während der Lunte"), Duck->IsAlive());
	TestEqual(TEXT("Tor noch heil"), Gate->GetHealth()->GetHealth(), GateBefore);
	W.Tick(0.4f);
	TestFalse(TEXT("nach der Lunte tot"), Duck->IsAlive());
	TestEqual(TEXT("Tor verliert den Zündungs-Schaden, nicht den kleinen Todes-Schaden"), GateBefore - Gate->GetHealth()->GetHealth(), 300.f, 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAShootPoseTest, "LastArrow.KoboldRig.ShootDrawsAndReleases",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAShootPoseTest::RunTest(const FString& Parameters)
{
	using namespace LAKoboldRig;
	const FPose Start = Shoot(0.f);
	const FPose Drawn = Shoot(0.9f);
	const FPose Released = Shoot(1.f);
	// Bogenarm zeigt beim Zielen nach vorn (+X)
	const FVector Aim = Drawn[EBone::UpperArmL].RotateVector(FVector(0.0, 1.0, 0.0));
	TestTrue(TEXT("Bogenarm zeigt nach vorn"), Aim.X > 0.9);
	// Der Zugarm klappt beim Spannen stärker ein als beim Lösen
	const float Bent = Drawn[EBone::LowerArmR].GetTwistAngle(FVector::ZAxisVector);
	const float Loose = Released[EBone::LowerArmR].GetTwistAngle(FVector::ZAxisVector);
	TestTrue(TEXT("Sehne gespannt ist mehr eingeklappt als losgelassen"), FMath::Abs(Bent) > FMath::Abs(Loose));
	TestFalse(TEXT("Start ist nicht dasselbe wie gespannt"), Start[EBone::UpperArmL].Equals(Drawn[EBone::UpperArmL], 0.05f));
	return true;
}

#endif
