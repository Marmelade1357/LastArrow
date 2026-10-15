#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Towers/LATowerMath.h"
#include "Arrows/LAStatMath.h"
#include "LATower.generated.h"

class ALADuckBase;
class ALATowerSite;
class UStaticMeshComponent;

/**
 * Ein Turm (Architektur 8.27): schießt automatisch mit echten Pfeilen (derselbe Pfeil wie beim Bogen des Spielers, mit Vorhalt und
 * Flugbahn) auf Kobolde in Reichweite. Der Server entscheidet über Ziel und Schuss, die Clients sehen den Kopf drehen und die Pfeile als
 * Attrappen. Verbessern, Zielwahl und Verkauf laufen über den Turmplatz (ALATowerSite).
 */
UCLASS()
class LASTARROW_API ALATower : public AActor
{
	GENERATED_BODY()

public:
	ALATower();
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Nur Server. */
	void Setup(LATower::EKind InKind);
	bool ApplyUpgrade(LATower::EPath Path);
	void CycleTarget();
	/** Nur Server. Umschalten: Bodenziele zuerst (Standard) oder Luftziele (getragene Kobolde, Vögel) zuerst. */
	void ToggleAirPriority();
	bool PrefersAir() const { return bPreferAir; }

	LATower::EKind GetKind() const { return Kind; }
	/** Nur Server. Ein Frostzauberer hat den Turm getroffen: er feuert (und zahlt) für Seconds Sekunden fast nicht mehr. */
	void ApplyFrost(float Seconds, const FVector& From);
	bool IsFrosted() const { return bFrosted; }
	int32 GetTier(LATower::EPath Path) const { return Path == LATower::EPath::Rapid ? TierRapid : TierPower; }
	LATower::ETarget GetTargetMode() const { return TargetMode; }
	/**
	 * Werte des Turms mit den Fähigkeiten des Spielers (Bogen-weite Upgrades, Meta-Boni und die Pfeil-Upgrades der passenden Art:
	 * Frostturm bekommt Frost-Upgrades, Kanone Spreng-Upgrades). Schaden, Krit, Dauer, Explosion usw. werden beim Schuss über
	 * ULAArrowDefinition::ResolveModifiers verrechnet; hier landen Reichweite, Schusstempo und Salvengröße. Nur sinnvoll mit Spieler-Loadout.
	 */
	LATower::FStats GetEffectiveStats(TArray<FLAStatModifier>* OutMods = nullptr) const;
	LATower::FStats GetStats() const { return LATower::Resolve(Kind, TierRapid, TierPower); }
	int32 GetSellValue() const { return LATower::SellValue(Kind, TierRapid, TierPower); }
	/** Änderungszähler für die Anzeige (steigt bei jeder Verbesserung und Zielwahl). */
	int32 GetSignature() const { return TierRapid * 100 + TierPower * 10 + int32(TargetMode) + (bPreferAir ? 1000 : 0); }
	int32 GetShotsFired() const { return ShotsFired; }
	/** Münzturm: bisher ausgezahltes Gold. */
	int32 GetTotalPaid() const { return TotalPaid; }
	bool IsMint() const { return Kind == LATower::EKind::Mint; }

	/** Reine Zielwahl für Tests: das beste Ziel nach Modus aus den Kandidaten (Entfernung, Fortschritt, Leben). */
	struct FCandidate { int32 Id = 0; float Distance = 0.f; float Progress = 0.f; float Health = 0.f; bool bAir = false; };
	static int32 PickTarget(const TArray<FCandidate>& Candidates, LATower::ETarget Mode);

protected:
	virtual void BeginPlay() override;

	UFUNCTION() void OnRep_Visual();
	UFUNCTION(NetMulticast, Unreliable) void Multicast_Shot(const FVector& Muzzle, const FVector& Dir, float Speed, uint8 ShotKind, float Gravity);
	/** Münzturm: kurzer Funkenregen und Klang bei jeder Auszahlung. */
	UFUNCTION(NetMulticast, Unreliable) void Multicast_Payout(int32 Amount);

	UPROPERTY(Replicated) uint8 KindByte = 0;
	UPROPERTY(Replicated) bool bFrosted = false;
	float FrostLeft = 0.f;
	float FrostFxTimer = 0.f;
	UFUNCTION(NetMulticast, Unreliable) void Multicast_FrostBolt(const FVector& From);
	UPROPERTY(ReplicatedUsing = OnRep_Visual) uint8 TierRapid = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Visual) uint8 TierPower = 0;
	UPROPERTY(Replicated) uint8 TargetModeByte = 0;
	UPROPERTY(Replicated) bool bPreferAir = false;
	UPROPERTY(Replicated) uint8 HeadYawByte = 0;

	UPROPERTY(VisibleAnywhere, Category = "Tower") TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY(VisibleAnywhere, Category = "Tower") TObjectPtr<USceneComponent> HeadPivot;
	UPROPERTY(VisibleAnywhere, Category = "Tower") TObjectPtr<UStaticMeshComponent> Head;
	/** Bewegliches Teil am Kopf: das Kanonenrohr (ruckt allein zurück) oder die drehende Münze. */
	UPROPERTY(VisibleAnywhere, Category = "Tower") TObjectPtr<UStaticMeshComponent> Piece;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Accents;
	/** Bogenschuetze (Stufen 0 bis 2): Bogen, Zughand mit Pfeil, Sehne oben und unten und der Zugarm. */
	UPROPERTY(VisibleAnywhere, Category = "Tower") TObjectPtr<UStaticMeshComponent> ArcherBow;
	UPROPERTY(VisibleAnywhere, Category = "Tower") TObjectPtr<UStaticMeshComponent> ArcherHand;
	UPROPERTY(VisibleAnywhere, Category = "Tower") TObjectPtr<UStaticMeshComponent> StringUp;
	UPROPERTY(VisibleAnywhere, Category = "Tower") TObjectPtr<UStaticMeshComponent> StringDown;
	UPROPERTY(VisibleAnywhere, Category = "Tower") TObjectPtr<UStaticMeshComponent> ArcherArm;

private:
	void RefreshVisual();
	AActor* FindTarget(const LATower::FStats& Stats) const;
	void GatherPlayerModifiers(TArray<FLAStatModifier>& Out) const;
	int32 VisualLevel = 0;   // Modellstufe 0..3 der Sondertuerme
	TArray<FLAStatModifier> ActiveMods;   // Server: Fähigkeiten des Spielers, die für diesen Turm gelten (alle 0,25 s aufgefrischt)
	void Fire(AActor* Target, const LATower::FStats& Stats);
	/** Ein einzelner Pfeil auf das Ziel (jeder Pfeil einer Salve zielt neu vor). */
	void LaunchArrow(AActor* Victim, const LATower::FStats& Stats);
	/** Freie Schusslinie vom Turmkopf: Mauern, andere Türme und Gelände zwischen Kopf und Ziel versperren sie. */
	bool HasLineOfFire(const FVector& From, const AActor* Victim) const;
	/** Muendung: beim Bogenschuetzen am Bogen, bei der Ballista vor dem Kopf. */
	FVector GetMuzzleLocation() const;
	/** Bogenschuetze: Zughand, Sehne und Zugarm je nach Zugstaerke stellen. */
	void UpdateArcherPose();

	LATower::EKind Kind = LATower::EKind::Bow;
	LATower::ETarget TargetMode = LATower::ETarget::First;
	float Cooldown = 0.f;
	/** 1 direkt nach dem Schuss, klingt ab: der Kopf ruckt zurück. */
	float Recoil = 0.f;
	float MintTimer = 0.f;
	int32 TotalPaid = 0;
	/** Sekunden seit dem letzten Schuss (auch bei Mitspielern): daraus ergibt sich, wie weit der Schuetze den Bogen schon gespannt hat. */
	float TimeSinceShot = 1000.f;
	/** Stufe 0 bis 2 steht ein Bogenschuetze auf dem Turm, danach eine Ballista. */
	bool bBallista = false;
	float HeadScale = 1.f;
	float HeadLift = 262.f;
	float HeadYaw = 0.f;
	int32 ShotsFired = 0;
	float RetargetTimer = 0.f;
	TWeakObjectPtr<AActor> Target;
};
