#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "GameFramework/Character.h"
#include "Combat/LADamageTypes.h"
#include "LAPlayerCharacter.generated.h"

class UCameraComponent;
class UStaticMeshComponent;
class UInputAction;
class UInputMappingContext;
class ULABowComponent;
class ULALoadoutComponent;
class ULABowViewComponent;
struct FInputActionValue;

/**
 * Der König in der Ego-Perspektive. Bewegung, Zielen, Sprinten und der Bogen.
 * Input Actions werden im Blueprint (BP_LAPlayerCharacter) zugewiesen.
 */
DECLARE_MULTICAST_DELEGATE_TwoParams(FLAOnRunSaved, bool, const FString&);

UCLASS()
class LASTARROW_API ALAPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ALAPlayerCharacter(const FObjectInitializer& ObjectInitializer);

	virtual void Tick(float DeltaSeconds) override;
	FLAOnRunSaved OnRunSaved;
	/** Übernimmt Blickfeld und Bewegungsunschärfe aus den Einstellungen sofort (auch wenn das Spiel pausiert). */
	void ApplyViewSettings();
	double LastUnstuckTime = -1000.0;
	FTransform StartTransform;   // Startpunkt, an den Unstuck zurückstellt
	/** Aktuell gültige Taste einer umlegbaren Aktion (eigene Wahl oder Standard, für das Einstellungsmenü). */
	FKey GetBoundKey(FName Id) const;
	virtual bool CanJumpInternal_Implementation() const override;

	UFUNCTION(BlueprintPure, Category = "Player") ULABowComponent* GetBow() const { return Bow; }
	UFUNCTION(BlueprintPure, Category = "Player") ULALoadoutComponent* GetLoadout() const { return Loadout; }

	/** Entwickler-Befehle: Pfeil (z. B. "GiveArrow Chain") oder Upgrade ("GiveUpgrade Damage") in den Run geben. */
	UFUNCTION(Exec) void GiveArrow(const FString& Name);
	UFUNCTION(Exec) void GiveUpgrade(const FString& Name);
	UFUNCTION(Server, Reliable) void Server_GiveAsset(const FString& Kind, const FString& Name);

	/** Oberfläche des Runs (Architektur 8): Karte wählen oder kaufen, Shop verlassen, Vorbereitung überspringen. */
	UFUNCTION(Server, Reliable) void Server_ChooseOffer(int32 OfferIndex, int32 ReplaceSlot);
	UFUNCTION(Server, Reliable) void Server_ContinueShop();
	/** Weltzeit, zu der der Spieler zuletzt gegen das Schild des Feindes gelaufen ist (für die Anzeige). */
	float GetShieldHitTime() const { return ShieldHitTime; }
	UFUNCTION(Server, Reliable) void Server_SkipPrep();
	UFUNCTION(Server, Reliable) void Server_ShopBuy(int32 Index, int32 ReplaceSlot);
	UFUNCTION(Server, Reliable) void Server_ShopReroll();
	UFUNCTION(Server, Reliable) void Server_ChooseRoute(bool bHard);
	UFUNCTION(Server, Reliable) void Server_RerollOffer(int32 Index);
	/** Entwicklerbefehle (nur in Nicht-Shipping-Builds; Konsole mit der Taste links neben der 1): 0 Gold geben, 1 Kapitel springen, 2 Schritt überspringen, 3 nächstes Kapitel. */
	UFUNCTION(Server, Reliable) void Server_DevCommand(int32 Command, int32 Value);
	UFUNCTION(Exec) void LAGold(int32 Amount = 1000);
	/** Konsole: kauft eine Goldmine (bis 3) für Gold aus der Schatzkammer; Preis 300, 500, 700. */
	UFUNCTION(Exec) void LABuyMine();
	/** Zeigt die Armbrust statt des Bogens (nur die Anzeige, Entwicklung): LACrossbow 1 oder 0. */
	UFUNCTION(Exec) void LACrossbow(int32 On = 1);
	/** Scherz: gibt dir das Sturmgewehr (nur über diesen Befehl, nicht beim Waffenhändler). Es schießt Kugeln statt Pfeile. */
	UFUNCTION(Exec) void LARifle();
	UFUNCTION(Server, Reliable) void Server_GiveRifle();
	/** Geheimcode am Waffenhändler (auch im fertigen Spiel): schaltet Scherz-Waffen frei. Der Server prüft den Code. */
	UFUNCTION(Server, Reliable) void Server_RedeemCode(const FString& Code);
	/** Entwicklung: setzt die Lebenspunkte von Tor Nr (1 = links) auf Prozent; 0 zerstört es. */
	UFUNCTION(Exec) void LAGateTest(int32 Number, float Percent);
	/** Entwicklung: repariert Tor Nr wie im Turmkommando (kostet Gold). */
	UFUNCTION(Exec) void LARepairGate(int32 Number);
	UFUNCTION(Server, Reliable) void Server_GateDev(int32 Number, float Percent, bool bRepair);
	UFUNCTION(Exec) void LAChapter(int32 Number);
	UFUNCTION(Exec) void LANextChapter();
	UFUNCTION(Exec) void LASkipWave();
	UFUNCTION(Server, Reliable) void Server_ShopSell(bool bArrow, int32 Index);
	/** Waffenhändler am Stand: kaufen (Nummer im Sortiment, ReplaceSlot bei vollen Plätzen), ausbauen, verkaufen. */
	UFUNCTION(Server, Reliable) void Server_WeaponBuy(int32 CatalogIndex, int32 ReplaceSlot);
	UFUNCTION(Server, Reliable) void Server_WeaponUpgrade(int32 Slot);
	UFUNCTION(Server, Reliable) void Server_WeaponSell(int32 Slot);
	UFUNCTION(Server, Reliable) void Server_StartGame(int32 Area);
	/** Pausenmenü: aktuellen Run speichern / Hauptmenü: gespeicherten Run fortsetzen. */
	UFUNCTION(Server, Reliable) void Server_SaveRun();
	UFUNCTION(Server, Reliable) void Server_BuyMine();
	UFUNCTION(Client, Reliable) void Client_Say(const FString& Text);
	/** Pausenmenü "Festgesessen": setzt die Spielfigur zurück an den Startpunkt in der Burg (nichts sonst ändert sich). */
	UFUNCTION(Server, Reliable) void Server_Unstuck();
	/** Turmkommando: ein Tor gegen Gold reparieren oder wieder aufbauen. */
	UFUNCTION(Server, Reliable) void Server_RepairGate(class ALADefenseStructure* Gate);
	/** Goldsenken im Turmkommando: 0 Herz heilen, 1 Herz ausbauen, 2 Tore verstärken. */
	UFUNCTION(Server, Reliable) void Server_CastleUpgrade(uint8 Kind);
	UFUNCTION(Server, Reliable) void Server_ResumeRun();
	/** Antwort an den Spieler: Text für die Meldung im Pausenmenü. */
	UFUNCTION(Client, Reliable) void Client_RunSaved(bool bOk, const FString& Summary);
	/** Turmplatz bedienen (ELATowerAction als Zahl): bauen, verbessern, Ziel wechseln, verkaufen. Der Server prüft Abstand und Gold. */
	UFUNCTION(Server, Reliable) void Server_TowerAction(class ALATowerSite* Site, uint8 Action);
	UFUNCTION(BlueprintPure, Category = "Player") UCameraComponent* GetFirstPersonCamera() const { return Camera; }

	/** Zielhilfe: 0 aus, 1 Flugbahn und Entfernungsmarken, 2 zusätzlich Vorhalt-Markierung am Ziel. Taste G schaltet durch. */
	UFUNCTION(BlueprintPure, Category = "Player") int32 GetAimAssistMode() const { return AimAssistMode; }
	/** Tab gehalten: Bogenwerte anzeigen. */
	UFUNCTION(BlueprintPure, Category = "Player") bool IsStatsPanelOpen() const { return bStatsPanel; }

protected:
	virtual void BeginPlay() override;
	UFUNCTION() void HandleLoadoutChanged();
	virtual void Landed(const FHitResult& Hit) override;
	virtual void NotifyControllerChanged() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player") TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player") TObjectPtr<ULABowViewComponent> BowView;
	UPROPERTY(VisibleAnywhere, Category = "Player") TObjectPtr<UStaticMeshComponent> BowMeshPart;
	UPROPERTY(VisibleAnywhere, Category = "Player") TObjectPtr<UStaticMeshComponent> BowStringUpperPart;
	UPROPERTY(VisibleAnywhere, Category = "Player") TObjectPtr<UStaticMeshComponent> BowStringLowerPart;
	UPROPERTY(VisibleAnywhere, Category = "Player") TObjectPtr<UStaticMeshComponent> BowArrowPart;
	UPROPERTY(VisibleAnywhere, Category = "Player") TObjectPtr<UStaticMeshComponent> BowLimbUpperPart;
	UPROPERTY(VisibleAnywhere, Category = "Player") TObjectPtr<UStaticMeshComponent> BowLimbLowerPart;
	UPROPERTY(VisibleAnywhere, Category = "Player") TObjectPtr<UStaticMeshComponent> BowMagPart;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player") TObjectPtr<ULABowComponent> Bow;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player") TObjectPtr<ULALoadoutComponent> Loadout;
	UPROPERTY() TObjectPtr<class ULABotComponent> Bot;

	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputMappingContext> DefaultMappingContext;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> MoveAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> LookAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> JumpAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> FireAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> AimAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> SprintAction;

	/** Leertaste gehalten = direkt nach der Landung wieder abspringen. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement") bool bAutoHop = true;
	/** So lange vor der Landung gedrückt zählt der Sprung noch. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement", meta = (ClampMin = "0")) float JumpBufferTime = 0.1f;

	UPROPERTY(EditDefaultsOnly, Category = "Camera") float DefaultFOV = 90.f;
	UPROPERTY(EditDefaultsOnly, Category = "Camera") float AimFOV = 70.f;
	/** Zusätzlicher Zoom bei voller Spannung (Grad). */
	UPROPERTY(EditDefaultsOnly, Category = "Camera") float ChargeZoom = 9.f;
	UPROPERTY(EditDefaultsOnly, Category = "Camera") float FOVInterpSpeed = 12.f;
	UPROPERTY(EditDefaultsOnly, Category = "Camera") float AimSensitivity = 0.7f;

private:
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void FirePressed();
	void FireReleased();
	void AimPressed();
	void AimReleased();
	void SprintPressed();
	void SprintReleased();

	UFUNCTION() void HandleBowFired(float Charge, bool bFullCharge);
	UFUNCTION() void HandleHitConfirmed(const FLAHitInfo& Info);

	// Pfeilart (1 bis 4, Q und E, Mausrad), Zielhilfe (G), Wertetafel (Tab): feste Tasten ohne Input-Assets
	void SkipPrepPressed();
	float ShieldHitTime = -100.f;
	void ShopKeyPressed();
	void WeaponsKeyPressed();
	bool IsTypingInShop() const;
	/** Zeigt die gewählte Waffe in der Hand (Bogen oder Armbrust). */
	UFUNCTION() void UpdateWeaponView();
	UFUNCTION() void HandleKindChanged(int32 Kind) { UpdateWeaponView(); }
	UFUNCTION() void HandleReloadStarted(float Seconds);
	void PausePressed();
	void TowerKeyPressed();
	/** Ein Fenster ist offen: Spielfigur und Bogen reagieren nicht auf Tasten und Maus. */
	bool IsUiBlocking() const;
	bool bWasUiBlocking = false;
	FVector LastSafeLocation = FVector::ZeroVector;
	bool bHasSafeLocation = false;
	void BindKeys();
	void ApplyMappings();
	const UInputAction* ActionFor(FName Id) const;

	TWeakObjectPtr<UInputComponent> BoundInput;
	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> ActiveContext;
	int32 AppliedKeyRevision = -1;
	void SelectKind0();
	void SelectKind1();
	void SelectKind2();
	void SelectKind3();
	void NextKind();
	void PreviousKind();
	void ApplyMetaProfile();
	void CycleAimAssist() { AimAssistMode = (AimAssistMode + 1) % (FParse::Param(FCommandLine::Get(), TEXT("LAAimDebug")) ? 3 : 2); }
	void StatsPanelPressed() { bStatsPanel = true; }
	void StatsPanelReleased() { bStatsPanel = false; }
	void JumpPressed();
	void JumpReleased();

	bool bWantsSprint = false;
	int32 AimAssistMode = 1;
	bool bStatsPanel = false;
	// Kamera-Ruck beim Schuss (Federn, Architektur 7.4)
	float KickPitch = 0.f;
	float KickPitchVelocity = 0.f;
	float KickFov = 0.f;
	float KickFovVelocity = 0.f;

	bool bJumpHeld = false;
	double JumpPressedTime = -1000.0;
};
