#include "Enemies/LAKoboldClips.h"

namespace LAKoboldClips
{
#include "Enemies/LAKoboldClips.inl"

	static_assert(UE_ARRAY_COUNT(Clips) == int32(EClip::Count), "LAKoboldClips.inl und EClip passen nicht zusammen");

	const FClipData& Get(EClip Clip)
	{
		return Clips[FMath::Clamp(int32(Clip), 0, int32(EClip::Count) - 1)];
	}

	bool IsDriven(LAKoboldRig::EBone Bone)
	{
		using LAKoboldRig::EBone;
		switch (Bone)
		{
		case EBone::Pelvis: case EBone::Spine: case EBone::Chest: case EBone::Neck: case EBone::Head:
		case EBone::ClavL: case EBone::UpperArmL: case EBone::LowerArmL: case EBone::HandL:
		case EBone::ClavR: case EBone::UpperArmR: case EBone::LowerArmR: case EBone::HandR:
		case EBone::ThighL: case EBone::CalfL: case EBone::FootL: case EBone::ThighR: case EBone::CalfR: case EBone::FootR:
			return true;
		default:
			return false;
		}
	}

	void Apply(LAKoboldRig::FPose& Pose, EClip Clip, float Time, float Weight)
	{
		using namespace LAKoboldRig;
		const FClipData& Data = Get(Clip);
		if (Weight <= 0.f || Data.Frames < 2)
		{
			return;
		}
		float T = Time;
		if (Data.bLoop)
		{
			T = FMath::Fmod(FMath::Max(T, 0.f), Data.Duration);
		}
		const float FrameF = FMath::Clamp(T / Data.Duration, 0.f, 1.f) * float(Data.Frames - 1);
		const int32 F0 = FMath::Clamp(FMath::FloorToInt(FrameF), 0, Data.Frames - 2);
		const float Alpha = FrameF - float(F0);
		auto Read = [&](int32 Frame, int32 Bone)
		{
			const float* Q = Data.Rot + (Frame * BoneCount + Bone) * 4;
			return FQuat(Q[0], Q[1], Q[2], Q[3]);
		};
		for (int32 Bone = 0; Bone < BoneCount; ++Bone)
		{
			if (!IsDriven(EBone(Bone)))
			{
				continue;
			}
			const FQuat Sample = FQuat::Slerp(Read(F0, Bone), Read(F0 + 1, Bone), Alpha).GetNormalized();
			Pose.Rot[Bone] = FQuat::Slerp(Pose.Rot[Bone], Sample, Weight).GetNormalized();
		}
		const float* P0 = Data.Pelvis + F0 * 3;
		const float* P1 = Data.Pelvis + (F0 + 1) * 3;
		const FVector Offset = FMath::Lerp(FVector(P0[0], P0[1], P0[2]), FVector(P1[0], P1[1], P1[2]), Alpha);
		Pose.PelvisOffset = FMath::Lerp(Pose.PelvisOffset, Offset + FVector(0.f, 0.f, -1.5f), Weight);
	}
}
