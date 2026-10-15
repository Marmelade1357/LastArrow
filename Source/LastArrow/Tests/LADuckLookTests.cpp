#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/LADuckTestUtils.h"
#include "Combat/LAHealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Enemies/LADuckAnimMath.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAWalkCycleTest, "LastArrow.DuckLook.WalkCycleOnlyWhenMoving",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAWalkCycleTest::RunTest(const FString& Parameters)
{
	const LADuckAnim::FPose Still = LADuckAnim::Walk(0.37f, 0.f);
	TestEqual(TEXT("Stillstand: kein Kippen"), Still.BodyRoll, 0.f);
	TestEqual(TEXT("Stillstand: kein Wippen"), Still.BodyBobZ, 0.f);
	TestEqual(TEXT("Stillstand: Beine ruhig"), Still.LegSwing, 0.f);
	TestEqual(TEXT("Stillstand: Arme eng"), Still.WingRoll, 0.f);
	TestEqual(TEXT("Stillstand: Arme ruhig"), Still.ArmSwing, 0.f);
	TestEqual(TEXT("Stillstand: Kopf gerade"), Still.HeadRoll, 0.f);
	TestEqual(TEXT("Stillstand: aufrecht"), Still.BodyPitch, 0.f);

	float MaxRoll = 0.f;
	float MinBob = 1000.f;
	float MaxBob = 0.f;
	float MaxLeg = 0.f;
	float MinLeg = 0.f;
	float MaxArm = 0.f;
	float MaxHeadRoll = 0.f;
	float MaxLean = 0.f;
	bool bArmsOppositeLegs = true;
	bool bHeadCountersBody = true;
	for (int32 Step = 0; Step < 200; ++Step)
	{
		const LADuckAnim::FPose Moving = LADuckAnim::Walk(Step * 0.01f, 1.f);
		MaxRoll = FMath::Max(MaxRoll, FMath::Abs(Moving.BodyRoll));
		MinBob = FMath::Min(MinBob, Moving.BodyBobZ);
		MaxBob = FMath::Max(MaxBob, Moving.BodyBobZ);
		MaxLeg = FMath::Max(MaxLeg, Moving.LegSwing);
		MinLeg = FMath::Min(MinLeg, Moving.LegSwing);
		MaxArm = FMath::Max(MaxArm, FMath::Abs(Moving.ArmSwing));
		MaxHeadRoll = FMath::Max(MaxHeadRoll, FMath::Abs(Moving.HeadRoll));
		MaxLean = FMath::Max(MaxLean, -Moving.BodyPitch);
		bArmsOppositeLegs &= Moving.ArmSwing * Moving.LegSwing <= 0.001f;
		bHeadCountersBody &= Moving.HeadRoll * Moving.BodyRoll <= 0.001f;
	}
	TestTrue(TEXT("Laufen: kippt deutlich"), MaxRoll > 4.f && MaxRoll <= 6.01f);
	TestTrue(TEXT("Laufen: hüpft bei jedem Schritt nur nach oben"), MinBob >= 0.f && MaxBob > 5.f && MaxBob <= 7.01f);
	TestTrue(TEXT("Laufen: Beine schwingen vor und zurück"), MaxLeg > 35.f && MinLeg < -35.f);
	TestTrue(TEXT("Laufen: Arme schwingen kräftig"), MaxArm > 25.f);
	TestTrue(TEXT("Laufen: Arme gegengleich zu den Beinen"), bArmsOppositeLegs);
	TestTrue(TEXT("Laufen: Kopf kippt gegen den Körper"), MaxHeadRoll > 5.f && bHeadCountersBody);
	TestTrue(TEXT("Laufen: schleicht vorgebeugt"), MaxLean >= 4.f);

	const LADuckAnim::FPose Slow = LADuckAnim::Walk(0.1f, 0.25f);
	const LADuckAnim::FPose Fast = LADuckAnim::Walk(0.1f, 1.f);
	TestTrue(TEXT("langsamer = kleinerer Ausschlag"), FMath::Abs(Slow.LegSwing) < FMath::Abs(Fast.LegSwing));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAAttackCycleTest, "LastArrow.DuckLook.AttackWindsUpThenLunges",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAAttackCycleTest::RunTest(const FString& Parameters)
{
	// Der Schlag landet am Ende der Periode: Anfang und Ende der Schleife müssen nahtlos ineinander übergehen
	const LADuckAnim::FPose Start = LADuckAnim::Attack(0.f);
	const LADuckAnim::FPose End = LADuckAnim::Attack(1.f);
	TestEqual(TEXT("Schleife nahtlos: Körper"), Start.BodyPitch, End.BodyPitch, 0.01f);
	TestEqual(TEXT("Schleife nahtlos: Kopf"), Start.HeadPitch, End.HeadPitch, 0.01f);
	TestEqual(TEXT("Schleife nahtlos: Vorschub"), Start.BodyLungeX, End.BodyLungeX, 0.01f);

	const LADuckAnim::FPose Windup = LADuckAnim::Attack(0.7f);
	TestTrue(TEXT("Ausholen: lehnt zurück"), Windup.BodyPitch > 8.f);
	TestTrue(TEXT("Ausholen: Kopf hebt sich"), Windup.HeadPitch > 15.f);
	TestTrue(TEXT("Ausholen: Flügel gespreizt"), Windup.WingRoll > 30.f);

	const LADuckAnim::FPose Strike = LADuckAnim::Attack(0.97f);
	TestTrue(TEXT("Schlag: Körper schiebt nach vorn"), Strike.BodyLungeX > 15.f);
	TestTrue(TEXT("Schlag: Kopf pickt nach unten"), Strike.HeadPitch < -30.f);
	TestTrue(TEXT("Schlag: Körper kippt nach vorn"), Strike.BodyPitch < -10.f);
	TestTrue(TEXT("vorn weiter als beim Ausholen"), Strike.BodyLungeX > Windup.BodyLungeX);

	// Der Stoß ist schneller als das Ausholen
	const float WindupSpeed = FMath::Abs(LADuckAnim::Attack(0.5f).HeadPitch - LADuckAnim::Attack(0.4f).HeadPitch);
	const float StrikeSpeed = FMath::Abs(LADuckAnim::Attack(0.82f).HeadPitch - LADuckAnim::Attack(0.72f).HeadPitch);
	TestTrue(TEXT("Stoß schneller als Ausholen"), StrikeSpeed > WindupSpeed * 1.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLADuckLookFromTypeTest, "LastArrow.DuckLook.TypeSetsTintAndScale",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLADuckLookFromTypeTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);

	ULADuckTypeData* Plain = LATest::MakeDuckType();
	ULADuckTypeData* Tank = LATest::MakeDuckType();
	Tank->BodyScale = 1.5f;
	Tank->BodyTint = FLinearColor(0.45f, 0.28f, 0.12f);

	ALADuckBase* PlainDuck = LATest::SpawnIdleDuck(W, Plain, Lane, FVector(0, 0, 100));
	ALADuckBase* TankDuck = LATest::SpawnIdleDuck(W, Tank, Lane, FVector(0, 300, 100));

	TestEqual(TEXT("Standard-Größe"), PlainDuck->GetBodyScale(), 1.f);
	TestEqual(TEXT("Tank-Größe"), TankDuck->GetBodyScale(), 1.5f);
	TestTrue(TEXT("Tank-Farbe"), TankDuck->GetBodyTint().Equals(Tank->BodyTint, 0.001f));
	TestFalse(TEXT("Farben unterscheiden sich"), TankDuck->GetBodyTint().Equals(PlainDuck->GetBodyTint(), 0.01f));
	TestEqual(TEXT("Mesh wächst mit"), TankDuck->GetBodyVisualScale().X / PlainDuck->GetBodyVisualScale().X, 1.5, 0.001);
	TestEqual(TEXT("Mesh wächst in der Höhe mit"), TankDuck->GetBodyVisualScale().Z / PlainDuck->GetBodyVisualScale().Z, 1.5, 0.001);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLADuckHitboxTest, "LastArrow.DuckLook.HitboxFollowsSize",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLADuckHitboxTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);

	ULADuckTypeData* Plain = LATest::MakeDuckType();
	ULADuckTypeData* Tank = LATest::MakeDuckType();
	Tank->BodyScale = 1.5f;
	ULADuckTypeData* Speed = LATest::MakeDuckType();
	Speed->BodyScale = 0.8f;

	ALADuckBase* Ducks[] = {
		LATest::SpawnIdleDuck(W, Plain, Lane, FVector(0, 0, 300)),
		LATest::SpawnIdleDuck(W, Tank, Lane, FVector(0, 400, 300)),
		LATest::SpawnIdleDuck(W, Speed, Lane, FVector(0, -400, 300)),
	};
	const float Scales[] = { 1.f, 1.5f, 0.8f };

	for (int32 Index = 0; Index < 3; ++Index)
	{
		ALADuckBase* Duck = Ducks[Index];
		const float Scale = Scales[Index];
		const UCapsuleComponent* Capsule = Duck->GetCapsuleComponent();
		const float FeetZ = Duck->GetActorLocation().Z - Capsule->GetScaledCapsuleHalfHeight();

		// Kapsel und Kopfzone wachsen mit der Art; der Kopf sitzt immer in derselben Höhe (im Modellmaß) über den Füßen
		TestEqual(TEXT("Kapselhöhe wächst mit"), Capsule->GetScaledCapsuleHalfHeight(), 80.f * Scale, 0.01f);
		TestEqual(TEXT("Kapselbreite wächst mit"), Capsule->GetScaledCapsuleRadius(), FMath::Min(46.f * Scale, 58.f), 0.01f);   // sehr große Arten bleiben schmaler (passen durch Tore)
		TestEqual(TEXT("Kopfhöhe im Modellmaß"), (Duck->GetHeadWorldLocation().Z - FeetZ) / Scale, double(Duck->GetHeadCenterModelHeight()), 0.5);

		// Ein waagerechter Strahl durch die Kopfmitte trifft; einer auf Standard-Kopfhöhe trifft nur bei
		// der Standardgröße (großer und kleiner Kopf liegen höher bzw. tiefer)
		const FVector Center = Duck->GetHeadWorldLocation();
		TestTrue(TEXT("Strahl durch die Kopfmitte trifft"),
			Duck->IsWeakSpotHit(Center + FVector(-300, 0, 0), Center + FVector(300, 0, 0)));
		const FVector Standard(Center.X, Center.Y, FeetZ + 136.f);
		const bool bStandardHeightHits = Duck->IsWeakSpotHit(Standard + FVector(-300, 0, 0), Standard + FVector(300, 0, 0));
		TestEqual(TEXT("Strahl auf Standard-Kopfhöhe trifft nur bei der Standardgröße"), bStandardHeightHits, Scale == 1.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLADuckAttackStateTest, "LastArrow.DuckLook.AttackFlagAndPhase",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLADuckAttackStateTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ULADuckTypeData* Type = LATest::MakeDuckType();
	Type->AttackInterval = 2.f;
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, Type, Lane, FVector(0, 0, 100));

	TestFalse(TEXT("zuerst friedlich"), Duck->IsAttacking());
	Duck->SetAttacking(true);
	TestTrue(TEXT("greift an"), Duck->IsAttacking());
	TestEqual(TEXT("Phase startet bei 0"), Duck->GetAttackPhase(), 0.f, 0.001f);
	W.Tick(0.5f);
	TestEqual(TEXT("Phase = Zeit / Intervall"), Duck->GetAttackPhase(), 0.25f, 0.03f);
	W.Tick(1.5f);
	TestTrue(TEXT("Phase läuft über, nicht über 1"), Duck->GetAttackPhase() >= 0.f && Duck->GetAttackPhase() <= 1.f);

	Duck->SetAttacking(false);
	TestFalse(TEXT("Angriff beendet"), Duck->IsAttacking());
	TestEqual(TEXT("Phase zurückgesetzt"), Duck->GetAttackPhase(), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLALootCycleTest, "LastArrow.DuckLook.LootPecksRepeatedly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLALootCycleTest::RunTest(const FString& Parameters)
{
	float LowestHead = 1000.f;
	float HighestHead = -1000.f;
	for (int32 Step = 0; Step < 100; ++Step)
	{
		const LADuckAnim::FPose Pose = LADuckAnim::Loot(Step * 0.01f);
		LowestHead = FMath::Min(LowestHead, Pose.HeadPitch);
		HighestHead = FMath::Max(HighestHead, Pose.HeadPitch);
		TestTrue(TEXT("beim Plündern ist der Kopf immer gesenkt"), Pose.HeadPitch <= -15.f);
		TestTrue(TEXT("Körper beugt sich über die Truhe"), Pose.BodyPitch < 0.f);
	}
	TestTrue(TEXT("pickt tief"), LowestHead < -55.f);
	TestTrue(TEXT("und hebt den Kopf zwischen den Hieben"), HighestHead - LowestHead > 30.f);

	// 3 Hiebe pro Sekunde: nach einer Drittelsekunde wiederholt sich die Haltung
	const LADuckAnim::FPose A = LADuckAnim::Loot(0.1f);
	const LADuckAnim::FPose B = LADuckAnim::Loot(0.1f + 1.f / 3.f);
	TestEqual(TEXT("Takt: Kopf"), A.HeadPitch, B.HeadPitch, 0.05f);
	TestEqual(TEXT("Takt: Körper"), A.BodyPitch, B.BodyPitch, 0.05f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLADuckLootStateTest, "LastArrow.DuckLook.LootFlagAndDeath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLADuckLootStateTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, LATest::MakeDuckType(), Lane, FVector(0, 0, 100));

	TestFalse(TEXT("zuerst friedlich"), Duck->IsLooting());
	Duck->SetLooting(true);
	TestTrue(TEXT("plündert"), Duck->IsLooting());
	Duck->SetLooting(false);
	TestFalse(TEXT("fertig"), Duck->IsLooting());

	Duck->SetLooting(true);
	Duck->GetHealthComponent()->ApplyDamage(9999.f, nullptr, nullptr);
	TestFalse(TEXT("tot plündert nicht mehr"), Duck->IsLooting());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLADuckPassThroughTest, "LastArrow.DuckLook.DucksDoNotBlockEachOther",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLADuckPassThroughTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, LATest::MakeDuckType(), Lane, FVector(0, 0, 100));
	const UCapsuleComponent* Capsule = Duck->GetCapsuleComponent();

	// Enten laufen durcheinander: Eine Ente mit Beute darf nicht von neu hereinkommenden blockiert werden
	TestTrue(TEXT("Enten blockieren sich nicht"), Capsule->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block);
	// Mauern und Boden blockieren weiter, Pfeile überlappen weiter
	TestTrue(TEXT("Welt blockiert"), Capsule->GetCollisionResponseToChannel(ECC_WorldStatic) == ECR_Block);
	TestTrue(TEXT("Pfeile überlappen"), Capsule->GetCollisionResponseToChannel(ECC_GameTraceChannel1) == ECR_Overlap);
	return true;
}

#endif
