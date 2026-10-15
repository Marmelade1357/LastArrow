#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Combat/LADamageTypes.h"
#include "LAArrowProjectile.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;
class UMaterialInstanceDynamic;
class UStaticMesh;
class ALADuckBase;

/**
 * Pfeil aus dem Pool. Wird NICHT repliziert: Der Server simuliert die echten Pfeile,
 * Clients spielen kosmetische Kopien ab (siehe Architektur 5.2).
 * Kobolde überlappen den Pfeil, Welt-Geometrie blockiert ihn (siehe Architektur 4.1).
 * Leuchtspur, Einschlag-Effekte, steckende Pfeile und Spezialwirkung (Feuer, Eis, Sprengung): Architektur 7.16.
 */
UCLASS()
class LASTARROW_API ALAArrowProjectile : public AActor
{
	GENERATED_BODY()

public:
	ALAArrowProjectile();

	/** bCosmetic: nur Optik, verursacht keinen Schaden. */
	void Launch(const FVector& Origin, const FVector& Direction, float Speed, const FLAArrowPayload& InPayload, bool bInCosmetic);

	void ReturnToPool();

	virtual void Tick(float DeltaSeconds) override;

	bool IsInPool() const { return bInPool; }
	void MarkInPool(bool bValue) { bInPool = bValue; }
	bool IsInFlight() const { return bInFlight; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Arrow") TObjectPtr<USphereComponent> Collision;
	UPROPERTY(VisibleAnywhere, Category = "Arrow") TObjectPtr<UStaticMeshComponent> ArrowMesh;
	UPROPERTY(VisibleAnywhere, Category = "Arrow") TObjectPtr<UStaticMeshComponent> TrailMesh;
	UPROPERTY(VisibleAnywhere, Category = "Arrow") TObjectPtr<UProjectileMovementComponent> Movement;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> TrailMaterial;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> ArrowShape;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> SphereShape;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BulletMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> CannonballMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "Arrow") TSoftObjectPtr<UStaticMesh> ArrowMeshAsset;
	UPROPERTY(EditDefaultsOnly, Category = "Arrow") TSoftObjectPtr<UStaticMesh> TrailMeshAsset;

	/** So lange bleibt ein Pfeil in der Wand oder im Boden stecken. */
	UPROPERTY(EditDefaultsOnly, Category = "Arrow") float StuckLifetime = 4.f;
	/** So lange bleibt ein Pfeil im getroffenen Kobold stecken. */
	UPROPERTY(EditDefaultsOnly, Category = "Arrow") float StuckInTargetLifetime = 1.4f;

	/** Pfeile, die nichts treffen, kommen nach dieser Zeit zurück in den Pool. */
	UPROPERTY(EditDefaultsOnly, Category = "Arrow") float MaxFlightTime = 6.f;

	UFUNCTION(BlueprintImplementableEvent, Category = "Arrow") void BP_OnLaunched(bool bIsCosmetic);
	UFUNCTION(BlueprintImplementableEvent, Category = "Arrow") void BP_OnEnemyHit(AActor* Enemy, bool bWeakSpot);
	UFUNCTION(BlueprintImplementableEvent, Category = "Arrow") void BP_OnStuck(const FHitResult& Hit);

private:
	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* OverlappedComp, AActor* Other, UPrimitiveComponent* OtherComp,
	                   int32 BodyIndex, bool bFromSweep, const FHitResult& Sweep);

	UFUNCTION()
	void HandleStop(const FHitResult& Hit);

	void CheckRange();
	/** Aussehen je Geschossart: Pfeil, Kugel (Gewehr), Kanonenkugel (Kanonenturm). */
	void ApplyLook();
	/** Kugeln und Kanonenkugeln bleiben nicht stecken, sie verschwinden beim Aufprall. */
	void FinishWithoutSticking();
	void SetupTrail(float Speed);
	/** Effekt und Ton eines Einschlags; läuft auf jeder Maschine für ihren eigenen Pfeil. */
	void PlayImpact(const FVector& Location, const FVector& Normal, bool bEnemy, bool bWeakSpot);
	/** Nur echte Pfeile (Server): Flächenschaden des Sprengpfeils. */
	void Explode(const FVector& Location);
	void ExplodeWith(const FVector& Location, const FLAArrowPayload& ExplosionPayload);
	/** Server: Durchschlag und Abpraller. true = der Pfeil fliegt weiter, false = er bleibt stecken. */
	bool ContinueAfterHit(AActor* HitActor, const FVector& Location);
	bool TryRicochet(const FVector& Location);
	/** Server: Blitzkette, Magnet und Teilung beim Treffer. */
	void DoChain(AActor* First, const FVector& Location);
	void DoMagnet(const FVector& Location);
	void DoSplit(const FVector& Location, const FVector& Dir, AActor* HitActor);
	void StickInto(AActor* Target, float Lifetime);
	void BeginStuck(float Lifetime);

	FLAArrowPayload Payload;
	TSet<TWeakObjectPtr<AActor>> HitActors;
	bool bInFlight = false;
	bool bCosmetic = false;
	bool bInPool = false;
	bool bStuck = false;
	float StuckAge = 0.f;
	float StuckDuration = 0.f;
	FTimerHandle LifetimeTimer;
	FTimerHandle RangeTimer;
	FVector LaunchLocation = FVector::ZeroVector;
};
