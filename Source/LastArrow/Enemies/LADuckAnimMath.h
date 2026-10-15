#pragma once

#include "CoreMinimal.h"

/** Reine Formen der Enten-Animation (Architektur 7.6), ohne Spielwelt testbar. */
namespace LADuckAnim
{
	/**
	 * Haltung der Entenglieder. Winkel in Grad (Pitch: positiv = Nase/Fuß nach vorn bzw. oben), Strecken in
	 * Modelleinheiten. WingRoll ist für den linken Flügel (positiv = nach außen), der rechte spiegelt.
	 * LegSwing gilt für das linke Bein, das rechte schwingt gegengleich.
	 */
	struct FPose
	{
		float BodyRoll = 0.f;
		float BodyBobZ = 0.f;
		float BodyPitch = 0.f;
		float BodyLungeX = 0.f;
		float HeadPitch = 0.f;
		float HeadForwardX = 0.f;
		float HeadRoll = 0.f;     // Kopf kippt zur Seite (die Ohren schwingen mit)
		float ArmSwing = 0.f;     // Arm pendelt vor/zurück; der linke Arm, der rechte schwingt gegengleich
		float WingRoll = 0.f;
		float LegSwing = 0.f;
	};

	/** Summe zweier Haltungen (die Treffer-Reaktion kommt additiv auf Gehen, Angreifen oder Plündern). */
	inline FPose Combine(const FPose& A, const FPose& B)
	{
		FPose Sum;
		Sum.BodyRoll = A.BodyRoll + B.BodyRoll;
		Sum.BodyBobZ = A.BodyBobZ + B.BodyBobZ;
		Sum.BodyPitch = A.BodyPitch + B.BodyPitch;
		Sum.BodyLungeX = A.BodyLungeX + B.BodyLungeX;
		Sum.HeadPitch = A.HeadPitch + B.HeadPitch;
		Sum.HeadForwardX = A.HeadForwardX + B.HeadForwardX;
		Sum.HeadRoll = A.HeadRoll + B.HeadRoll;
		Sum.ArmSwing = A.ArmSwing + B.ArmSwing;
		Sum.WingRoll = A.WingRoll + B.WingRoll;
		Sum.LegSwing = A.LegSwing + B.LegSwing;
		return Sum;
	}

	constexpr float HitReactDuration = 0.4f;

	/**
	 * Treffer-Reaktion (additiv): Der Körper schlägt zurück, die Arme rudern, der Kopf nickt und bei Kopftreffern
	 * schlenkern die Ohren. Strength: Tank wankt kaum (~0.4), Speed taumelt stark (~1.5). Nach HitReactDuration vorbei.
	 */
	inline FPose HitReact(float Age, float Strength, bool bHead)
	{
		FPose Pose;
		if (Age < 0.f || Age >= HitReactDuration || Strength <= 0.f)
		{
			return Pose;
		}
		const float Envelope = FMath::Exp(-Age * 9.f);
		const float Wobble = FMath::Sin(Age * 38.f);
		Pose.BodyPitch = 16.f * Strength * Envelope;
		Pose.BodyLungeX = -9.f * Strength * Envelope;
		Pose.BodyRoll = 8.f * Strength * Envelope * Wobble;
		Pose.HeadPitch = (bHead ? 55.f : 22.f) * Strength * Envelope;
		Pose.HeadRoll = (bHead ? 26.f : 10.f) * Strength * Envelope * Wobble;
		Pose.ArmSwing = 45.f * Strength * Envelope * Wobble;
		Pose.WingRoll = 32.f * Strength * Envelope;
		Pose.LegSwing = 8.f * Strength * Envelope * Wobble;
		return Pose;
	}

	/**
	 * Kobold-Schleichgang: vorgebeugt, bei jedem Schritt ein Hüpfer, der Körper kippt, der Kopf kippt dagegen
	 * (die großen Ohren schlackern), die dünnen Arme pendeln gegengleich zu den Beinen und schlenkern nach außen.
	 */
	inline FPose Walk(float Time, float Speed01)
	{
		const float Speed = FMath::Clamp(Speed01, 0.f, 1.f);
		const float Phase = Time * UE_TWO_PI * 2.8f;
		const float Step = FMath::Sin(Phase);
		FPose Pose;
		Pose.BodyRoll = Step * 6.f * Speed;
		Pose.BodyBobZ = FMath::Abs(Step) * 6.5f * Speed;
		Pose.BodyPitch = -5.f * Speed;
		Pose.LegSwing = Step * 45.f * Speed;
		Pose.ArmSwing = -Step * 38.f * Speed;
		Pose.WingRoll = (14.f + 8.f * FMath::Sin(Phase * 2.f)) * Speed;
		Pose.HeadRoll = -Step * 9.f * Speed;
		Pose.HeadPitch = FMath::Sin(Phase * 2.f) * 7.f * Speed;
		Pose.HeadForwardX = FMath::Sin(Phase * 2.f) * 3.f * Speed;
		return Pose;
	}

	/**
	 * Plündern der Schatztruhe: 3 schnelle Pick-Hiebe pro Sekunde mit gesenktem Kopf, über die Truhe gebeugt,
	 * die Flügel schlagen mit. Der Kopf ist nie oben, zwischen den Hieben hebt er sich nur leicht.
	 */
	inline FPose Loot(float Time)
	{
		const float Phase = Time * UE_TWO_PI * 3.f;
		const float Hit = FMath::Square(FMath::Max(FMath::Sin(Phase), 0.f));   // 0..1 je Hieb
		FPose Pose;
		Pose.BodyPitch = -12.f - 8.f * Hit;
		Pose.BodyLungeX = 6.f + 8.f * Hit;
		Pose.HeadPitch = -20.f - 50.f * Hit;
		Pose.HeadForwardX = 4.f + 8.f * Hit;
		Pose.WingRoll = 18.f + 14.f * FMath::Sin(Phase * 2.f);
		Pose.LegSwing = 4.f * Hit;
		return Pose;
	}

	/**
	 * Angriff als Schleife (Phase 0..1 = ein Angriffsintervall); der Treffer landet am Ende der Schleife:
	 * Erholen (0..0,15), langsames Ausholen (..0,7), schneller Stoß (..0,9), kurzes Halten vorn (..1).
	 */
	inline FPose Attack(float Phase01)
	{
		const float P = FMath::Clamp(Phase01, 0.f, 1.f);
		// S: +1 = ganz ausgeholt (zurückgelehnt), -1 = ganz vorgestoßen
		float S;
		if (P < 0.15f)
		{
			S = -(1.f - FMath::SmoothStep(0.f, 1.f, P / 0.15f));
		}
		else if (P < 0.7f)
		{
			S = FMath::SmoothStep(0.f, 1.f, (P - 0.15f) / 0.55f);
		}
		else if (P < 0.9f)
		{
			S = FMath::Lerp(1.f, -1.f, FMath::SmoothStep(0.f, 1.f, (P - 0.7f) / 0.2f));
		}
		else
		{
			S = -1.f;
		}

		const float Back = FMath::Max(S, 0.f);
		const float Fwd = FMath::Max(-S, 0.f);
		FPose Pose;
		Pose.BodyPitch = 12.f * Back - 18.f * Fwd;
		Pose.BodyLungeX = -6.f * Back + 22.f * Fwd;
		Pose.HeadPitch = 28.f * Back - 55.f * Fwd;
		Pose.HeadForwardX = 12.f * Fwd;
		Pose.WingRoll = 50.f * Back + 20.f * Fwd;
		Pose.LegSwing = -8.f * Back + 12.f * Fwd;
		return Pose;
	}
}
