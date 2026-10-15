#pragma once

#include "CoreMinimal.h"
#include "Enemies/LAKoboldRigMath.h"

/**
 * Animationen aus einer Menschen-Datei, auf das Kobold-Skelett umgerechnet (Werkzeug: .superpowers/tools/bake_clips.py): Sprint, Schwertangriff,
 * Bogen spannen, halten und loslassen, Tod, Zittern, Abwehr und weitere. Die Daten stehen in LAKoboldClips.inl (30 Bilder pro Sekunde,
 * je Bild die Drehungen aller Knochen relativ zum Eltern-Knochen und die Verschiebung des Beckens in cm).
 * Überschrieben werden nur die zugeordneten Knochen (Becken, Wirbelsäule, Hals, Kopf, Schultern, Arme, Beine); Ohren und Rock
 * schwingen weiter nach den eigenen Regeln.
 */
namespace LAKoboldClips
{
	enum class EClip : uint8
	{
		Sprint, SwordAttack, BowPullBack, BowPullHold, BowRelease, DeathA, DeathB, DeathC, Shivering, Defend, IdleShield, HitKnockback, FlyingForward, Glide, JumpAir, NinjaLand, OverhandThrow, Count
	};

	struct FClipData
	{
		const TCHAR* Name;
		float Duration;
		int32 Frames;
		bool bLoop;
		const float* Rot;      // Frames x BoneCount x (x, y, z, w)
		const float* Pelvis;   // Frames x (x, y, z)
	};

	const FClipData& Get(EClip Clip);
	/** Gehört der Knochen zu den Knochen, die ein Clip steuert? */
	bool IsDriven(LAKoboldRig::EBone Bone);

	/** Pose des Clips zur Zeit Time (Sekunden; bei Schleifen zyklisch, sonst am Ende festgehalten) mit Gewicht Weight auf die Pose legen. */
	void Apply(LAKoboldRig::FPose& Pose, EClip Clip, float Time, float Weight = 1.f);
}
