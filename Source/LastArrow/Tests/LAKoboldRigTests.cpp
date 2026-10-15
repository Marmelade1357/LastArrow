#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Enemies/LAKoboldRigMath.h"

using namespace LAKoboldRig;

namespace
{
	/** Richtung des rechten Oberarms (in der T-Pose zeigt er nach -Y) im Elternraum. */
	FVector RightArmDirection(const FPose& Pose) { return Pose[EBone::UpperArmR].RotateVector(FVector(0.0, -1.0, 0.0)); }
	FVector LeftArmDirection(const FPose& Pose) { return Pose[EBone::UpperArmL].RotateVector(FVector(0.0, 1.0, 0.0)); }
	/** Richtung eines hängenden Beins (zeigt nach unten). */
	FVector LegDirection(const FPose& Pose, EBone Bone) { return Pose[Bone].RotateVector(FVector(0.0, 0.0, -1.0)); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLARigBoneNamesTest, "LastArrow.KoboldRig.BoneNamesAreUnique",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLARigBoneNamesTest::RunTest(const FString& Parameters)
{
	TSet<FString> Seen;
	for (int32 Index = 0; Index < BoneCount; ++Index)
	{
		const FString Name = BoneName(EBone(Index));
		TestFalse(TEXT("Name nicht leer"), Name.IsEmpty());
		TestFalse(*FString::Printf(TEXT("%s doppelt"), *Name), Seen.Contains(Name));
		Seen.Add(Name);
	}
	TestEqual(TEXT("26 Knochen wie im Skelett"), BoneCount, 26);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLARigWalkTest, "LastArrow.KoboldRig.WalkIsACleanLoopWithAlternatingLegs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLARigWalkTest::RunTest(const FString& Parameters)
{
	// Schleife: Anfang und Ende des Doppelschritts sind dieselbe Haltung
	const FPose Start = Walk(0.f, 1.f);
	const FPose End = Walk(1.f, 1.f);
	for (const EBone Bone : { EBone::ThighL, EBone::ThighR, EBone::CalfL, EBone::UpperArmL, EBone::UpperArmR, EBone::Spine, EBone::Pelvis, EBone::SkirtF })
	{
		TestTrue(*FString::Printf(TEXT("Schleife schließt: %s"), BoneName(Bone)), Start[Bone].Equals(End[Bone], 0.01f));
	}
	TestTrue(TEXT("Becken springt nicht"), FMath::IsNearlyEqual(Start.PelvisOffset.Z, End.PelvisOffset.Z, 0.05f));

	// Beine gegengleich
	const FPose Quarter = Walk(0.25f, 1.f);
	TestTrue(TEXT("linkes Bein vorn"), LegDirection(Quarter, EBone::ThighL).X > 0.4);
	TestTrue(TEXT("rechtes Bein hinten"), LegDirection(Quarter, EBone::ThighR).X < -0.4);
	const FPose ThreeQuarter = Walk(0.75f, 1.f);
	TestTrue(TEXT("danach vertauscht"), LegDirection(ThreeQuarter, EBone::ThighL).X < -0.4 && LegDirection(ThreeQuarter, EBone::ThighR).X > 0.4);

	// Arme gegengleich zu den Beinen: Ist das linke Bein vorn, ist der linke Arm weiter hinten als eine Phase später
	TestTrue(TEXT("linker Arm schwingt gegen das linke Bein"), LeftArmDirection(Quarter).X < LeftArmDirection(ThreeQuarter).X);

	// Hüpfen: Becken geht bei jedem Schritt hoch
	float Lowest = 1000.f;
	float Highest = -1000.f;
	for (float Phase = 0.f; Phase <= 1.f; Phase += 0.05f)
	{
		const float Z = Walk(Phase, 1.f).PelvisOffset.Z;
		Lowest = FMath::Min(Lowest, Z);
		Highest = FMath::Max(Highest, Z);
	}
	TestTrue(TEXT("Hüpfer von etwa 3 cm"), Highest - Lowest > 2.5f && Highest - Lowest < 4.f);

	// Tempo: halber Ausschlag bei halbem Tempo, Rennen weiter als Gehen
	const float Half = LegDirection(Walk(0.25f, 0.5f), EBone::ThighL).X;
	const float Full = LegDirection(Walk(0.25f, 1.f), EBone::ThighL).X;
	const float Rush = LegDirection(Walk(0.25f, 1.f, true), EBone::ThighL).X;
	TestTrue(TEXT("halbes Tempo, kleiner Schritt"), Half < Full * 0.8f);
	TestTrue(TEXT("Rennen holt weiter aus"), Rush > Full);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLARigAttackTest, "LastArrow.KoboldRig.AttackRaisesTheClubThenStrikes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLARigAttackTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Stehen: Keulenarm hängt"), RightArmDirection(Idle(0.f)).Z < -0.7);

	// Ausholen: der Keulenarm geht hoch über den Kopf
	const FVector Windup = RightArmDirection(Attack(0.7f));
	TestTrue(TEXT("Ausholen: Arm zeigt nach oben"), Windup.Z > 0.6);
	// Hieb: nach vorn und unten
	const FVector Strike = RightArmDirection(Attack(0.97f));
	TestTrue(TEXT("Hieb: Arm zeigt nach vorn"), Strike.X > 0.2);
	TestTrue(TEXT("Hieb: Arm zeigt nach unten"), Strike.Z < -0.5);

	// Körper: zurückgelehnt beim Ausholen, vorgebeugt beim Hieb
	const FVector SpineWindup = Attack(0.7f)[EBone::Spine].RotateVector(FVector::UpVector);
	const FVector SpineStrike = Attack(0.97f)[EBone::Spine].RotateVector(FVector::UpVector);
	TestTrue(TEXT("zurückgelehnt beim Ausholen"), SpineWindup.X < SpineStrike.X - 0.3);

	// Der Hieb ist schneller als das Ausholen
	auto ArmZ = [](float Phase) { return RightArmDirection(Attack(Phase)).Z; };
	const float WindupSpeed = FMath::Abs(ArmZ(0.5f) - ArmZ(0.4f));
	const float StrikeSpeed = FMath::Abs(ArmZ(0.82f) - ArmZ(0.72f));
	TestTrue(TEXT("Hieb schneller als Ausholen"), StrikeSpeed > WindupSpeed * 1.5f);

	TestEqual(TEXT("gleiche Achse wie die alte Angriffsanimation: Ausholen"), AttackAxis(0.7f), 1.f, 0.001f);
	TestEqual(TEXT("gleiche Achse: Hieb"), AttackAxis(0.95f), -1.f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLARigLimitsTest, "LastArrow.KoboldRig.PosesStayWithinLimits",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLARigLimitsTest::RunTest(const FString& Parameters)
{
	float MaxAngle = 0.f;
	bool bNormalized = true;
	auto Scan = [&](const FPose& Pose)
	{
		for (int32 Index = 0; Index < BoneCount; ++Index)
		{
			MaxAngle = FMath::Max(MaxAngle, Pose.Rot[Index].GetAngle());
			bNormalized &= FMath::IsNearlyEqual(Pose.Rot[Index].Size(), 1.0, 0.001);
		}
	};
	for (float T = 0.f; T <= 1.f; T += 0.02f)
	{
		Scan(Walk(T, 1.f));
		Scan(Walk(T, 1.f, true));
		Scan(Attack(T));
		Scan(Loot(T * 2.f));
		Scan(Idle(T * 10.f));
		Scan(Add(Walk(T, 1.f), HitReact(T * 0.4f, 1.5f, true)));
	}
	TestTrue(TEXT("alle Drehungen normiert"), bNormalized);
	TestTrue(TEXT("keine Drehung über 175 Grad"), MaxAngle < FMath::DegreesToRadians(175.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLARigBlendTest, "LastArrow.KoboldRig.BlendAndAdditiveHitReact",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLARigBlendTest::RunTest(const FString& Parameters)
{
	const FPose A = Walk(0.25f, 1.f);
	const FPose B = Attack(0.7f);
	TestTrue(TEXT("Mischung 0 = A"), Blend(A, B, 0.f)[EBone::ThighL].Equals(A[EBone::ThighL], 0.001f));
	TestTrue(TEXT("Mischung 1 = B"), Blend(A, B, 1.f)[EBone::UpperArmR].Equals(B[EBone::UpperArmR], 0.001f));
	const FQuat Mid = Blend(A, B, 0.5f)[EBone::UpperArmR];
	TestTrue(TEXT("Mischung liegt dazwischen"), Mid.AngularDistance(A[EBone::UpperArmR]) < A[EBone::UpperArmR].AngularDistance(B[EBone::UpperArmR]));

	const FPose Hit = HitReact(0.02f, 1.f, true);
	TestTrue(TEXT("Treffer nickt den Kopf zurück"), Hit[EBone::Head].RotateVector(FVector::UpVector).X < -0.3);
	const FPose Both = Add(A, Hit);
	TestTrue(TEXT("additiv: Basis bleibt erhalten"), Both[EBone::ThighL].AngularDistance(A[EBone::ThighL]) < 0.05f);
	TestTrue(TEXT("vorbei nach 0,4 s"), HitReact(0.41f, 1.f, true)[EBone::Head].Equals(FQuat::Identity, 0.0001f));
	TestTrue(TEXT("Kopftreffer stärker als Körpertreffer"), HitReact(0.02f, 1.f, true)[EBone::Head].GetAngle() > HitReact(0.02f, 1.f, false)[EBone::Head].GetAngle() * 1.8f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLARigDeathTest, "LastArrow.KoboldRig.DeathTopplesBackwardsAndLiesDown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLARigDeathTest::RunTest(const FString& Parameters)
{
	// Der Körper kippt nach hinten, bleibt dann liegen
	auto Up = [](float Age) { return Death(Age)[EBone::Pelvis].RotateVector(FVector::UpVector); };
	TestTrue(TEXT("am Anfang aufrecht"), Up(0.f).Z > 0.99);
	TestTrue(TEXT("beim Fallen nach hinten geneigt"), Up(0.25f).X < -0.3);
	TestTrue(TEXT("am Ende liegend (Oberkörper waagerecht)"), FMath::Abs(Up(DeathFallTime + 0.4f).Z) < 0.12 && Up(DeathFallTime + 0.4f).X < -0.95);
	TestTrue(TEXT("Becken sinkt auf den Boden"), Death(DeathFallTime + 0.4f).PelvisOffset.Z < -30.f);
	TestTrue(TEXT("Arme spreizen sich"), RightArmDirection(Death(DeathFallTime + 0.4f)).Z > RightArmDirection(Death(0.f)).Z + 0.5);

	// Drehung bleibt unter dem Grenzwert, auch beim Nachfedern
	float MaxAngle = 0.f;
	for (float Age = 0.f; Age < 2.f; Age += 0.02f)
	{
		for (int32 Index = 0; Index < BoneCount; ++Index)
		{
			MaxAngle = FMath::Max(MaxAngle, Death(Age).Rot[Index].GetAngle());
		}
	}
	TestTrue(TEXT("keine Drehung über 175 Grad"), MaxAngle < FMath::DegreesToRadians(175.f));
	return true;
}

#endif
