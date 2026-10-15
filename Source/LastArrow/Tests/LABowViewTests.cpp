#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Weapons/LABowViewMath.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLABowNockTest, "LastArrow.BowView.NockAndTips",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLABowNockTest::RunTest(const FString& Parameters)
{
	const FLABowShape Shape;
	TestTrue(TEXT("obere Spitze"), LABowView::TipLocal(Shape, true).Equals(FVector(-8.f, 0.f, 45.f)));
	TestTrue(TEXT("untere Spitze"), LABowView::TipLocal(Shape, false).Equals(FVector(-8.f, 0.f, -45.f)));
	// Review Focus 4
	TestTrue(TEXT("ungespannt: Sehne gerade"), LABowView::NockLocal(Shape, 0.f).Equals(FVector(-8.f, 0.f, 0.f)));
	TestTrue(TEXT("voll gespannt"), LABowView::NockLocal(Shape, 1.f).Equals(FVector(-40.f, 0.f, 0.f)));
	TestTrue(TEXT("über 1 wird begrenzt"), LABowView::NockLocal(Shape, 3.f).Equals(FVector(-40.f, 0.f, 0.f)));
	TestTrue(TEXT("unter 0 wird begrenzt"), LABowView::NockLocal(Shape, -1.f).Equals(FVector(-8.f, 0.f, 0.f)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLABowSegmentTest, "LastArrow.BowView.StringSegments",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLABowSegmentTest::RunTest(const FString& Parameters)
{
	const FLABowShape Shape;
	const FVector Upper = LABowView::TipLocal(Shape, true);

	const LABowView::FSegment Straight = LABowView::MakeSegment(Upper, LABowView::NockLocal(Shape, 0.f));
	TestEqual(TEXT("gerade: Länge"), Straight.Length, 45.f, 0.01f);
	TestTrue(TEXT("gerade: Mitte"), Straight.Mid.Equals(FVector(-8.f, 0.f, 22.5f), 0.01f));

	const FVector Nock = LABowView::NockLocal(Shape, 1.f);
	const LABowView::FSegment Pulled = LABowView::MakeSegment(Upper, Nock);
	TestEqual(TEXT("gespannt: Länge"), Pulled.Length, FMath::Sqrt(45.f * 45.f + 32.f * 32.f), 0.01f);
	// Die Z-Achse des Meshes zeigt von A nach B (Sehnen-Mesh ist ein Zylinder entlang Z)
	const FVector Axis = Pulled.Rotation.RotateVector(FVector::UpVector);
	TestTrue(TEXT("gespannt: Richtung"), Axis.Equals((Nock - Upper).GetSafeNormal(), 0.001f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLABowPullTest, "LastArrow.BowView.PullFollowsChargeAndSnapsBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLABowPullTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("folgt der Spannung"), LABowView::NextPull(0.2f, 0.7f, true, 0.016f, 0.08f), 0.7f);
	TestEqual(TEXT("Loslassen: halb zurück"), LABowView::NextPull(1.f, 0.f, false, 0.04f, 0.08f), 0.5f, 0.001f);
	// Review Focus 4: bleibt nicht im Zwischenwert hängen
	float Pull = 1.f;
	for (int32 Frame = 0; Frame < 10; ++Frame)
	{
		Pull = LABowView::NextPull(Pull, 0.f, false, 0.016f, 0.08f);
	}
	TestEqual(TEXT("nach 160 ms ganz zurück"), Pull, 0.f);
	return true;
}

namespace
{
	FLABowPoseState State(float Raise = 0.f)
	{
		FLABowPoseState Result;
		Result.Raise = Raise;
		return Result;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLABowIdlePoseTest, "LastArrow.BowView.IdleLiesFlatBelowCenter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLABowIdlePoseTest::RunTest(const FString& Parameters)
{
	const FLABowPoseSettings Settings;
	const FTransform Idle = LABowView::ComputePose(Settings, State(0.f));
	TestTrue(TEXT("Ruheposition = Einstellung"), Idle.GetLocation().Equals(Settings.IdleLocation, 0.01));
	TestEqual(TEXT("unten in der Mitte (Y)"), Idle.GetLocation().Y, 0.0, 0.01);
	// Muss im Bild liegen: bei 90 Grad Sichtfeld und 16:9 sieht man in dieser Tiefe bis etwa -0.55 * X nach unten
	TestTrue(TEXT("Ruhe liegt im Bild"), Idle.GetLocation().Z > -0.55 * Idle.GetLocation().X);
	// "horizontal liegend": der Bogen ist um fast 90 Grad gerollt
	TestEqual(TEXT("Ruhe: liegt flach"), Idle.Rotator().Roll, 85.0, 0.1);

	const FTransform Raised = LABowView::ComputePose(Settings, State(1.f));
	TestTrue(TEXT("Gehoben = Spannposition"), Raised.GetLocation().Equals(Settings.DrawLocation, 0.01));
	TestEqual(TEXT("Gehoben: halb vertikal"), Raised.Rotator().Roll, 40.0, 0.1);
	TestTrue(TEXT("Gehoben liegt höher als Ruhe"), Raised.GetLocation().Z > Idle.GetLocation().Z);
	TestTrue(TEXT("Gehoben liegt weiter vorn"), Raised.GetLocation().X > Idle.GetLocation().X);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLABowAimSprintPoseTest, "LastArrow.BowView.AimAndSprintPoses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLABowAimSprintPoseTest::RunTest(const FString& Parameters)
{
	const FLABowPoseSettings Settings;
	FLABowPoseState Aim = State(1.f);
	Aim.Aim = 1.f;
	TestEqual(TEXT("Zielen: Position"), LABowView::ComputePose(Settings, Aim).GetLocation().Y, Settings.AimLocation.Y, 0.01);

	FLABowPoseState Sprint = State(0.f);
	Sprint.Sprint = 1.f;
	TestTrue(TEXT("Sprint ohne Anheben = Sprintposition"),
		LABowView::ComputePose(Settings, Sprint).GetLocation().Equals(Settings.SprintLocation, 0.01));

	// Wer gerade spannt, sprintet nicht: der angehobene Bogen gewinnt gegen die Sprintposition
	FLABowPoseState Both = State(1.f);
	Both.Sprint = 1.f;
	TestTrue(TEXT("Anheben schlägt Sprint"),
		LABowView::ComputePose(Settings, Both).GetLocation().Equals(Settings.DrawLocation, 0.01));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLABowMotionTest, "LastArrow.BowView.BreathTrembleRecoilBobLand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLABowMotionTest::RunTest(const FString& Parameters)
{
	const FLABowPoseSettings Settings;

	FLABowPoseState A = State(0.f);
	A.Time = 0.5f;
	FLABowPoseState B = A;
	B.Time = 1.5f;
	TestFalse(TEXT("Ruhe: atmet"), LABowView::ComputePose(Settings, A).GetLocation().Equals(LABowView::ComputePose(Settings, B).GetLocation(), 0.001));

	FLABowPoseState Calm = State(1.f);
	Calm.Time = 0.3f;
	FLABowPoseState Tense = Calm;
	Tense.Charge = 1.f;
	TestTrue(TEXT("ungespannt: kein Zittern"), LABowView::ComputePose(Settings, Calm).GetLocation().Equals(Settings.DrawLocation, 0.001));
	TestFalse(TEXT("voll gespannt: zittert"), LABowView::ComputePose(Settings, Tense).GetLocation().Equals(Settings.DrawLocation, 0.001));

	FLABowPoseState Kick = State(1.f);
	Kick.Recoil = 1.f;
	const FTransform NoKick = LABowView::ComputePose(Settings, State(1.f));
	const FTransform WithKick = LABowView::ComputePose(Settings, Kick);
	TestTrue(TEXT("Rückschlag: nach hinten"), WithKick.GetLocation().X < NoKick.GetLocation().X);
	TestTrue(TEXT("Rückschlag: nach oben gekippt"), WithKick.Rotator().Pitch > NoKick.Rotator().Pitch);

	// Schwung: beim Anheben kippt der Bogen nach vorn (Nase runter) und dreht sich
	FLABowPoseState Swing = State(0.5f);
	Swing.RaiseVelocity = 4.f;
	const FTransform Still = LABowView::ComputePose(Settings, State(0.5f));
	const FTransform Swinging = LABowView::ComputePose(Settings, Swing);
	TestTrue(TEXT("Schwung: kippt nach vorn"), Swinging.Rotator().Pitch < Still.Rotator().Pitch);
	TestTrue(TEXT("Schwung: schiebt nach vorn"), Swinging.GetLocation().X > Still.GetLocation().X);

	FLABowPoseState Walk = State(0.f);
	Walk.BobPhase = 1.2f;
	Walk.Speed01 = 0.f;
	TestTrue(TEXT("Stillstand: kein Wackeln"), LABowView::ComputePose(Settings, Walk).GetLocation().Equals(LABowView::ComputePose(Settings, State(0.f)).GetLocation(), 0.001));
	Walk.Speed01 = 1.f;
	TestFalse(TEXT("Laufen: wackelt"), LABowView::ComputePose(Settings, Walk).GetLocation().Equals(LABowView::ComputePose(Settings, State(0.f)).GetLocation(), 0.001));

	FLABowPoseState Land = State(0.f);
	Land.LandKick = 1.f;
	TestTrue(TEXT("Landeruck senkt den Bogen"), LABowView::ComputePose(Settings, Land).GetLocation().Z < Settings.IdleLocation.Z);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLABowSpringTest, "LastArrow.BowView.SpringSettlesAndOvershoots",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLABowSpringTest::RunTest(const FString& Parameters)
{
	const FLABowPoseSettings Settings;
	float Value = 0.f;
	float Velocity = 0.f;
	float Peak = 0.f;
	for (int32 Frame = 0; Frame < 120; ++Frame)   // 2 s bei 60 Hz
	{
		LABowView::StepSpring(Value, Velocity, 1.f, Settings.RaiseStiffness, Settings.RaiseDamping, 1.f / 60.f);
		Peak = FMath::Max(Peak, Value);
	}
	TestEqual(TEXT("Anheben erreicht das Ziel"), Value, 1.f, 0.01f);
	TestTrue(TEXT("federt kurz über das Ziel"), Peak > 1.02f);
	TestTrue(TEXT("deutlich übertrieben"), Peak > 1.1f);
	TestTrue(TEXT("aber nicht wild"), Peak < 1.4f);

	// Absenken: sanft, ohne zu pendeln
	float Low = 1.f;
	float LowVelocity = 0.f;
	float Lowest = 1.f;
	for (int32 Frame = 0; Frame < 180; ++Frame)
	{
		LABowView::StepSpring(Low, LowVelocity, 0.f, Settings.LowerStiffness, Settings.LowerDamping, 1.f / 60.f);
		Lowest = FMath::Min(Lowest, Low);
	}
	TestEqual(TEXT("Absenken erreicht das Ziel"), Low, 0.f, 0.01f);
	TestTrue(TEXT("Absenken schwingt kaum unter null"), Lowest > -0.05f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLABowGatedPullTest, "LastArrow.BowView.StringPullWaitsForRaise",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLABowGatedPullTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("unten: Sehne bleibt vorn"), LABowView::GatedPull(1.f, 0.f), 0.f);
	TestEqual(TEXT("noch unterwegs"), LABowView::GatedPull(1.f, 0.55f), 0.f);
	TestEqual(TEXT("oben: Sehne voll"), LABowView::GatedPull(1.f, 1.f), 1.f, 0.001f);
	TestEqual(TEXT("ohne Zug bleibt es null"), LABowView::GatedPull(0.f, 1.f), 0.f);
	const float Mid = LABowView::GatedPull(1.f, 0.75f);
	TestTrue(TEXT("dazwischen weich"), Mid > 0.1f && Mid < 0.9f);
	return true;
}

#endif
