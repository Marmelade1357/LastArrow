#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Enemies/LAKoboldClips.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAKoboldClipsTest, "LastArrow.KoboldRig.ClipsFromTheAnimationFile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAKoboldClipsTest::RunTest(const FString& Parameters)
{
	using namespace LAKoboldClips;
	using namespace LAKoboldRig;
	for (int32 Index = 0; Index < int32(EClip::Count); ++Index)
	{
		const FClipData& Data = Get(EClip(Index));
		TestTrue(TEXT("Dauer und Bilder"), Data.Duration > 0.2f && Data.Frames >= 2);
		TestTrue(TEXT("30 Bilder pro Sekunde"), FMath::Abs(float(Data.Frames - 1) / Data.Duration - 30.f) < 3.5f);   // kurze Clips runden auf ganze Bilder
		// Alle Drehungen sind gueltige Einheitsquaternionen
		bool bValid = true;
		for (int32 Frame = 0; Frame < Data.Frames && bValid; ++Frame)
		{
			for (int32 Bone = 0; Bone < BoneCount; ++Bone)
			{
				const float* Q = Data.Rot + (Frame * BoneCount + Bone) * 4;
				const float Size = FMath::Sqrt(Q[0] * Q[0] + Q[1] * Q[1] + Q[2] * Q[2] + Q[3] * Q[3]);
				bValid &= FMath::Abs(Size - 1.f) < 0.01f;
			}
		}
		TestTrue(TEXT("Drehungen normiert"), bValid);
	}

	// Anwenden: nur zugeordnete Knochen aendern sich, Ohren und Rock bleiben, Gewicht 0 aendert nichts
	FPose Base = Idle(0.f);
	FPose Pose = Base;
	Apply(Pose, EClip::SwordAttack, 0.5f);
	TestTrue(TEXT("Ohr bleibt"), Pose[EBone::EarL].Equals(Base[EBone::EarL], 0.0001f));
	TestTrue(TEXT("Rock bleibt"), Pose[EBone::SkirtF].Equals(Base[EBone::SkirtF], 0.0001f));
	TestTrue(TEXT("Arm bewegt sich"), !Pose[EBone::UpperArmR].Equals(Base[EBone::UpperArmR], 0.01f));
	FPose Zero = Base;
	Apply(Zero, EClip::SwordAttack, 0.5f, 0.f);
	TestTrue(TEXT("Gewicht 0: nichts"), Zero[EBone::UpperArmR].Equals(Base[EBone::UpperArmR], 0.0001f));
	// Schleifen laufen zyklisch, einmalige Clips bleiben am Ende stehen
	FPose A = Base;
	FPose B = Base;
	Apply(A, EClip::Sprint, 0.1f);
	Apply(B, EClip::Sprint, 0.1f + Get(EClip::Sprint).Duration);
	TestTrue(TEXT("Sprint ist zyklisch"), A[EBone::ThighL].Equals(B[EBone::ThighL], 0.001f));
	FPose C = Base;
	FPose D = Base;
	Apply(C, EClip::DeathB, Get(EClip::DeathB).Duration);
	Apply(D, EClip::DeathB, Get(EClip::DeathB).Duration + 5.f);
	TestTrue(TEXT("Tod bleibt am Ende liegen"), C[EBone::Pelvis].Equals(D[EBone::Pelvis], 0.0001f));
	return true;
}

#endif
