#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Weapons/LABowViewMath.h"
#include "LABowViewComponent.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

struct FLABowViewInput
{
	float Charge = 0.f;
	bool bCharging = false;
	bool bAiming = false;
	bool bSprinting = false;
	/** Tempo am Boden relativ zum Sprint-Tempo, 0..1 (0 in der Luft). */
	float Speed01 = 0.f;
};

/**
 * Sichtbarer Bogen mit Sehne und aufgelegtem Pfeil (Architektur 7.2). Nur der lokale Spieler sieht ihn,
 * der Charakter ruft UpdateView nur dort auf. Fehlen die Mesh-Assets, bleibt alles unsichtbar.
 */
UCLASS(ClassGroup = (LastArrow), meta = (BlueprintSpawnableComponent))
class LASTARROW_API ULABowViewComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	ULABowViewComponent();

	/**
	 * Die Mesh-Teile erzeugt der Charakter in seinem Konstruktor (Komponenten dürfen im Konstruktor einer
	 * anderen Komponente nicht angelegt werden, sonst passen Blueprint-Instanzen nicht zur Vorlage).
	 * Diese Komponente findet sie in BeginPlay über ihre Namen.
	 */
	static const FName BowMeshName;
	static const FName StringUpperName;
	static const FName StringLowerName;
	static const FName ArrowMeshName;
	static const FName LimbUpperName;
	static const FName LimbLowerName;
	static const FName MagMeshName;

	/** Gemeinsame Einstellungen eines Mesh-Teils (keine Kollision, nur der Besitzer sieht es). */
	static void SetupPart(UStaticMeshComponent* Part);

	UStaticMeshComponent* GetBowMesh() const { return BowMesh; }
	/** Schaltet zwischen Bogen und Armbrust um (nur die Anzeige). Die Armbrust schwebt frei vor der Kamera, ohne Hände. */
	void SetCrossbow(bool bOn);
	bool IsCrossbow() const { return bCrossbow; }
	/** Zeigt das Sturmgewehr (frei schwebend, ohne Hände): Rückstoß, Hülsenauswurf und Nachladen mit Magazinwechsel. */
	void SetRifle(bool bOn);
	bool IsRifle() const { return bRifle; }
	/** Das Magazin ist leer: Nachladeanimation für diese Zeit (Magazin raus, neues rein, Verschluss). */
	void NotifyReload(float Seconds);
	/** Zeigt die Muskete (frei schwebend): mächtiger Rückstoß, Pulverrauch, Nachladen mit dem Ladestock. */
	void SetMusket(bool bOn);
	bool IsMusket() const { return bMusket; }

	void UpdateView(float DeltaSeconds, const FLABowViewInput& InInput);
	/** Kurzer Ruck nach unten beim Landen. */
	void NotifyLanded() { LandKick = 1.f; }
	/** Der Bogen wurde abgeschossen: Rückschlag und Mindest-Haltezeit oben. */
	void NotifyFired(float Charge);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> BowMesh;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> StringUpper;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> StringLower;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> ArrowMesh;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> LimbUpper;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> LimbLower;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> MagMesh;

	UPROPERTY(EditDefaultsOnly, Category = "BowView") TSoftObjectPtr<UStaticMesh> BowMeshAsset;
	UPROPERTY(EditDefaultsOnly, Category = "BowView") TSoftObjectPtr<UStaticMesh> StringMeshAsset;
	UPROPERTY(EditDefaultsOnly, Category = "BowView") TSoftObjectPtr<UStaticMesh> ArrowMeshAsset;

	/** Höhe des Sehnen-Meshes in Einheiten (SM_LABowString ist 100 hoch). */
	UPROPERTY(EditDefaultsOnly, Category = "BowView", meta = (ClampMin = "1")) float StringMeshHeight = 100.f;
	UPROPERTY(EditDefaultsOnly, Category = "BowView", meta = (ClampMin = "0.01")) float StringReleaseTime = 0.08f;

	FLABowShape Shape;
	FLABowPoseSettings PoseSettings;

private:
	void ApplyMeshes();
	/** Setzt Bogenkörper, Wurfarme und Form: der Tripo-Bogen (Art/Tripo/Bow), sonst der selbstgebaute. */
	void ApplyBowLook();
	void PlaceString(UStaticMeshComponent* Component, const FVector& TipLocal, const FVector& NockLocal) const;

	float Pull = 0.f;
	float AimAlpha = 0.f;
	float SprintAlpha = 0.f;
	float BobPhase = 0.f;
	float LandKick = 0.f;
	float Time = 0.f;
	/** Feder: 0 = Bogen unten in Ruhe, 1 = oben in Schussposition (schwingt kurz darüber). */
	float Raise = 0.f;
	float RaiseVelocity = 0.f;
	float Recoil = 0.f;
	float RecoilVelocity = 0.f;
	float RaiseHold = 0.f;
	/** Sekunden seit dem letzten Schuss: die Sehne schwingt danach nach. */
	float FireAge = 100.f;
	/** 0 = Pfeil noch nicht aufgelegt, 1 = aufgelegt: beim Spannen gleitet er kurz von unten an die Sehne. */
	float NockAlpha = 0.f;

	bool bCrossbow = false;
	bool bRifle = false;
	bool bMusket = false;
	void UpdateMusket(float Dt, const FLABowViewInput& Input);
	void SpawnSmoke();
	bool bRamSoundOut = false;
	bool bRamSoundJab = false;
	bool bRamSoundSeat = false;
	void UseBowStyle();
	void UpdateRifle(float Dt, const FLABowViewInput& Input);
	void EjectShell();
	void DropMagazine();
	float ReloadAge = 100.f;
	float ReloadTime = 0.f;
	bool bMagDropped = false;
	bool bMagInSound = false;
	bool bBoltSound = false;
	/** Der Bogen aus Tripo: obere und untere Wurfarme sind eigene Teile mit Gelenk (nicht gespiegelt). */
	bool bTripoBow = false;
	/** So lange dauert die Nachlade-Rolle der Armbrust nach einem Schuss. */
	static constexpr float CrossbowReloadTime = 1.15f;
	void UpdateCrossbow(float Dt, const FLABowViewInput& Input);
};
