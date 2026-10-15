#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Player/LACharacterMovementComponent.h"
#include "Player/LAMovementMath.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAMaxSpeedTest, "LastArrow.PlayerMove.MaxSpeedPerState",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAMaxSpeedTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Gehen"), LAMove::ComputeMaxSpeed(650.f, 1.35f, 0.8f, false, false), 650.f);
	TestEqual(TEXT("Sprint"), LAMove::ComputeMaxSpeed(650.f, 1.35f, 0.8f, true, false), 877.5f, 0.01f);
	TestEqual(TEXT("Spannen"), LAMove::ComputeMaxSpeed(650.f, 1.35f, 0.8f, false, true), 520.f, 0.01f);
	// Review Focus 3: Spannen schlägt Sprinten
	TestEqual(TEXT("Spannen im Sprint"), LAMove::ComputeMaxSpeed(650.f, 1.35f, 0.8f, true, true), 520.f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAHopCapTest, "LastArrow.PlayerMove.HopSpeedIsCappedHorizontally",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAHopCapTest::RunTest(const FString& Parameters)
{
	// Review Focus 2
	const FVector Capped = LAMove::ClampHorizontalSpeed(FVector(1000.f, 0.f, -300.f), 700.f);
	TestEqual(TEXT("X gedeckelt"), Capped.X, 700.0, 0.01);
	TestEqual(TEXT("Fallgeschwindigkeit unberührt"), Capped.Z, -300.0);

	const FVector Diagonal = LAMove::ClampHorizontalSpeed(FVector(600.f, 800.f, 0.f), 500.f);
	TestEqual(TEXT("Diagonale: Betrag"), Diagonal.Size2D(), 500.0, 0.01);
	TestEqual(TEXT("Diagonale: Richtung bleibt"), Diagonal.Y / Diagonal.X, 800.0 / 600.0, 0.001);

	const FVector Slow = LAMove::ClampHorizontalSpeed(FVector(100.f, 0.f, 50.f), 700.f);
	TestTrue(TEXT("unter dem Deckel unverändert"), Slow.Equals(FVector(100.f, 0.f, 50.f)));
	TestTrue(TEXT("Stillstand unverändert"), LAMove::ClampHorizontalSpeed(FVector::ZeroVector, 700.f).IsZero());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAWindowTest, "LastArrow.PlayerMove.WindowBounds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAWindowTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("0 s"), LAMove::IsWithinWindow(0.f, 0.1f));
	TestTrue(TEXT("mittendrin"), LAMove::IsWithinWindow(0.05f, 0.1f));
	TestTrue(TEXT("genau am Rand"), LAMove::IsWithinWindow(0.1f, 0.1f));
	TestFalse(TEXT("danach"), LAMove::IsWithinWindow(0.11f, 0.1f));
	TestFalse(TEXT("negativ"), LAMove::IsWithinWindow(-0.01f, 0.1f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAAutoJumpTest, "LastArrow.PlayerMove.ShouldAutoJump",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAAutoJumpTest::RunTest(const FString& Parameters)
{
	// Review Focus 1
	// Signatur: (bOnGround, bPressedJump, bAutoHop, bJumpHeld, Now, PressedAt, BufferTime)
	TestTrue(TEXT("gehalten + gelandet = Hop"), LAMove::ShouldAutoJump(true, false, true, true, 10.0, 1.0, 0.1f));
	TestFalse(TEXT("Taste los: kein Hop im Stand"), LAMove::ShouldAutoJump(true, false, true, false, 10.0, 1.0, 0.1f));
	TestFalse(TEXT("Auto-Hop aus"), LAMove::ShouldAutoJump(true, false, false, true, 10.0, 1.0, 0.1f));
	TestFalse(TEXT("in der Luft"), LAMove::ShouldAutoJump(false, false, true, true, 10.0, 9.99, 0.1f));
	TestFalse(TEXT("Sprung läuft schon"), LAMove::ShouldAutoJump(true, true, true, true, 10.0, 10.0, 0.1f));
	TestTrue(TEXT("Puffer: kurz vor Landung getippt"), LAMove::ShouldAutoJump(true, false, true, false, 10.0, 9.95, 0.1f));
	TestFalse(TEXT("Puffer abgelaufen"), LAMove::ShouldAutoJump(true, false, true, false, 10.0, 9.8, 0.1f));
	TestFalse(TEXT("nie gedrückt"), LAMove::ShouldAutoJump(true, false, true, false, 10.0, -1000.0, 0.1f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLASavedMoveFlagsTest, "LastArrow.PlayerMove.SavedMoveCarriesSprintAndSlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLASavedMoveFlagsTest::RunTest(const FString& Parameters)
{
	FLASavedMove Move;
	TestEqual(TEXT("keine Flags"), static_cast<int32>(Move.GetCompressedFlags() & (FSavedMove_Character::FLAG_Custom_0 | FSavedMove_Character::FLAG_Custom_1)), 0);
	Move.bSavedWantsSprint = true;
	TestTrue(TEXT("Sprint = Custom_0"), (Move.GetCompressedFlags() & FSavedMove_Character::FLAG_Custom_0) != 0);
	TestTrue(TEXT("Sprint setzt nicht Custom_1"), (Move.GetCompressedFlags() & FSavedMove_Character::FLAG_Custom_1) == 0);
	Move.bSavedWantsSlow = true;
	TestTrue(TEXT("Spannen = Custom_1"), (Move.GetCompressedFlags() & FSavedMove_Character::FLAG_Custom_1) != 0);
	Move.Clear();
	TestFalse(TEXT("Clear setzt Sprint zurück"), Move.bSavedWantsSprint);
	TestFalse(TEXT("Clear setzt Spannen zurück"), Move.bSavedWantsSlow);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAMovementComponentTest, "LastArrow.PlayerMove.ComponentDefaultsAndFlags",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAMovementComponentTest::RunTest(const FString& Parameters)
{
	ULACharacterMovementComponent* Move = NewObject<ULACharacterMovementComponent>(GetTransientPackage());
	TestEqual(TEXT("Lauftempo"), Move->MaxWalkSpeed, 650.f);
	TestEqual(TEXT("Beschleunigung"), Move->MaxAcceleration, 4096.f);
	TestEqual(TEXT("Luftkontrolle"), Move->AirControl, 0.6f);
	TestEqual(TEXT("Sprung"), Move->JumpZVelocity, 560.f);
	TestEqual(TEXT("Schwerkraft"), Move->GravityScale, 1.6f);
	Move->MovementMode = MOVE_Walking;   // ein neues Objekt steht auf MOVE_None
	TestEqual(TEXT("Gehen"), Move->GetMaxSpeed(), 650.f);

	Move->SetWantsSprint(true);
	TestEqual(TEXT("Sprint"), Move->GetMaxSpeed(), 877.5f, 0.01f);
	TestEqual(TEXT("Sprint-Tempo"), Move->GetSprintSpeed(), 877.5f, 0.01f);
	Move->SetWantsSlow(true);
	TestEqual(TEXT("Spannen schlägt Sprint"), Move->GetMaxSpeed(), 520.f, 0.01f);

	// Flags vom Server-Replay übernehmen (ohne Charakter, deshalb muss die Komponente sie vor Super lesen)
	Move->UpdateFromCompressedFlags(FSavedMove_Character::FLAG_Custom_0);
	TestTrue(TEXT("Sprint aus Flags"), Move->WantsSprint());
	TestFalse(TEXT("Spannen aus Flags"), Move->WantsSlow());
	Move->UpdateFromCompressedFlags(0);
	TestFalse(TEXT("Sprint zurückgesetzt"), Move->WantsSprint());
	return true;
}

#endif
