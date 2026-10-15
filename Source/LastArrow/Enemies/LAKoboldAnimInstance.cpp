#include "Enemies/LAKoboldAnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "BoneContainer.h"
#include "Enemies/LAKoboldClips.h"
#include "Misc/CommandLine.h"

namespace
{
	struct FKoboldProxy : public FAnimInstanceProxy
	{
		FKoboldProxy() = default;
		explicit FKoboldProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

		FLAKoboldRigInput Input;
		float WeightWalk = 0.f;
		float WeightAttack = 0.f;
		float WeightLoot = 0.f;
		float WeightFrozen = 0.f;
		float WeightStun = 0.f;

		virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override
		{
			FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
			if (const ULAKoboldAnimInstance* Owner = Cast<ULAKoboldAnimInstance>(InAnimInstance))
			{
				Input = Owner->Input;
			}
			// Gewichte weich nachführen (Angriff und Plündern schneller als das Gehen)
			const float Walk = Input.Speed01 > 0.05f ? 1.f : 0.f;
			WeightWalk = FMath::FInterpConstantTo(WeightWalk, Input.bAttacking || Input.bLooting ? 0.f : Walk, DeltaSeconds, 5.f);
			WeightAttack = FMath::FInterpConstantTo(WeightAttack, Input.bAttacking ? 1.f : 0.f, DeltaSeconds, 8.f);
			WeightLoot = FMath::FInterpConstantTo(WeightLoot, Input.bLooting && !Input.bAttacking ? 1.f : 0.f, DeltaSeconds, 8.f);
			WeightFrozen = FMath::FInterpConstantTo(WeightFrozen, Input.bFrozen ? 1.f : 0.f, DeltaSeconds, 10.f);
			WeightStun = FMath::FInterpConstantTo(WeightStun, Input.bStunned && !Input.bFrozen ? 1.f : 0.f, DeltaSeconds, 6.f);
		}

		virtual bool Evaluate(FPoseContext& Output) override
		{
			using namespace LAKoboldRig;
			Output.ResetToRefPose();

			using LAKoboldClips::EClip;
			static const bool bClips = !FParse::Param(FCommandLine::Get(), TEXT("LANoClips"));   // Entwicklung: -LANoClips zeigt die alten Bewegungen
			FPose Pose = Idle(Input.Time);
			if (Input.bDead)
			{
				Pose = Death(Input.DeathAge, Input.DeathKind);
				if (bClips)
				{
					// Sturz aus der Animationsdatei (Rueckwaertsfall, B oder C), auf etwa 1,35 s gerafft, danach am Boden gehalten
					const EClip Clip = Input.DeathClip == 0 ? EClip::DeathB : EClip::DeathC;
					LAKoboldClips::Apply(Pose, Clip, Input.DeathAge * LAKoboldClips::Get(Clip).Duration / 1.35f);
				}
			}
			else if (WeightWalk > 0.001f)
			{
				FPose WalkPose = TweakWalk(Pose, Walk(Input.WalkPhase, Input.Speed01, Input.bRun), Input.Tweaks);
				if (bClips && Input.bRun)
				{
					const float Cycle = LAKoboldClips::Get(EClip::Sprint).Duration;
					LAKoboldClips::Apply(WalkPose, EClip::Sprint, FMath::Frac(Input.WalkPhase) * Cycle);
				}
				Pose = Blend(Pose, WalkPose, WeightWalk);
			}
			if (!Input.bDead && WeightLoot > 0.001f)
			{
				Pose = Blend(Pose, Loot(Input.LootTime), WeightLoot);
			}
			if (!Input.bDead && WeightAttack > 0.001f)
			{
				FPose AttackPose = Input.bRanged ? Shoot(Input.AttackPhase) : Attack(Input.AttackPhase);
				if (bClips)
				{
					const float P = FMath::Clamp(Input.AttackPhase, 0.f, 1.f);
					if (Input.bRanged && Input.bThrower)
					{
						// Überkopfwurf (Zauberer, Spucker): Ausholen bis zum Loslassen bei etwa 55 % des Clips, danach der Nachschwung
						const float Duration = LAKoboldClips::Get(EClip::OverhandThrow).Duration;
						const float Time = P < 0.93f ? P / 0.93f * 0.55f * Duration : (0.55f + (P - 0.93f) / 0.07f * 0.2f) * Duration;
						LAKoboldClips::Apply(AttackPose, EClip::OverhandThrow, Time);
					}
					else if (Input.bRanged)
					{
						// Spannen (0 bis 0,62), Halten (bis 0,93), Loslassen (der Pfeil verlaesst den Bogen kurz nach Beginn des Loslassens)
						if (P < 0.62f)
						{
							LAKoboldClips::Apply(AttackPose, EClip::BowPullBack, P / 0.62f * LAKoboldClips::Get(EClip::BowPullBack).Duration);
						}
						else if (P < 0.93f)
						{
							LAKoboldClips::Apply(AttackPose, EClip::BowPullHold, (P - 0.62f) / 0.31f * LAKoboldClips::Get(EClip::BowPullHold).Duration * 0.98f);
						}
						else
						{
							LAKoboldClips::Apply(AttackPose, EClip::BowRelease, (P - 0.93f) / 0.07f * 0.25f);
						}
					}
					else
					{
						// Schwerthieb: langsames Ausholen bis kurz vor den Treffer, der Schlag selbst im letzten Fuenftel; der Treffer faellt auf das Intervallende.
						// Am Anfang und am Ende der Schleife wird der Clip aus- und eingeblendet (sonst springt die Haltung, wenn der naechste Schlag beginnt)
						const float Time = P < 0.8f ? P / 0.8f * 0.35f : 0.35f + (P - 0.8f) / 0.2f * 0.25f;
						const float In = FMath::Clamp(P / 0.15f, 0.f, 1.f);
						const float Out = FMath::Clamp((1.f - P) / 0.12f, 0.f, 1.f);
						const float W = FMath::SmoothStep(0.f, 1.f, FMath::Min(In, Out));
						LAKoboldClips::Apply(AttackPose, EClip::SwordAttack, Time, W);
					}
				}
				Pose = Blend(Pose, AttackPose, WeightAttack);
			}
			if (!Input.bDead)
			{
				FStyleContext Context;
				Context.Time = Input.Time;
				Context.Walk = WeightWalk;
				Context.Attack = WeightAttack;
				Context.AttackPhase = Input.AttackPhase;
				Context.bFusing = Input.bFusing;
				Pose = ApplyStyle(Pose, Input.Style, Context);
				Pose = AddGait(Pose, Input.Accel01, Input.Turn01, Input.bCarrying, FMath::Max(WeightAttack, WeightLoot));
				if (WeightStun > 0.001f)
				{
					Pose = Blend(Pose, Stunned(Input.Time), WeightStun * 0.9f);
				}
				if (WeightFrozen > 0.001f)
				{
					FPose FrozenPose = Frozen(Input.Time);
					if (bClips)
					{
						LAKoboldClips::Apply(FrozenPose, EClip::Shivering, Input.Time, 0.7f);
					}
					Pose = Blend(Pose, FrozenPose, WeightFrozen);
				}
			}
			if (!Input.bDead && Input.bRanged)
			{
				// Bogenarm: der Bogen bleibt auch am hängenden Arm senkrecht, im Schuss ist die Hand in Grundstellung
				Pose[EBone::HandL] = FQuat::Slerp(BowHold(), bClips ? Pose[EBone::HandL] : FQuat::Identity, WeightAttack).GetNormalized();
			}
			if (bClips && !Input.bDead)
			{
				// Luft: vom Vogel getragen gleitet er, danach fällt er und landet mit einer Rolle (dann steht er kurz still)
				if (Input.bCarried)
				{
					LAKoboldClips::Apply(Pose, EClip::Glide, Input.Time);
				}
				else if (Input.AirTime >= 0.f)
				{
					LAKoboldClips::Apply(Pose, EClip::JumpAir, Input.AirTime);
				}
				else if (Input.LandAge >= 0.f)
				{
					LAKoboldClips::Apply(Pose, EClip::NinjaLand, Input.LandAge * LAKoboldClips::Get(EClip::NinjaLand).Duration / 0.9f);
				}
			}
			if (!Input.bDead && Input.KnockAge >= 0.f)
			{
				// Rückstoß: weich ein- und ausblenden, der Clip dauert 0,83 s
				const float Len = LAKoboldClips::Get(EClip::HitKnockback).Duration;
				const float W = FMath::SmoothStep(0.f, 0.08f, Input.KnockAge) * (1.f - FMath::SmoothStep(Len - 0.15f, Len, Input.KnockAge));
				LAKoboldClips::Apply(Pose, EClip::HitKnockback, Input.KnockAge, W);
			}
			if (!Input.bDead && Input.HitAge >= 0.f)
			{
				Pose = Add(Pose, HitReact(Input.HitAge, Input.HitStrength, Input.bHitHead));
			}

			static FName Names[BoneCount];
			static bool bNamesReady = false;
			if (!bNamesReady)
			{
				for (int32 Index = 0; Index < BoneCount; ++Index)
				{
					Names[Index] = FName(BoneName(EBone(Index)));
				}
				bNamesReady = true;
			}
			const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
			for (int32 Index = 0; Index < BoneCount; ++Index)
			{
				const int32 MeshIndex = Bones.GetPoseBoneIndexForBoneName(Names[Index]);
				if (MeshIndex == INDEX_NONE)
				{
					continue;
				}
				const FCompactPoseBoneIndex Compact = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
				if (!Compact.IsValid())
				{
					continue;
				}
				FTransform& Local = Output.Pose[Compact];
				Local.SetRotation((Pose.Rot[Index] * Local.GetRotation()).GetNormalized());
				if (Index == int32(EBone::Pelvis))
				{
					Local.AddToTranslation(Pose.PelvisOffset);
				}
			}
			return true;
		}
	};
}

FAnimInstanceProxy* ULAKoboldAnimInstance::CreateAnimInstanceProxy()
{
	return new FKoboldProxy(this);
}
