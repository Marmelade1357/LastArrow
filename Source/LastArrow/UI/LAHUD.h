#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "UI/LACrosshairMath.h"
#include "Combat/LADamageTypes.h"
#include "LAHUD.generated.h"

class ULABowComponent;
class ALAPlayerCharacter;
class ALATreasureVault;

/** Fadenkreuz, Treffermarker, Schadenszahlen und die Goldanzeige der Schatzkammer. */
UCLASS()
class LASTARROW_API ALAHUD : public AHUD
{
	GENERATED_BODY()

public:
	/**
	 * Händler (Taste R am Stand): Der Händler verkauft nur noch Türme. Das Turmkommando schaltet die Kamera in die Vogelperspektive über die
	 * Turmplätze; dort wird gebaut, verbessert und verkauft. Zweimal drücken schließt es.
	 */
	void ToggleShop(bool bForce = false);
	void CloseShop();
	/** Waffenhändler (Taste H am Stand in der Burg): Waffen kaufen, ausbauen und verkaufen. Zweimal drücken schließt. */
	void ToggleWeaponShop();
	/** Wird im Codefeld des Waffenhändlers getippt? Dann gelten Spieltasten nicht. */
	bool IsShopTyping() const;
	bool IsShopOpen() const { return ShopScreen != nullptr || IsTowerOpen(); }

	/** Turmkommando öffnen oder schließen (Taste T wie R, nur in der Nähe des Händlers). */
	void ToggleTower(bool bForce = false);
	void CloseTower();
	bool IsTowerOpen() const { return TowerScreen != nullptr || CommandScreen != nullptr; }
	/** Einen Turmplatz im Turmkommando auswählen (öffnet das Fenster mit den Aktionen). */
	void SelectTowerSite(class ALATowerSite* Site);

	/** Pausenmenü (Esc oder P): öffnen, schließen, oder je nach Lage eine offene Ansicht schließen. */
	void HandleEscape();
	void OpenPause(int32 SettingsTab = -1);
	void ClosePause();
	bool IsPauseOpen() const { return PauseScreen != nullptr; }

	virtual void DrawHUD() override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	FLACrosshairSettings Crosshair;

	UFUNCTION() void HandleHitConfirmed(const FLAHitInfo& HitInfo);
	UFUNCTION() void HandleGoldChanged(int32 NewGold, int32 Delta);
	UFUNCTION() void HandleHeartChanged(float NewHeart, float Delta);

private:
	struct FNumber
	{
		FLAHitInfo Hit;
		float Age = 0.f;
	};

	void DrawHitMarker(float CenterX, float CenterY);
	void DrawDamageNumbers(float DeltaSeconds);
	void DrawGoldBar();
	/** Welle, übrige Gegner, Countdown und die Upgrades des Runs (Architektur 8). */
	void DrawRunStatus();
	void DrawGateBars();
	/** Oben links: Übersicht aller Tore mit Lebensbalken; ein Tor blinkt rot, solange es angegriffen wird. */
	void DrawGateOverview();
	float TowerPromptTime = 0.f;
	/** Ladehinweis: beim ersten Start baut die Grafikkarte erst viele Shader, dabei bliebe das Bild lange schwarz. */
	void ShowLoadingOverlay();
	void UpdateLoadingOverlay();
	TSharedPtr<class SWidget> LoadingOverlay;
	double LoadingStart = 0.0;
	double LastFrameTime = 0.0;
	int32 LoadingFrames = 0;
	int32 SmoothFrames = 0;   // wie lange der Händler-Hinweis schon lief (er zeigt sich nur am Anfang)
	void DrawTowerPrompt();
	/** Bogenhilfen (Architektur 7.16): Spannungsstufen, Entfernungsmarken, Flugbahn, Vorhalt, Köcher, Pfeilarten, Wertetafel. */
	void DrawChargeStages(float CenterX, float CenterY, const ULABowComponent& Bow);
	void DrawRangeMarks(const ULABowComponent& Bow, float CenterX);
	void DrawTrajectory(const ULABowComponent& Bow);
	void DrawLeadMarker(const ULABowComponent& Bow);
	void DrawQuiver(const ULABowComponent& Bow);
	void DrawStatsPanel(const ULABowComponent& Bow, int32 AimAssistMode);

	UPROPERTY(Transient) TObjectPtr<class ULARunScreenWidget> RunScreen;
	UPROPERTY(Transient) TObjectPtr<class ULAMenuWidget> MenuScreen;
	UPROPERTY(Transient) TObjectPtr<class ULAShopWidget> ShopScreen;
	UPROPERTY(Transient) TObjectPtr<class ULAPauseWidget> PauseScreen;
	UPROPERTY(Transient) TObjectPtr<class ULATowerWidget> TowerScreen;
	UPROPERTY(Transient) TObjectPtr<class ULATowerCommandWidget> CommandScreen;
	UPROPERTY(Transient) TWeakObjectPtr<class ACameraActor> TowerCamera;
	FTimerHandle TowerCameraTimer;
	void OpenTowerCommand(class ALATowerSite* Preselect);
	UPROPERTY(Transient) TObjectPtr<class ULARouteWidget> RouteScreen;
	// Wellen-Titel und Gegnerbalken (nur Anzeige)
	int32 BannerStep = -1;
	int32 SeenChapter = 0;         // Kapitel, für das Banner beim Gebietswechsel
	int32 SeenStage = 0;           // Burgstufe, für das Banner beim Ausbau
	float StageBannerStart = -100.f;
	bool bStageBannerPending = false;   // Banner wartet, bis die Kartenwahl nach dem Boss vorbei ist
	/** Namen der Eigenschaften über den Köpfen der Kobolde (Flink, Gepanzert, ...). */
	void DrawAffixLabels();
	bool bBannerWasWave = false;
	float BannerStart = -100.f;
	int32 WaveTotal = 0;

	TWeakObjectPtr<ALATreasureVault> BoundVault;
	float ShownGold = -1.f;
	float GoldFlashAge = 1000.f;
	float ShownHeart = -1.f;
	float HeartFlashAge = 1000.f;
	float HeartFlashDelta = 0.f;
	int32 GoldFlashDelta = 0;
	float HudTime = 0.f;

	TWeakObjectPtr<ULABowComponent> BoundBow;

	FLAHitInfo MarkerHit;
	float MarkerAge = 1000.f;
	static constexpr float MarkerDuration = 0.25f;

	TArray<FNumber> Numbers;
};
