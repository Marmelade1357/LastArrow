#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "Run/LARunTypes.h"
#include "LAGameState.generated.h"

class ULAArrowDefinition;
class ALATreasureVault;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FLAOnRunOver);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FLAOnRunStateChanged);

/** Zustand des laufenden Runs, für alle Spieler repliziert. */
UCLASS()
class LASTARROW_API ALAGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "Run") ALATreasureVault* GetVault() const { return Vault; }
	UFUNCTION(BlueprintPure, Category = "Run") int32 GetCurrentWave() const { return CurrentWave; }
	UFUNCTION(BlueprintPure, Category = "Run") bool IsRunOver() const { return bRunOver; }

	// Ablauf des Runs (Architektur 8): wird vom RunDirector gesetzt und ist überall sichtbar
	UFUNCTION(BlueprintPure, Category = "Run") ELARunPhase GetRunPhase() const { return RunPhase; }
	UFUNCTION(BlueprintPure, Category = "Run") int32 GetStepIndex() const { return StepIndex; }
	UFUNCTION(BlueprintPure, Category = "Run") int32 GetStepCount() const { return StepCount; }
	UFUNCTION(BlueprintPure, Category = "Run") int32 GetEnemiesRemaining() const { return EnemiesRemaining; }
	UFUNCTION(BlueprintPure, Category = "Run") const FString& GetStepTitle() const { return StepTitle; }
	/** Weltzeit (Server), zu der die Vorbereitung endet; 0 = kein Countdown. */
	UFUNCTION(BlueprintPure, Category = "Run") double GetPhaseEndTime() const { return PhaseEndTime; }
	UFUNCTION(BlueprintPure, Category = "Run") const TArray<FLAOffer>& GetOffers() const { return Offers; }
	UFUNCTION(BlueprintPure, Category = "Run") float GetKillGoldScale() const { return KillGoldScale; }
	UFUNCTION(BlueprintPure, Category = "Run") int32 GetRunKills() const { return RunKills; }
	UFUNCTION(BlueprintPure, Category = "Run") int32 GetShopReserve() const { return ShopReserve; }
	/** Waren des Händlers im Burghof (jederzeit kaufbar) und was das nächste Erneuern kostet. */
	UFUNCTION(BlueprintPure, Category = "Run") const TArray<FLAOffer>& GetShopOffers() const { return ShopOffers; }
	UFUNCTION(BlueprintPure, Category = "Run") int32 GetShopRerollCost() const { return ShopRerollCost; }
	UFUNCTION(BlueprintPure, Category = "Run") bool IsRoutePending() const { return bRoutePending; }
	/** Das Schild des Feindes ist offen: Pfeile gehen hindurch (Elite- und Bosswellen, zu Beginn). */
	UFUNCTION(BlueprintPure, Category = "Run") bool IsShieldOpen() const { return bShieldOpen; }
	UFUNCTION(BlueprintPure, Category = "Run") ELAWeather GetWeather() const { return Weather; }
	/** Gebiet des laufenden Runs (vom Server beim Start gesetzt, überall sichtbar). */
	UFUNCTION(BlueprintPure, Category = "Run") ELAArea GetArea() const { return Area; }
	void SetArea(ELAArea InArea);
	/** Ausbaustufe der Burg (0 = drei Tore, 1 = fünf, 2 = sieben) und wie viele Bosse bisher gefallen sind (Architektur 8.26). */
	UFUNCTION(BlueprintPure, Category = "Run") int32 GetStage() const { return Stage; }
	UFUNCTION(BlueprintPure, Category = "Run") int32 GetChapter() const { return Chapter; }
	void SetStage(int32 InStage, int32 InChapter);
	UFUNCTION(BlueprintPure, Category = "Run") bool IsRouteHard() const { return bRouteHard; }
	const FString& GetRouteEasyText() const { return RouteEasyText; }
	const FString& GetRouteHardText() const { return RouteHardText; }
	UFUNCTION(BlueprintPure, Category = "Run") bool IsOfferShop() const { return RunPhase == ELARunPhase::Shop; }
	/** Hauptmenü offen: der Run wartet auf "Spiel starten". */
	UFUNCTION(BlueprintPure, Category = "Run") bool IsMenuOpen() const { return bMenuOpen; }
	void SetMenuOpen(bool bOpen);

	/** Nur Server (RunDirector). */
	void SetRunState(ELARunPhase Phase, int32 InStepIndex, int32 InStepCount, int32 InWave, const FString& InTitle, double InPhaseEnd);
	void SetEnemiesRemaining(int32 Count);
	void SetKillGoldScale(float Scale) { if (HasAuthority()) { KillGoldScale = Scale; } }
	void AddKill() { if (HasAuthority()) { ++RunKills; } }
	void SetShopReserve(int32 Reserve) { if (HasAuthority()) { ShopReserve = Reserve; } }
	/** Stufen der Goldsenken im Turmkommando (Herz ausbauen, Tore verstärken). */
	UFUNCTION(BlueprintPure, Category = "Run") int32 GetHeartLevel() const { return HeartLevel; }
	UFUNCTION(BlueprintPure, Category = "Run") int32 GetGateLevel() const { return GateLevel; }
	void SetCastleLevels(int32 InHeart, int32 InGate) { if (HasAuthority()) { HeartLevel = InHeart; GateLevel = InGate; } }
	void SetOffers(const TArray<FLAOffer>& NewOffers);
	void MarkShopSold(int32 Index);
	void SetShieldOpen(bool bOpen);
	void SetWeather(ELAWeather InWeather);
	/** Routenwahl vor einer normalen Welle: offen? gewählt? Beschreibungen beider Wege. */
	void SetRoute(bool bPending, bool bHard, const FString& EasyText, const FString& HardText);
	void ReplaceOffer(int32 Index, const FLAOffer& Offer);
	/** Preisregeln des Händlers, damit Clients dieselben Verkaufspreise anzeigen wie der Server rechnet. */
	void SetShopRules(const float* RarityPriceMul, int32 Count, float SellRatio);
	/** Verkaufswert eines Pfeils oder Upgrades (0 = nicht verkäuflich). */
	int32 GetSellPrice(const UObject* Item) const;
	/** Verkaufspreis einer Waffe beim Waffenhändler: der Anteil von Kaufpreis plus bezahltem Ausbau. */
	int32 GetWeaponSellPrice(const ULAArrowDefinition* Weapon, int32 Level) const;
	void SetShopOffers(const TArray<FLAOffer>& NewOffers, int32 RerollCost);
	void MarkOfferSold(int32 Index);

	UPROPERTY(BlueprintAssignable, Category = "Run") FLAOnRunStateChanged OnRunStateChanged;

	/** Nur Server. */
	void SetVault(ALATreasureVault* InVault) { Vault = InVault; }
	void SetCurrentWave(int32 Wave) { CurrentWave = Wave; }
	void SetRunOver();

	UPROPERTY(BlueprintAssignable, Category = "Run") FLAOnRunOver OnRunOver;

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(Replicated) TObjectPtr<ALATreasureVault> Vault;
	UPROPERTY(Replicated) int32 CurrentWave = 0;
	UPROPERTY(ReplicatedUsing = OnRep_RunState) ELARunPhase RunPhase = ELARunPhase::Prep;
	UPROPERTY(ReplicatedUsing = OnRep_RunState) int32 StepIndex = 0;
	UPROPERTY(ReplicatedUsing = OnRep_RunState) int32 StepCount = 0;
	UPROPERTY(Replicated) int32 EnemiesRemaining = 0;
	UPROPERTY(Replicated) int32 ShopReserve = 0;
	UPROPERTY(Replicated) int32 HeartLevel = 0;
	UPROPERTY(Replicated) int32 GateLevel = 0;
	UPROPERTY(Replicated) int32 RunKills = 0;
	UPROPERTY(Replicated) float KillGoldScale = 1.f;
	UPROPERTY(ReplicatedUsing = OnRep_RunState) FString StepTitle;
	UPROPERTY(ReplicatedUsing = OnRep_RunState) double PhaseEndTime = 0.0;
	UPROPERTY(ReplicatedUsing = OnRep_RunState) TArray<FLAOffer> Offers;
	UPROPERTY(ReplicatedUsing = OnRep_RunState) TArray<FLAOffer> ShopOffers;
	UPROPERTY(ReplicatedUsing = OnRep_RunState) int32 ShopRerollCost = 0;
	UPROPERTY(Replicated) TArray<float> ShopPriceMul;
	UPROPERTY(Replicated) float ShopSellRatio = 0.5f;
	UPROPERTY(Replicated) bool bShieldOpen = false;
	UPROPERTY(Replicated) ELAWeather Weather = ELAWeather::Clear;
	UPROPERTY(Replicated) ELAArea Area = ELAArea::Forest;
	UPROPERTY(Replicated) int32 Stage = 0;
	UPROPERTY(Replicated) int32 Chapter = 0;
	UPROPERTY(ReplicatedUsing = OnRep_RunState) bool bRoutePending = false;
	UPROPERTY(ReplicatedUsing = OnRep_RunState) bool bRouteHard = false;
	UPROPERTY(ReplicatedUsing = OnRep_RunState) FString RouteEasyText;
	UPROPERTY(ReplicatedUsing = OnRep_RunState) FString RouteHardText;
	UPROPERTY(ReplicatedUsing = OnRep_RunOver) bool bRunOver = false;
	UPROPERTY(ReplicatedUsing = OnRep_RunState) bool bMenuOpen = false;

private:
	UFUNCTION() void OnRep_RunOver();
	UFUNCTION() void OnRep_RunState();
};
