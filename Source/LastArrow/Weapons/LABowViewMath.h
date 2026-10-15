#pragma once

#include "CoreMinimal.h"
#include "Math/RotationMatrix.h"

/**
 * Form des Bogens im lokalen Raum des Bogen-Meshes: Griff im Ursprung, +X = Schussrichtung, Arme entlang Z.
 * Die Spitzen liegen Richtung Schütze (-X), die Sehne spannt zwischen ihnen.
 */
struct FLABowShape
{
	float HalfHeight = 45.f;
	float Sag = 8.f;
	float MaxDraw = 32.f;
	float ArrowLength = 70.f;
	/** Eigener Bogen mit Wurfarmen, die um ein Gelenk schwingen (Tripo-Bogen): Spitzen und Gelenke im Raum des Bogen-Meshes. */
	bool bCustomTips = false;
	FVector TipUpperPos = FVector::ZeroVector;
	FVector TipLowerPos = FVector::ZeroVector;
	FVector PivotUpper = FVector::ZeroVector;
	FVector PivotLower = FVector::ZeroVector;
};

/**
 * Haltungen des Bogens vor der Kamera (Kamera-Raum, X = vorwärts, Y = rechts, Z = oben).
 * Ruhe: flach liegend unten in der Mitte. Spannen: nach vorn und oben, halb aufgerichtet.
 * Der Bogen ist 90 Einheiten hoch; vor der Kamera wirkt er mit etwa der halben Größe richtig.
 */
struct FLABowPoseSettings
{
	float Scale = 0.5f;

	/** Muss im Bild liegen: bei 90 Grad Sichtfeld reicht der untere Bildrand in 44 Einheiten Abstand bis etwa -24. */
	FVector IdleLocation = FVector(44.f, 0.f, -17.f);
	FRotator IdleRotation = FRotator(-10.f, 0.f, 85.f);

	FVector DrawLocation = FVector(54.f, 9.f, -8.f);
	FRotator DrawRotation = FRotator(2.f, -4.f, 40.f);

	/** Beim Zielen leicht rechts der Bildmitte, damit der Arm nicht das Fadenkreuz verdeckt. */
	FVector AimLocation = FVector(44.f, 5.f, -8.f);
	FRotator AimRotation = FRotator(0.f, 0.f, 18.f);

	FVector SprintLocation = FVector(34.f, 30.f, -40.f);
	FRotator SprintRotation = FRotator(-24.f, 14.f, -20.f);

	float BobAmplitude = 0.8f;
	float BreathAmplitude = 0.6f;
	float TrembleAmplitude = 0.9f;
	/** Schwung beim Anheben und Absenken: Die Geschwindigkeit der Hebe-Feder kippt und verdreht den Bogen zusätzlich. */
	float SwingPitch = 3.5f;
	float SwingRoll = 6.f;
	float SwingForward = 1.8f;
	float LandKickDistance = 5.f;

	// Rückschlag beim Loslassen
	float RecoilBack = 18.f;
	float RecoilLift = 5.f;
	float RecoilPitch = 22.f;
	float RecoilRoll = 28.f;
	/** So lange bleibt der Bogen nach einem Schuss mindestens oben, damit man ihn sieht. */
	float RaiseHoldAfterShot = 0.4f;

	// Federn: Anheben schwingt leicht über, Absenken ist weich, der Rückschlag pendelt aus
	float RaiseStiffness = 300.f;
	float RaiseDamping = 14.f;
	float LowerStiffness = 60.f;
	float LowerDamping = 14.f;
	float RecoilStiffness = 300.f;
	float RecoilDamping = 10.f;
};

/** Alles, was die Haltung eines Frames bestimmt. Raise kann kurz über 1 schwingen. */
struct FLABowPoseState
{
	float Raise = 0.f;
	/** Geschwindigkeit der Hebe-Feder (pro Sekunde); positiv beim Anheben. */
	float RaiseVelocity = 0.f;
	float Aim = 0.f;
	float Sprint = 0.f;
	float Time = 0.f;
	float BobPhase = 0.f;
	float Speed01 = 0.f;
	float LandKick = 0.f;
	float Charge = 0.f;
	float Recoil = 0.f;
};

namespace LABowView
{
	inline FVector TipLocal(const FLABowShape& Shape, bool bUpper)
	{
		if (Shape.bCustomTips)
		{
			return bUpper ? Shape.TipUpperPos : Shape.TipLowerPos;
		}
		return FVector(-Shape.Sag, 0.f, bUpper ? Shape.HalfHeight : -Shape.HalfHeight);
	}

	/** Mitte der Sehne: bei 0 gerade zwischen den Spitzen, bei 1 voll zurückgezogen. */
	inline FVector NockLocal(const FLABowShape& Shape, float Pull01)
	{
		return FVector(-Shape.Sag - Shape.MaxDraw * FMath::Clamp(Pull01, 0.f, 1.f), 0.f, 0.f);
	}

	/** Ein Sehnenstück als Zylinder-Mesh entlang Z: Mitte, Drehung (Z-Achse von A nach B) und Länge. */
	struct FSegment
	{
		FVector Mid = FVector::ZeroVector;
		FRotator Rotation = FRotator::ZeroRotator;
		float Length = 0.f;
	};

	inline FSegment MakeSegment(const FVector& A, const FVector& B)
	{
		FSegment Segment;
		Segment.Mid = (A + B) * 0.5f;
		Segment.Length = FVector::Dist(A, B);
		Segment.Rotation = Segment.Length > UE_SMALL_NUMBER ? FRotationMatrix::MakeFromZ(B - A).Rotator() : FRotator::ZeroRotator;
		return Segment;
	}

	/** Beim Spannen folgt die Sehne der Spannung, beim Loslassen schnellt sie in ReleaseTime zurück. */
	inline float NextPull(float Pull, float Charge, bool bCharging, float DeltaTime, float ReleaseTime)
	{
		if (bCharging)
		{
			return FMath::Clamp(Charge, 0.f, 1.f);
		}
		return FMath::Max(0.f, Pull - DeltaTime / FMath::Max(ReleaseTime, UE_SMALL_NUMBER));
	}

	/** Ein Schritt einer gedämpften Feder; Dämpfung unter dem kritischen Wert lässt das Ziel überschwingen. */
	inline void StepSpring(float& Value, float& Velocity, float Target, float Stiffness, float Damping, float DeltaTime)
	{
		const float Acceleration = (Target - Value) * Stiffness - Velocity * Damping;
		Velocity += Acceleration * DeltaTime;
		Value += Velocity * DeltaTime;
	}

	/** Die Sehne wird erst gezogen, wenn der Bogen oben ist (zwei getrennte Bewegungen). */
	inline float GatedPull(float Pull, float Raise)
	{
		return Pull * FMath::SmoothStep(0.55f, 0.95f, Raise);
	}

	inline FRotator LerpRotator(const FRotator& A, const FRotator& B, float T)
	{
		return FRotator(FMath::Lerp(A.Pitch, B.Pitch, T), FMath::Lerp(A.Yaw, B.Yaw, T), FMath::Lerp(A.Roll, B.Roll, T));
	}

	inline FTransform ComputePose(const FLABowPoseSettings& P, const FLABowPoseState& S)
	{
		const float Raised01 = FMath::Clamp(S.Raise, 0.f, 1.f);

		// Gehoben: zwischen Spann- und Zielposition; Ruhe: flach unten in der Mitte
		const FVector RaisedLocation = FMath::Lerp(P.DrawLocation, P.AimLocation, S.Aim);
		const FRotator RaisedRotation = LerpRotator(P.DrawRotation, P.AimRotation, S.Aim);
		FVector Location = FMath::Lerp(P.IdleLocation, RaisedLocation, S.Raise);
		FRotator Rotation = LerpRotator(P.IdleRotation, RaisedRotation, S.Raise);

		// Sprinten gilt nur mit unten gehaltenem Bogen
		const float SprintWeight = S.Sprint * (1.f - Raised01);
		Location = FMath::Lerp(Location, P.SprintLocation, SprintWeight);
		Rotation = LerpRotator(Rotation, P.SprintRotation, SprintWeight);

		// Atmen in Ruhe, Wackeln beim Laufen (beim Zielen kaum)
		Location.Z += FMath::Sin(S.Time * 1.6f) * P.BreathAmplitude * (1.f - Raised01);
		const float BobScale = P.BobAmplitude * S.Speed01 * (1.f - 0.8f * S.Aim);
		Location.Z += FMath::Sin(S.BobPhase * 2.f) * BobScale;
		Location.Y += FMath::Sin(S.BobPhase) * BobScale * 0.6f;

		// Zittern wächst mit der Spannung (bei voller Spannung deutlich)
		const float Tremble = P.TrembleAmplitude * FMath::Pow(FMath::Clamp(S.Charge, 0.f, 1.f), 3.f) * Raised01;
		Location.Y += FMath::Sin(S.Time * 37.f) * Tremble;
		Location.Z += FMath::Sin(S.Time * 43.f + 1.f) * Tremble;
		Rotation.Roll += FMath::Sin(S.Time * 31.f + 2.f) * Tremble * 2.f;

		// Rückschlag: nach hinten, oben, aufgekippt und verdreht
		Location.X -= S.Recoil * P.RecoilBack;
		Location.Z += S.Recoil * P.RecoilLift;
		Rotation.Pitch += S.Recoil * P.RecoilPitch;
		Rotation.Roll += S.Recoil * P.RecoilRoll;

		// Schwung: beim Anheben kippt der Bogen nach vorn und verdreht sich, beim Absenken umgekehrt
		Location.X += S.RaiseVelocity * P.SwingForward;
		Rotation.Pitch -= S.RaiseVelocity * P.SwingPitch;
		Rotation.Roll += S.RaiseVelocity * P.SwingRoll;

		Location.Z -= S.LandKick * P.LandKickDistance;
		return FTransform(Rotation.Quaternion(), Location, FVector(P.Scale));
	}
}
