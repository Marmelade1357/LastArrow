#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Enemies/LAKoboldRigMath.h"

using namespace LAKoboldRig;

namespace
{
	bool IsFinite(const FPose& Pose)
	{
		for (const FQuat& Q : Pose.Rot)
		{
			if (Q.ContainsNaN() || FMath::Abs(Q.Size() - 1.f) > 0.01f)
			{
				return false;
			}
		}
		return !Pose.PelvisOffset.ContainsNaN();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAKoboldStylesTest, "LastArrow.KoboldRig.StylesDifferAndStayValid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAKoboldStylesTest::RunTest(const FString& Parameters)
{
	const FPose Base = Walk(0.3f, 1.f);
	FStyleContext Context;
	Context.Time = 1.7f;
	Context.Walk = 1.f;
	for (const EStyle Style : { EStyle::Normal, EStyle::Shield, EStyle::Healer, EStyle::Bomber, EStyle::Captain, EStyle::King })
	{
		for (const float Attack : { 0.f, 1.f })
		{
			Context.Attack = Attack;
			for (const float Phase : { 0.f, 0.4f, 0.85f })
			{
				Context.AttackPhase = Phase;
				for (const bool bFuse : { false, true })
				{
					Context.bFusing = bFuse;
					TestTrue(TEXT("Haltung ist gueltig"), IsFinite(ApplyStyle(Base, Style, Context)));
				}
			}
		}
	}
	Context.Attack = 0.f;
	Context.bFusing = false;
	auto Differs = [&](EStyle Style, EBone Bone)
	{
		return !ApplyStyle(Base, Style, Context)[Bone].Equals(Base[Bone], 0.001f);
	};
	TestFalse(TEXT("normale Kobolde bleiben unveraendert"), Differs(EStyle::Normal, EBone::UpperArmL));
	TestTrue(TEXT("Schildtraeger hebt den Schildarm"), Differs(EStyle::Shield, EBone::UpperArmL));
	Context.Walk = 0.f;
	TestTrue(TEXT("Heiler hebt die Haende"), Differs(EStyle::Healer, EBone::UpperArmR));
	Context.Walk = 1.f;
	TestTrue(TEXT("Sprenger reisst die Arme hoch"), Differs(EStyle::Bomber, EBone::UpperArmL));
	TestTrue(TEXT("Koenig traegt den Kopf hoch"), Differs(EStyle::King, EBone::Head));
	Context.bFusing = true;
	TestTrue(TEXT("brennende Lunte: ducken"), ApplyStyle(Base, EStyle::Bomber, Context).PelvisOffset.Z < Base.PelvisOffset.Z - 5.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAKoboldGaitStatusTest, "LastArrow.KoboldRig.GaitStatusAndDeaths",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAKoboldGaitStatusTest::RunTest(const FString& Parameters)
{
	const FPose Base = Walk(0.2f, 1.f);
	// Anlaufen beugt vor, Bremsen lehnt zurueck
	const float Forward = AddGait(Base, 1.f, 0.f, false, 0.f)[EBone::Spine].GetAngle();
	const float Backward = AddGait(Base, -1.f, 0.f, false, 0.f)[EBone::Spine].GetAngle();
	TestTrue(TEXT("Anlauf und Bremsen unterscheiden sich"), !FMath::IsNearlyEqual(Forward, Backward, 0.001f));
	TestTrue(TEXT("beschaeftigt: Gangbild ruht"), AddGait(Base, 1.f, 1.f, true, 1.f)[EBone::Spine].Equals(Base[EBone::Spine], 0.001f));
	TestTrue(TEXT("Beute: Arm greift zum Sack"), !AddGait(Base, 0.f, 0.f, true, 0.f)[EBone::UpperArmL].Equals(Base[EBone::UpperArmL], 0.001f));

	TestTrue(TEXT("gefroren gueltig"), IsFinite(Frozen(0.4f)));
	TestTrue(TEXT("betaeubt gueltig"), IsFinite(Stunned(0.4f)));
	TestTrue(TEXT("betaeubt wankt"), !Stunned(0.0f)[EBone::Head].Equals(Stunned(0.3f)[EBone::Head], 0.001f));

	// Todesarten: gueltig, am Ende liegend und untereinander verschieden
	TArray<FQuat> Pelvis;
	for (const EDeath Kind : { EDeath::Back, EDeath::SideLeft, EDeath::SideRight, EDeath::Forward, EDeath::Burning, EDeath::Frozen })
	{
		for (const float Age : { 0.f, 0.2f, 0.6f, 1.5f })
		{
			TestTrue(TEXT("Todespose gueltig"), IsFinite(Death(Age, Kind)));
		}
		Pelvis.Add(Death(2.f, Kind)[EBone::Pelvis]);
		TestTrue(TEXT("liegt am Boden"), Death(2.f, Kind).PelvisOffset.Z < -30.f);
	}
	TestTrue(TEXT("links und rechts fallen verschieden"), !Pelvis[1].Equals(Pelvis[2], 0.01f));
	TestTrue(TEXT("vorn und hinten fallen verschieden"), !Pelvis[0].Equals(Pelvis[3], 0.01f));
	TestTrue(TEXT("Standard faellt nach hinten"), Death(1.f).Rot[int32(EBone::Pelvis)].Equals(Death(1.f, EDeath::Back).Rot[int32(EBone::Pelvis)], 0.0001f));
	TestTrue(TEXT("brennend: erst Rudern, noch aufrecht"), Death(0.2f, EDeath::Burning).PelvisOffset.Z > -5.f);
	return true;
}

#endif
