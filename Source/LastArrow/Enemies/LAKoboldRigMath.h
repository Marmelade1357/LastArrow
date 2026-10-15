#pragma once

#include "CoreMinimal.h"
#include "Enemies/LADuckAnimMath.h"

/**
 * Animationen des Kobold-Skeletts (Architektur 7.17), als reine Funktionen ohne Spielwelt: Gehen, Rennen, Stehen,
 * Keulenschlag, Plündern und Treffer-Reaktion liefern je Knochen eine Drehung gegenüber der Bindepose.
 *
 * Achsen: X vorwärts, Y links, Z oben. Alle Knochen der Bindepose haben die Drehung 0 (T-Pose), die Drehungen sind
 * deshalb im Raum des Elternknochens um die Weltachsen angegeben:
 *   - Wirbelsäule vorbeugen = Drehung um Y, positiv (Kopf geht nach vorn)
 *   - hängendes Bein/Arm nach vorn schwingen = Drehung um Y, negativ
 *   - Knie beugen = Drehung um Y, positiv (Unterschenkel geht nach hinten)
 *   - Arm aus der T-Pose nach unten klappen = Drehung um X, links negativ, rechts positiv (Seite S = +1 links, -1 rechts)
 *   - Ellbogen beugen (Unterarm nach vorn) = Drehung um Z, links negativ, rechts positiv
 */
namespace LAKoboldRig
{
	enum class EBone : uint8
	{
		Root, Pelvis, Spine, Chest, Neck, Head, EarL, EarR,
		ClavL, UpperArmL, LowerArmL, HandL,
		ClavR, UpperArmR, LowerArmR, HandR,
		ThighL, CalfL, FootL, ThighR, CalfR, FootR,
		SkirtF, SkirtB, SkirtL, SkirtR,
		Count
	};
	constexpr int32 BoneCount = int32(EBone::Count);

	inline const TCHAR* BoneName(EBone Bone)
	{
		static const TCHAR* Names[] = {
			TEXT("root"), TEXT("pelvis"), TEXT("spine"), TEXT("chest"), TEXT("neck"), TEXT("head"), TEXT("ear_L"), TEXT("ear_R"),
			TEXT("clav_L"), TEXT("upperarm_L"), TEXT("lowerarm_L"), TEXT("hand_L"),
			TEXT("clav_R"), TEXT("upperarm_R"), TEXT("lowerarm_R"), TEXT("hand_R"),
			TEXT("thigh_L"), TEXT("calf_L"), TEXT("foot_L"), TEXT("thigh_R"), TEXT("calf_R"), TEXT("foot_R"),
			TEXT("skirt_F"), TEXT("skirt_B"), TEXT("skirt_L"), TEXT("skirt_R") };
		return Names[int32(Bone)];
	}

	/** Haltung: Drehung je Knochen gegenüber der Bindepose plus Verschiebung des Beckens (Hüpfen, Ducken). */
	struct FPose
	{
		FQuat Rot[BoneCount];
		FVector PelvisOffset = FVector::ZeroVector;

		FPose()
		{
			for (FQuat& Q : Rot)
			{
				Q = FQuat::Identity;
			}
		}
		FQuat& operator[](EBone Bone) { return Rot[int32(Bone)]; }
		const FQuat& operator[](EBone Bone) const { return Rot[int32(Bone)]; }
	};

	inline FQuat Rx(float Degrees) { return FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Degrees)); }
	inline FQuat Ry(float Degrees) { return FQuat(FVector::YAxisVector, FMath::DegreesToRadians(Degrees)); }
	inline FQuat Rz(float Degrees) { return FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Degrees)); }

	/** Aufbau eines Arms: Schwung nach vorn/hinten (negativ = nach vorn), Klappwinkel nach unten, Ellbogen- und Handgelenkbeugung. */
	inline void SetArm(FPose& Pose, float Side, float Swing, float Hang, float Elbow, float Wrist)
	{
		const bool bLeft = Side > 0.f;
		Pose[bLeft ? EBone::UpperArmL : EBone::UpperArmR] = Ry(Swing) * Rx(-Side * Hang);
		Pose[bLeft ? EBone::LowerArmL : EBone::LowerArmR] = Rz(-Side * Elbow);
		Pose[bLeft ? EBone::HandL : EBone::HandR] = Rz(-Side * Wrist);
	}

	inline void SetLeg(FPose& Pose, float Side, float Swing, float Knee, float Ankle)
	{
		const bool bLeft = Side > 0.f;
		Pose[bLeft ? EBone::ThighL : EBone::ThighR] = Ry(Swing);
		Pose[bLeft ? EBone::CalfL : EBone::CalfR] = Ry(Knee);
		Pose[bLeft ? EBone::FootL : EBone::FootR] = Ry(Ankle);
	}

	/** Ohrenschlackern: positive Werte heben die Ohrspitzen (das rechte Ohr dreht gegengleich). */
	inline void SetEars(FPose& Pose, float Left, float Right)
	{
		Pose[EBone::EarL] = Rx(Left);
		Pose[EBone::EarR] = Rx(-Right);
	}

	/** Rockschwung: vorn/hinten pendeln mit den Beinen, links/rechts spreizen sich. */
	inline void SetSkirt(FPose& Pose, float Front, float Back, float Sides)
	{
		Pose[EBone::SkirtF] = Ry(Front);
		Pose[EBone::SkirtB] = Ry(Back);
		Pose[EBone::SkirtL] = Rx(-Sides);
		Pose[EBone::SkirtR] = Rx(Sides);
	}

	/** Drehungen zweier Haltungen mischen. */
	inline FPose Blend(const FPose& A, const FPose& B, float Alpha)
	{
		FPose Out;
		const float T = FMath::Clamp(Alpha, 0.f, 1.f);
		for (int32 Index = 0; Index < BoneCount; ++Index)
		{
			Out.Rot[Index] = FQuat::Slerp(A.Rot[Index], B.Rot[Index], T).GetNormalized();
		}
		Out.PelvisOffset = FMath::Lerp(A.PelvisOffset, B.PelvisOffset, T);
		return Out;
	}

	/** Zusatz-Haltung (Treffer-Reaktion) auf eine Basis legen. */
	inline FPose Add(const FPose& Base, const FPose& Extra)
	{
		FPose Out;
		for (int32 Index = 0; Index < BoneCount; ++Index)
		{
			Out.Rot[Index] = (Extra.Rot[Index] * Base.Rot[Index]).GetNormalized();
		}
		Out.PelvisOffset = Base.PelvisOffset + Extra.PelvisOffset;
		return Out;
	}

	/**
	 * Gehhaltung gegenüber dem Stehen verstärken oder abschwächen: Tweaks.X skaliert die Beine, Y die Arme, Z das Hüpfen
	 * (1 = unverändert, 0 = wie Stehen, über 1 = übertrieben).
	 */
	inline FPose TweakWalk(const FPose& IdlePose, const FPose& WalkPose, const FVector& Tweaks)
	{
		FPose Out = WalkPose;
		auto Scale = [&](EBone Bone, float Factor)
		{
			Out[Bone] = FQuat::Slerp(IdlePose[Bone], WalkPose[Bone], Factor).GetNormalized();
		};
		for (const EBone Bone : { EBone::ThighL, EBone::CalfL, EBone::FootL, EBone::ThighR, EBone::CalfR, EBone::FootR })
		{
			Scale(Bone, float(Tweaks.X));
		}
		for (const EBone Bone : { EBone::ClavL, EBone::UpperArmL, EBone::LowerArmL, EBone::HandL, EBone::ClavR, EBone::UpperArmR, EBone::LowerArmR, EBone::HandR })
		{
			Scale(Bone, float(Tweaks.Y));
		}
		Out.PelvisOffset = IdlePose.PelvisOffset + (WalkPose.PelvisOffset - IdlePose.PelvisOffset) * float(Tweaks.Z);
		return Out;
	}

	/** Stehen: atmen, den Kopf wiegen, Ohren und Rock zucken leicht. Time in Sekunden. */
	inline FPose Idle(float Time)
	{
		FPose Pose;
		const float Breath = FMath::Sin(Time * UE_TWO_PI / 2.4f);
		const float Sway = FMath::Sin(Time * UE_TWO_PI / 3.7f + 1.f);
		Pose[EBone::Spine] = Ry(7.f + 1.2f * Breath);
		Pose[EBone::Chest] = Ry(5.f + 1.5f * Breath);
		Pose[EBone::Neck] = Ry(-4.f);
		Pose[EBone::Head] = Ry(-6.f + 1.5f * Sway) * Rz(4.f * Sway) * Rx(2.f * Sway);
		SetEars(Pose, 6.f + 7.f * FMath::Sin(Time * 2.1f), 6.f + 7.f * FMath::Sin(Time * 2.1f + 1.7f));
		SetArm(Pose, 1.f, 3.f * Breath, 66.f, 28.f, 0.f);
		SetArm(Pose, -1.f, -3.f * Breath, 66.f, 62.f, -38.f);   // die Keule im rechten Arm
		SetLeg(Pose, 1.f, -3.f, 6.f, -3.f);
		SetLeg(Pose, -1.f, -3.f, 6.f, -3.f);
		SetSkirt(Pose, 0.f, 0.f, 2.f * Breath);
		Pose.PelvisOffset = FVector(0.f, 0.f, -1.5f);
		return Pose;
	}

	/**
	 * Schleichgang: vorgebeugt, bei jedem Schritt ein Hüpfer, das Becken kippt, die Wirbelsäule dreht gegen, der Kopf bleibt
	 * trotzig vorn, die Arme pendeln gegengleich (der Keulenarm weniger), Ohren und Rock schwingen mit Verzögerung nach.
	 * Phase 0..1 = ein voller Doppelschritt, Amplitude 0..1 (Tempo), Rennen: größere Ausschläge.
	 */
	inline FPose Walk(float Phase, float Amplitude, bool bRun = false)
	{
		const float A = FMath::Clamp(Amplitude, 0.f, 1.f);
		const float Run = bRun ? 1.f : 0.f;
		const float P = Phase * UE_TWO_PI;
		const float S = FMath::Sin(P);
		const float C = FMath::Cos(P);

		FPose Pose = Idle(Phase * 3.f);   // Atmen und Zucken laufen unter dem Gehen weiter
		const float Lean = FMath::Lerp(12.f, 24.f, Run);
		Pose[EBone::Spine] = Ry(Lean * 0.5f * A + 7.f * (1.f - A)) * Rz(-7.f * S * A);
		Pose[EBone::Chest] = Ry(Lean * 0.5f * A + 5.f * (1.f - A)) * Rz(-5.f * S * A);
		Pose[EBone::Neck] = Ry(-Lean * 0.4f * A);
		Pose[EBone::Head] = Ry(-Lean * 0.5f * A - 4.f * (1.f - A)) * Rx(-6.f * S * A) * Rz(4.f * S * A);
		Pose[EBone::Pelvis] = Rx(5.f * S * A) * Rz(6.f * S * A);

		const float Stride = FMath::Lerp(34.f, 52.f, Run) * A;
		const float Knee = FMath::Lerp(34.f, 62.f, Run) * A;
		// Links schwingt nach vorn, wenn S > 0; Knie beugt, während das Bein nach vorn kommt
		SetLeg(Pose, 1.f, -Stride * S, Knee * FMath::Max(0.f, C) + 6.f, -Stride * 0.3f * S * 0.5f);
		SetLeg(Pose, -1.f, Stride * S, Knee * FMath::Max(0.f, -C) + 6.f, Stride * 0.3f * S * 0.5f);

		const float ArmSwing = FMath::Lerp(34.f, 55.f, Run) * A;
		SetArm(Pose, 1.f, ArmSwing * S, 66.f - 5.f * FMath::Abs(C) * A, 28.f + 28.f * A * FMath::Max(0.f, -S) + 20.f * Run, 0.f);
		SetArm(Pose, -1.f, -ArmSwing * 0.35f * S, 64.f, 62.f + 12.f * A * FMath::Max(0.f, S), -38.f - 14.f * A * S);

		const float Lag = P - 1.1f;
		SetEars(Pose, 8.f + 24.f * A * FMath::Sin(Lag), 8.f + 24.f * A * FMath::Sin(Lag + 0.5f));
		SetSkirt(Pose, -22.f * S * A, 22.f * S * A, 5.f + 7.f * A * FMath::Abs(C));

		Pose.PelvisOffset = FVector(0.f, 0.f, FMath::Lerp(-1.5f, -2.f, A) + FMath::Lerp(3.2f, 5.5f, Run) * FMath::Abs(S) * A);
		return Pose;
	}

	/** Dieselbe Achse wie LADuckAnim::Attack: +1 = ganz ausgeholt, -1 = ganz vorgestoßen. */
	inline float AttackAxis(float Phase01)
	{
		const float P = FMath::Clamp(Phase01, 0.f, 1.f);
		if (P < 0.15f)
		{
			return -(1.f - FMath::SmoothStep(0.f, 1.f, P / 0.15f));
		}
		if (P < 0.7f)
		{
			return FMath::SmoothStep(0.f, 1.f, (P - 0.15f) / 0.55f);
		}
		if (P < 0.9f)
		{
			return FMath::Lerp(1.f, -1.f, FMath::SmoothStep(0.f, 1.f, (P - 0.7f) / 0.2f));
		}
		return -1.f;
	}

	/**
	 * Keulenschlag als Schleife (Phase 0..1 = ein Angriffsintervall, der Treffer landet am Ende): Erholen, langsames
	 * Ausholen mit der Keule hoch über den Kopf, schneller Hieb nach vorn unten, kurz Halten.
	 */
	inline FPose Attack(float Phase01)
	{
		const float S = AttackAxis(Phase01);
		const float Back = FMath::Max(S, 0.f);
		const float Fwd = FMath::Max(-S, 0.f);

		FPose Pose = Idle(0.f);
		Pose[EBone::Pelvis] = Rz(-18.f * Back + 14.f * Fwd);
		Pose[EBone::Spine] = Ry(7.f - 20.f * Back + 22.f * Fwd) * Rz(-10.f * Back + 8.f * Fwd);
		Pose[EBone::Chest] = Ry(5.f - 10.f * Back + 14.f * Fwd);
		Pose[EBone::Neck] = Ry(-4.f + 12.f * Back - 10.f * Fwd);
		Pose[EBone::Head] = Ry(-6.f - 28.f * Back + 24.f * Fwd) * Rx(10.f * Fwd);
		// Keulenarm (rechts): hoch über den Kopf, dann nach vorn unten durchziehen
		SetArm(Pose, -1.f, -150.f * Back - 20.f * Fwd, 66.f - 4.f * Back - 8.f * Fwd, 62.f - 8.f * Back - 40.f * Fwd, -38.f + 60.f * Back - 40.f * Fwd);
		// freier Arm gleicht aus
		SetArm(Pose, 1.f, -26.f * Back + 44.f * Fwd, 66.f + 6.f * Back, 40.f + 24.f * Back, 0.f);
		SetLeg(Pose, 1.f, 12.f * Back + 14.f * Fwd, 18.f * Back + 8.f * Fwd, -8.f);
		SetLeg(Pose, -1.f, -4.f * Back - 28.f * Fwd, 22.f * Back + 12.f * Fwd, 6.f);
		SetEars(Pose, 8.f + 20.f * Back - 40.f * Fwd, 8.f + 20.f * Back - 40.f * Fwd);
		SetSkirt(Pose, 14.f * Back - 24.f * Fwd, -14.f * Back + 24.f * Fwd, 4.f + 12.f * Fwd);
		Pose.PelvisOffset = FVector(0.f, 0.f, -2.f - 5.f * Back - 7.f * Fwd);
		// Rueckprall: gleich nach dem Treffer (Anfang der naechsten Schleife) prallt der Koerper kurz vom Tor zurueck, Keulenarm und Ohren zucken
		const float Kick = FMath::Exp(-FMath::Clamp(Phase01, 0.f, 1.f) * 14.f) * (Phase01 < 0.3f ? 1.f : 0.f);
		Pose[EBone::Spine] = (Pose[EBone::Spine] * Ry(-9.f * Kick)).GetNormalized();
		Pose[EBone::Chest] = (Pose[EBone::Chest] * Ry(-6.f * Kick)).GetNormalized();
		Pose[EBone::Head] = (Pose[EBone::Head] * Ry(-14.f * Kick) * Rx(8.f * Kick)).GetNormalized();
		Pose[EBone::UpperArmR] = (Pose[EBone::UpperArmR] * Ry(18.f * Kick)).GetNormalized();
		Pose[EBone::EarL] = (Pose[EBone::EarL] * Rx(26.f * Kick)).GetNormalized();
		Pose[EBone::EarR] = (Pose[EBone::EarR] * Rx(-26.f * Kick)).GetNormalized();
		Pose.PelvisOffset += FVector(-5.f * Kick, 0.f, 1.5f * Kick);
		return Pose;
	}

	/**
	 * Handgelenk des Bogenarms beim Tragen und Gehen: im Stehen zeigt die lokale Z-Achse der Hand seitlich, im Schuss (Arm nach
	 * vorn, Hand ohne Drehung) nach oben. Diese Drehung stellt den Bogen auch am hängenden Arm senkrecht (Wurfarme nach oben,
	 * Bauch nach vorn); im Schuss blendet sie auf die Grundstellung aus. Abgestimmt mit der Platzierung des Bogens in
	 * LAKoboldProps::DefaultPlacements (Drehung um 90 Grad um Z).
	 */
	inline FQuat BowHold()
	{
		// Bilder der Achsen: X -> -Z, Y -> X, Z -> -Y (Zeilen der Drehmatrix)
		return FQuat(FMatrix(FPlane(0.f, 0.f, -1.f, 0.f), FPlane(1.f, 0.f, 0.f, 0.f), FPlane(0.f, -1.f, 0.f, 0.f), FPlane(0.f, 0.f, 0.f, 1.f))).GetNormalized();
	}

	/**
	 * Bogenschuss als Schleife (Phase 0..1 = ein Angriffsintervall, der Pfeil verlässt den Bogen am Ende): beide Arme heben sich
	 * nach vorn, der rechte Arm zieht die Sehne bis zur Wange zurück, kurz Halten, dann schnellt die Sehne los. Der linke Arm
	 * hält den Bogen.
	 */
	inline FPose Shoot(float Phase01)
	{
		const float P = FMath::Clamp(Phase01, 0.f, 1.f);
		const float Raise = FMath::SmoothStep(0.f, 0.12f, P);
		const float Draw = FMath::SmoothStep(0.12f, 0.88f, P);
		const float Release = FMath::SmoothStep(0.94f, 1.f, P);

		const FPose Stand = Idle(0.f);
		FPose Pose = Stand;
		Pose[EBone::Spine] = Ry(7.f + 4.f * Raise) * Rz(-12.f * Raise);
		Pose[EBone::Chest] = Ry(5.f) * Rz(-14.f * Raise);
		Pose[EBone::Head] = Ry(-6.f) * Rz(10.f * Raise);   // der Kopf dreht zum Ziel
		// Bogenarm (links): gestreckt nach vorn, leicht angehoben
		const FQuat AimLeft = Rz(-84.f) * Ry(-4.f);
		Pose[EBone::UpperArmL] = FQuat::Slerp(Stand[EBone::UpperArmL], AimLeft, Raise).GetNormalized();
		Pose[EBone::LowerArmL] = FQuat::Slerp(Stand[EBone::LowerArmL], FQuat::Identity, Raise).GetNormalized();
		Pose[EBone::HandL] = FQuat::Slerp(Stand[EBone::HandL], FQuat::Identity, Raise).GetNormalized();
		// Zugarm (rechts): Oberarm nach vorn, Unterarm klappt beim Spannen bis zur Wange zurück, beim Lösen schnellt er auf
		const float Elbow = FMath::Lerp(24.f, 150.f, Draw) * (1.f - Release) + 40.f * Release;
		const FQuat AimRight = Rz(80.f) * Ry(-4.f);
		Pose[EBone::UpperArmR] = FQuat::Slerp(Stand[EBone::UpperArmR], AimRight, Raise).GetNormalized();
		Pose[EBone::LowerArmR] = FQuat::Slerp(Stand[EBone::LowerArmR], Rz(Elbow), Raise).GetNormalized();
		Pose[EBone::HandR] = FQuat::Slerp(Stand[EBone::HandR], FQuat::Identity, Raise).GetNormalized();
		// Beine leicht breit, Becken tiefer beim Spannen
		SetLeg(Pose, 1.f, -6.f, 8.f, -3.f);
		SetLeg(Pose, -1.f, 4.f, 8.f, -3.f);
		Pose.PelvisOffset = FVector(0.f, 0.f, -1.5f - 2.5f * Draw);
		return Pose;
	}

	/** Plündern: vorgebeugt in die Truhe hacken und schaufeln, 2 Hiebe pro Durchlauf; Time in Sekunden. */
	inline FPose Loot(float Time)
	{
		const float P = Time * UE_TWO_PI * 2.f;   // 2 Hiebe pro Sekunde
		const float Hit = FMath::Square(FMath::Max(FMath::Sin(P), 0.f));
		const float Lift = FMath::Max(FMath::Cos(P), 0.f);

		FPose Pose = Idle(Time);
		Pose[EBone::Pelvis] = Rz(4.f * FMath::Sin(P));
		Pose[EBone::Spine] = Ry(28.f + 8.f * Hit);
		Pose[EBone::Chest] = Ry(16.f + 6.f * Hit);
		Pose[EBone::Neck] = Ry(-8.f - 4.f * Hit);
		Pose[EBone::Head] = Ry(10.f + 22.f * Hit - 10.f * Lift);
		SetArm(Pose, -1.f, -70.f - 55.f * Lift + 40.f * Hit, 62.f - 12.f * Lift, 40.f + 20.f * Lift, -30.f + 40.f * Hit);
		SetArm(Pose, 1.f, -30.f - 35.f * Hit + 25.f * Lift, 60.f, 48.f - 12.f * Hit, 0.f);
		SetLeg(Pose, 1.f, -14.f, 28.f, -10.f);
		SetLeg(Pose, -1.f, 8.f, 24.f, -6.f);
		SetEars(Pose, 6.f + 22.f * Hit, 6.f + 22.f * Hit);
		SetSkirt(Pose, -10.f, 10.f, 4.f);
		Pose.PelvisOffset = FVector(0.f, 0.f, -6.f - 3.f * Hit);
		return Pose;
	}

	/** Dauer des Umfallens und wie lange der Kobold danach liegen bleibt, bevor er wegschrumpft. */
	constexpr float DeathFallTime = 0.55f;
	constexpr float DeathHoldTime = 1.0f;

	/** Arten zu sterben: nach hinten (Standard), zur Seite links/rechts, nach vorn aufs Gesicht, brennend (erst Rudern, dann Zusammenbruch), gefroren (steif wie eine Statue). */
	enum class EDeath : uint8 { Back, SideLeft, SideRight, Forward, Burning, Frozen };

	/**
	 * Tod: der Kobold kippt um (Becken dreht sich um 88 Grad, Körper sinkt auf den Boden), die Arme fliegen auseinander,
	 * Kopf und Ohren schlackern, beim Aufprall federt er kurz nach. Age in Sekunden seit dem Tod. Kind wählt die Fallrichtung;
	 * brennend rudert er erst 0,45 s wild mit den Armen, gefroren bleibt er steif und kippt als Ganzes.
	 */
	inline FPose Death(float Age, EDeath Kind = EDeath::Back)
	{
		const float Delay = Kind == EDeath::Burning ? 0.45f : 0.f;
		const float Flail = Kind == EDeath::Burning ? FMath::Clamp(1.f - Age / Delay, 0.f, 1.f) : 0.f;
		const float Fall0 = FMath::Max(Age - Delay, 0.f);
		const float T = FMath::Clamp(Fall0 / DeathFallTime, 0.f, 1.f);
		const float Ease = 1.f - FMath::Cube(1.f - T);                    // schnell hinein, weich am Boden
		const float After = FMath::Max(Fall0 - DeathFallTime, 0.f);
		const float Bounce = FMath::Exp(-After * 9.f) * FMath::Sin(After * 32.f) * 0.07f * (Kind == EDeath::Frozen ? 0.2f : 1.f);   // kurzes Nachfedern
		const float Fall = Ease + Bounce * (T >= 1.f ? 1.f : 0.f);
		const bool bStiff = Kind == EDeath::Frozen;

		FPose Pose;
		switch (Kind)
		{
		case EDeath::SideLeft:
			Pose[EBone::Pelvis] = Rx(82.f * Fall);
			Pose.PelvisOffset = FVector(-6.f * Fall, -34.f * Fall, -38.f * Ease);
			break;
		case EDeath::SideRight:
			Pose[EBone::Pelvis] = Rx(-82.f * Fall);
			Pose.PelvisOffset = FVector(-6.f * Fall, 34.f * Fall, -38.f * Ease);
			break;
		case EDeath::Forward:
			Pose[EBone::Pelvis] = Ry(88.f * Fall);
			Pose.PelvisOffset = FVector(34.f * Fall, 0.f, -38.f * Ease);
			break;
		default:
			Pose[EBone::Pelvis] = Ry(-88.f * Fall);
			Pose.PelvisOffset = FVector(-34.f * Fall, 0.f, -38.f * Ease);
			break;
		}
		const float Dir = Kind == EDeath::Forward ? -1.f : 1.f;   // beim Fall nach vorn biegt sich alles gegengleich
		const float Limp = bStiff ? 0.f : 1.f;
		Pose[EBone::Spine] = Ry(-6.f * Ease * Dir * Limp + (bStiff ? 14.f : 0.f));
		Pose[EBone::Chest] = Ry(-4.f * Ease * Dir * Limp);
		Pose[EBone::Neck] = Ry(-6.f * Ease * Dir * Limp);
		Pose[EBone::Head] = Ry(-18.f * Ease * Dir * Limp) * Rz(8.f * Ease * Limp);
		const float Wild = FMath::Sin(Age * 34.f) * Flail;
		SetArm(Pose, 1.f, (bStiff ? -40.f : 25.f * Ease) + 130.f * Wild, bStiff ? 40.f : 66.f - 54.f * Ease, bStiff ? 100.f : 18.f, 0.f);
		SetArm(Pose, -1.f, (bStiff ? -40.f : 25.f * Ease) - 130.f * Wild, bStiff ? 40.f : 66.f - 46.f * Ease, bStiff ? 100.f : 30.f, bStiff ? 0.f : -10.f);
		SetLeg(Pose, 1.f, (bStiff ? 0.f : 6.f * Ease) + 30.f * Wild, bStiff ? 10.f : 24.f * Ease, 0.f);
		SetLeg(Pose, -1.f, (bStiff ? 0.f : -4.f * Ease) - 30.f * Wild, bStiff ? 10.f : 18.f * Ease, 0.f);
		SetEars(Pose, -25.f * Ease * Limp + 30.f * Wild, -25.f * Ease * Limp - 30.f * Wild);
		SetSkirt(Pose, 35.f * Ease * Limp, -12.f * Ease * Limp, 14.f * Ease * Limp);
		Pose.PelvisOffset.Z += 5.f * FMath::Abs(Wild);   // beim Rudern hüpft er
		return Pose;
	}

	/**
	 * Treffer-Reaktion (additiv, Age in Sekunden bis HitReactDuration): der Oberkörper schlägt zurück, die Arme rudern,
	 * Kopf und Ohren schleudern (Kopftreffer: stärker). Strength: Tank 0.4, Standard 1, Speed 1.5.
	 */
	inline FPose HitReact(float Age, float Strength, bool bHead)
	{
		FPose Pose;
		if (Age < 0.f || Age >= LADuckAnim::HitReactDuration || Strength <= 0.f)
		{
			return Pose;
		}
		const float E = FMath::Exp(-Age * 9.f);
		const float W = FMath::Sin(Age * 38.f);
		Pose[EBone::Pelvis] = Ry(-6.f * Strength * E);
		Pose[EBone::Spine] = Ry(-14.f * Strength * E) * Rz(6.f * Strength * E * W);
		Pose[EBone::Chest] = Ry(-10.f * Strength * E);
		Pose[EBone::Head] = Ry(-(bHead ? 52.f : 20.f) * Strength * E) * Rx((bHead ? 24.f : 8.f) * Strength * E * W);
		Pose[EBone::UpperArmL] = Ry(40.f * Strength * E * W);
		Pose[EBone::UpperArmR] = Ry(-40.f * Strength * E * W);
		SetEars(Pose, 40.f * Strength * E * W + 20.f * Strength * E, -40.f * Strength * E * W + 20.f * Strength * E);
		Pose.PelvisOffset = FVector(-5.f * Strength * E, 0.f, 0.f);
		return Pose;
	}

	// ------------------------------------------------------------------------------------------------ Stile je Kobold-Art
	enum class EStyle : uint8 { Normal, Shield, Healer, Bomber, Captain, King };

	/** Alles, was der Stil über die Basis-Haltung legt: Weg-Anteil (0 steht, 1 geht), Angriffs-Anteil und die Angriffsphase. */
	struct FStyleContext
	{
		float Time = 0.f;
		float Walk = 0.f;
		float Attack = 0.f;
		float AttackPhase = 0.f;
		bool bFusing = false;
	};

	inline void BlendBone(FPose& Pose, EBone Bone, const FQuat& Target, float Weight)
	{
		Pose[Bone] = FQuat::Slerp(Pose[Bone], Target, FMath::Clamp(Weight, 0.f, 1.f)).GetNormalized();
	}

	/**
	 * Eigene Haltung je Art, über die Basis gelegt: Schildträger halten den Schild vor, Heiler heben pulsierend die Hände,
	 * Sprenger rennen in Panik mit hochgerissenen Armen (mit brennender Lunte ducken und zittern sie), der Hauptmann steht aufrecht und
	 * zeigt nach vorn, der König trägt die Brust raus, hält die Arme breit und brüllt beim Ausholen.
	 */
	inline FPose ApplyStyle(const FPose& Base, EStyle Style, const FStyleContext& C)
	{
		FPose Pose = Base;
		const float Idle = 1.f - C.Attack;
		switch (Style)
		{
		case EStyle::Shield:
		{
			// Linker Arm mit dem Schild nach vorn, beim Angriff stoesst er mit dem Schild zu
			const float Bash = FMath::Max(-AttackAxis(C.AttackPhase), 0.f) * C.Attack;
			FPose Guard = Base;
			SetArm(Guard, 1.f, -58.f - 40.f * Bash, 34.f, 72.f - 30.f * Bash, 0.f);
			for (const EBone Bone : { EBone::UpperArmL, EBone::LowerArmL, EBone::HandL })
			{
				BlendBone(Pose, Bone, Guard[Bone], 1.f);
			}
			Pose[EBone::Chest] = (Pose[EBone::Chest] * Ry(4.f * Bash)).GetNormalized();
			break;
		}
		case EStyle::Healer:
		{
			// Hände vor der Brust, pulsierend nach oben geöffnet; beim Gehen weniger
			const float Pulse = 0.5f + 0.5f * FMath::Sin(C.Time * 2.6f);
			FPose Cast = Base;
			SetArm(Cast, 1.f, -66.f - 34.f * Pulse, 38.f, 92.f - 24.f * Pulse, 10.f);
			SetArm(Cast, -1.f, -66.f - 34.f * Pulse, 38.f, 92.f - 24.f * Pulse, -10.f);
			const float W = Idle * FMath::Lerp(0.9f, 0.55f, C.Walk);
			for (const EBone Bone : { EBone::UpperArmL, EBone::LowerArmL, EBone::HandL, EBone::UpperArmR, EBone::LowerArmR, EBone::HandR })
			{
				BlendBone(Pose, Bone, Cast[Bone], W);
			}
			BlendBone(Pose, EBone::Head, Ry(-12.f + 4.f * Pulse) * Rz(6.f * FMath::Sin(C.Time * 1.3f)), W);
			break;
		}
		case EStyle::Bomber:
		{
			if (C.bFusing)
			{
				// Lunte brennt: ducken, die Bombe an die Brust druecken, zittern
				const float Shake = FMath::Sin(C.Time * 42.f);
				FPose Clutch = Base;
				SetArm(Clutch, 1.f, -52.f, 46.f, 118.f, 0.f);
				SetArm(Clutch, -1.f, -52.f, 46.f, 118.f, -20.f);
				for (const EBone Bone : { EBone::UpperArmL, EBone::LowerArmL, EBone::HandL, EBone::UpperArmR, EBone::LowerArmR, EBone::HandR })
				{
					BlendBone(Pose, Bone, Clutch[Bone], 1.f);
				}
				BlendBone(Pose, EBone::Spine, Ry(26.f) * Rz(4.f * Shake), 1.f);
				BlendBone(Pose, EBone::Head, Ry(14.f) * Rx(6.f * Shake), 1.f);
				Pose.PelvisOffset += FVector(0.f, 0.6f * Shake, -9.f);
			}
			else
			{
				// Panik beim Rennen: Arme hoch, flatternd
				const float Flap = FMath::Sin(C.Time * 14.f);
				FPose Panic = Base;
				SetArm(Panic, 1.f, -150.f + 22.f * Flap, 30.f, 24.f, 0.f);
				SetArm(Panic, -1.f, -150.f - 22.f * Flap, 30.f, 24.f, 0.f);
				for (const EBone Bone : { EBone::UpperArmL, EBone::LowerArmL, EBone::HandL, EBone::UpperArmR, EBone::LowerArmR, EBone::HandR })
				{
					BlendBone(Pose, Bone, Panic[Bone], C.Walk * Idle * 0.85f);
				}
				BlendBone(Pose, EBone::Head, Ry(-14.f) * Rz(10.f * Flap), C.Walk * Idle);
			}
			break;
		}
		case EStyle::Captain:
		{
			// Aufrecht; im Gehen zeigt der freie Arm von Zeit zu Zeit nach vorn ("Hinterher!")
			const float Point = FMath::SmoothStep(0.55f, 0.85f, FMath::Sin(C.Time * 0.9f)) * C.Walk * Idle;
			FPose Order = Base;
			SetArm(Order, 1.f, -86.f, 18.f, 4.f, 0.f);
			for (const EBone Bone : { EBone::UpperArmL, EBone::LowerArmL, EBone::HandL })
			{
				BlendBone(Pose, Bone, Order[Bone], Point);
			}
			BlendBone(Pose, EBone::Spine, Ry(2.f), 0.7f * Idle);
			BlendBone(Pose, EBone::Chest, Ry(-2.f), 0.7f * Idle);
			BlendBone(Pose, EBone::Head, Ry(-9.f), 0.5f * Idle);
			break;
		}
		case EStyle::King:
		{
			// Schwer und stolz: Brust raus, Arme breit, beim Stampfen federt das Becken tiefer; ausholen = brüllen
			const float Back = FMath::Max(AttackAxis(C.AttackPhase), 0.f) * C.Attack;
			BlendBone(Pose, EBone::Chest, Ry(-8.f - 10.f * Back), 0.8f);
			BlendBone(Pose, EBone::Neck, Ry(-4.f - 14.f * Back), 0.8f);
			BlendBone(Pose, EBone::Head, Ry(-14.f - 34.f * Back), 0.8f);
			Pose[EBone::UpperArmL] = (Pose[EBone::UpperArmL] * Rx(-14.f * Idle)).GetNormalized();
			Pose[EBone::UpperArmR] = (Pose[EBone::UpperArmR] * Rx(14.f * Idle)).GetNormalized();
			Pose.PelvisOffset.Z -= 3.f * C.Walk;
			break;
		}
		default:
			break;
		}
		return Pose;
	}

	/**
	 * Gangbild auf alle Kobolde: beim Anlaufen beugt sich der Körper vor, beim Bremsen lehnt er zurück (Accel -1..1), in Kurven
	 * dreht sich erst der Kopf, dann der Oberkörper in die Kurve (Turn -1..1, positiv = Rechtskurve). Mit Beute: geduckt,
	 * der freie Arm hält den Sack fest. Wirkt nur, wenn der Kobold nicht gerade angreift oder plündert (Busy 0..1).
	 */
	inline FPose AddGait(const FPose& Base, float Accel, float Turn, bool bCarrying, float Busy)
	{
		FPose Pose = Base;
		const float F = 1.f - FMath::Clamp(Busy, 0.f, 1.f);
		Pose[EBone::Spine] = (Pose[EBone::Spine] * Ry(8.f * Accel * F + (bCarrying ? 9.f : 0.f) * F) * Rz(-7.f * Turn * F)).GetNormalized();
		Pose[EBone::Chest] = (Pose[EBone::Chest] * Ry(5.f * Accel * F) * Rz(-5.f * Turn * F)).GetNormalized();
		Pose[EBone::Head] = (Pose[EBone::Head] * Ry(-4.f * Accel * F) * Rz(-12.f * Turn * F)).GetNormalized();
		Pose[EBone::Pelvis] = (Pose[EBone::Pelvis] * Rx(-4.f * Turn * F)).GetNormalized();
		// Ohren und Rock hinken hinterher: beim Anlaufen wehen sie zurueck, beim Bremsen schwingen sie vor, in Kurven spreizt sich der Rock
		Pose[EBone::EarL] = (Pose[EBone::EarL] * Rx(-16.f * Accel)).GetNormalized();
		Pose[EBone::EarR] = (Pose[EBone::EarR] * Rx(16.f * Accel)).GetNormalized();
		Pose[EBone::SkirtF] = (Pose[EBone::SkirtF] * Ry(-14.f * Accel)).GetNormalized();
		Pose[EBone::SkirtB] = (Pose[EBone::SkirtB] * Ry(14.f * Accel)).GetNormalized();
		Pose[EBone::SkirtL] = (Pose[EBone::SkirtL] * Rx(-9.f * FMath::Abs(Turn))).GetNormalized();
		Pose[EBone::SkirtR] = (Pose[EBone::SkirtR] * Rx(9.f * FMath::Abs(Turn))).GetNormalized();
		if (bCarrying)
		{
			FPose Hug = Base;
			SetArm(Hug, 1.f, -34.f, 50.f, 104.f, 0.f);
			for (const EBone Bone : { EBone::UpperArmL, EBone::LowerArmL, EBone::HandL })
			{
				BlendBone(Pose, Bone, Hug[Bone], 0.75f * F);
			}
			Pose.PelvisOffset.Z -= 1.5f * F;
		}
		return Pose;
	}

	/** Gefroren: steif und zusammengekauert, die Arme vor der Brust geballt, die Ohren flach, ein feines Zittern. */
	inline FPose Frozen(float Time)
	{
		FPose Pose = Idle(0.f);
		Pose[EBone::Spine] = Ry(20.f);
		Pose[EBone::Chest] = Ry(12.f);
		Pose[EBone::Neck] = Ry(6.f);
		Pose[EBone::Head] = Ry(8.f) * Rz(2.f * FMath::Sin(Time * 46.f));
		SetArm(Pose, 1.f, -42.f, 48.f, 112.f, 0.f);
		SetArm(Pose, -1.f, -44.f, 48.f, 112.f, -20.f);
		SetLeg(Pose, 1.f, -8.f, 22.f, -6.f);
		SetLeg(Pose, -1.f, -4.f, 22.f, -6.f);
		SetEars(Pose, -22.f, -22.f);
		SetSkirt(Pose, 0.f, 0.f, 0.f);
		Pose.PelvisOffset = FVector(0.f, 0.5f * FMath::Sin(Time * 52.f), -5.f);
		return Pose;
	}

	/** Betäubt: schwankt benommen, der Kopf kreist, die Arme baumeln, die Ohren hängen. */
	inline FPose Stunned(float Time)
	{
		const float W = Time * 5.f;
		FPose Pose = Idle(Time);
		Pose[EBone::Pelvis] = Rx(7.f * FMath::Sin(W)) * Rz(5.f * FMath::Cos(W * 0.5f));
		Pose[EBone::Spine] = Ry(12.f) * Rz(9.f * FMath::Sin(W + 0.6f));
		Pose[EBone::Head] = Ry(10.f + 8.f * FMath::Cos(W)) * Rz(26.f * FMath::Sin(W)) * Rx(12.f * FMath::Cos(W));
		SetArm(Pose, 1.f, 6.f * FMath::Sin(W), 72.f, 8.f, 0.f);
		SetArm(Pose, -1.f, -6.f * FMath::Sin(W), 70.f, 22.f, -20.f);
		SetLeg(Pose, 1.f, -6.f, 14.f, -4.f);
		SetLeg(Pose, -1.f, 4.f, 14.f, -4.f);
		SetEars(Pose, -18.f, -18.f);
		Pose.PelvisOffset = FVector(0.f, 1.6f * FMath::Sin(W), -4.f);
		return Pose;
	}
}
