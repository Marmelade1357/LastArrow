#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Enemies/LAKoboldRigMath.h"
#include "LAKoboldAnimInstance.generated.h"

/** Was der Kobold gerade tut; der Besitzer setzt es jeden Frame (nur Spiel-Thread). */
struct FLAKoboldRigInput
{
	float WalkPhase = 0.f;        // Doppelschritte, fortlaufend
	float Speed01 = 0.f;          // Tempo relativ zur Laufgeschwindigkeit
	bool bRun = false;            // Ansturm
	bool bAttacking = false;
	float AttackPhase = 0.f;      // 0..1 über ein Angriffsintervall
	bool bLooting = false;
	float LootTime = 0.f;
	float Time = 0.f;             // Weltzeit für das Stehen
	float HitAge = -1.f;
	float KnockAge = -1.f;        // Rückstoß-Clip läuft (Sekunden), sonst -1
	float HitStrength = 1.f;
	bool bHitHead = false;
	bool bRanged = false;         // Bogenschütze: Schussbewegung statt Keulenschlag
	bool bDead = false;           // tot: spielt nur noch die Todes-Pose
	float DeathAge = 0.f;
	FVector Tweaks = FVector::OneVector;   // Schrittweite, Armschwung, Hüpfen
	LAKoboldRig::EStyle Style = LAKoboldRig::EStyle::Normal;   // Haltung je Art
	float Accel01 = 0.f;          // -1 bremst, +1 läuft an
	float Turn01 = 0.f;           // -1 Linkskurve, +1 Rechtskurve
	bool bCarrying = false;       // trägt Beute
	bool bFrozen = false;
	bool bStunned = false;
	bool bFusing = false;         // Lunte brennt
	LAKoboldRig::EDeath DeathKind = LAKoboldRig::EDeath::Back;
	bool bThrower = false;        // Fernkämpfer ohne Bogen (Zauberer, Spucker): wirft statt zu spannen
	bool bCarried = false;        // hängt am Vogel: gleitet
	float AirTime = -1.f;         // >= 0: fällt seit so vielen Sekunden
	float LandAge = -1.f;         // >= 0: ist so lange vor kurzem gelandet
	int32 DeathClip = 0;          // 0 oder 1: welcher der beiden Rueckwaertsstuerze aus der Animationsdatei
};

/**
 * Animation des Kobold-Skeletts ohne Animation-Blueprint: Die Haltung kommt aus LAKoboldRig (reine Funktionen) und wird
 * zwischen Stehen, Gehen/Rennen, Keulenschlag und Plündern weich überblendet; die Treffer-Reaktion kommt additiv dazu.
 */
UCLASS(Transient)
class LASTARROW_API ULAKoboldAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	FLAKoboldRigInput Input;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};
