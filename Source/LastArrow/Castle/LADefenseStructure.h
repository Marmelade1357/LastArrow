#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LADefenseStructure.generated.h"

class UBoxComponent;
class UStaticMesh;
class UStaticMeshComponent;
class ULAHealthComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FLAOnStructureDestroyed);

/**
 * Tor oder Mauerstück mit Lebenspunkten. Solange es steht, sperrt die Kollisionsbox den Weg für Spieler
 * und NavMesh (Dynamic Obstacle mit NavArea_Null). Fällt es, verschwinden beide.
 * Bewusst kein ILACombatTarget: Eigene Pfeile beschädigen das Tor nicht, nur Enten über DamageStructure.
 */
UCLASS()
class LASTARROW_API ALADefenseStructure : public AActor
{
	GENERATED_BODY()

public:
	ALADefenseStructure();

	/** Nur Server. Gibt den tatsächlich verursachten Schaden zurück. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Structure")
	float DamageStructure(float Amount, AActor* Attacker);

	UFUNCTION(BlueprintPure, Category = "Structure") bool IsDestroyed() const { return bDestroyed; }
	UFUNCTION(BlueprintPure, Category = "Structure") ULAHealthComponent* GetHealth() const { return Health; }
	UBoxComponent* GetBlocker() const { return Blocker; }
	/** Gold, das die Reparatur kostet: nach Schaden anteilig (höchstens 300), ein zerstörtes Tor wieder aufzubauen kostet 400; 0 = nichts zu tun. */
	int32 GetRepairCost() const;
	/** Nur Server. Repariert das Tor ganz oder baut ein zerstörtes wieder auf (das Bezahlen macht der Aufrufer). */
	bool Repair();
	/** Spielzeit des letzten Treffers (Server und Clients), für die Torübersicht im HUD; -1000 = nie. */
	double GetLastDamageTime() const { return LastDamageTime; }

	/** 0 = heil, 1 = angeknackst, 2 = stark beschädigt, 3 = kurz vor dem Bruch (Architektur 7.10). */
	int32 GetDamageStage() const { return DamageStage; }
	/** Das zerstörte Tor kippt gerade um (Animation läuft). */
	bool IsCollapsing() const { return CollapseAge >= 0.f; }
	FTransform GetMeshTransform() const;

	UPROPERTY(BlueprintAssignable, Category = "Structure") FLAOnStructureDestroyed OnStructureDestroyed;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(VisibleAnywhere, Category = "Structure") TObjectPtr<UBoxComponent> Blocker;
	UPROPERTY(VisibleAnywhere, Category = "Structure") TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Structure") TObjectPtr<ULAHealthComponent> Health;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "1"))
	float StructureHealth = 1000.f;

	/** Holztor-Modell (Editor-Befehl LABuildCastle); fehlt es, bleibt der Platzhalter-Würfel. */
	UPROPERTY(EditDefaultsOnly, Category = "Structure") TSoftObjectPtr<UStaticMesh> GateMeshAsset;
	/** Beschädigte Varianten für die Stufen 1 bis 3 (Risse, fehlende Bretter); fehlen sie, bleibt das heile Modell. */
	UPROPERTY(EditDefaultsOnly, Category = "Structure") TArray<TSoftObjectPtr<UStaticMesh>> DamagedMeshAssets;

	UPROPERTY(ReplicatedUsing = OnRep_Destroyed, BlueprintReadOnly, Category = "Structure")
	bool bDestroyed = false;

	UFUNCTION(BlueprintImplementableEvent, Category = "Structure") void BP_OnDamaged(float NewHealth, float Delta);
	UFUNCTION(BlueprintImplementableEvent, Category = "Structure") void BP_OnDestroyed();

private:
	UFUNCTION() void HandleHealthChanged(ULAHealthComponent* HealthComp, float NewHealth, float Delta);
	UFUNCTION() void HandleDied(ULAHealthComponent* HealthComp, AController* Killer);
	UFUNCTION() void OnRep_Destroyed();
	UFUNCTION() void OnRep_Repair();

	/** Kollision, Navigation und Optik wieder einschalten (nach dem Wiederaufbau). */
	void ApplyRebuiltState();
	/** Hammerschläge mit Staub und Ton; ein zerstörtes Tor richtet sich dabei wieder auf. */
	void StartRepairAnimation(bool bRise);
	UPROPERTY(ReplicatedUsing = OnRep_Repair) uint8 RepairCount = 0;
	uint8 LastRepairCount = 0;
	bool bRepairRebuild = false;
	float RepairAge = -1.f;
	int32 KnocksDone = 0;
	ECollisionEnabled::Type BlockerCollision = ECollisionEnabled::QueryAndPhysics;

	/** Kollision, Navigation und Optik abschalten. Läuft auf Server und Clients, mehrfacher Aufruf ist harmlos. */
	void ApplyDestroyedState();

	bool bDestroyedStateApplied = false;
	double LastDamageTime = -1000.0;

	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMesh>> StageMeshes;   // Index = Stufe, heil bis kurz vor dem Bruch
	int32 DamageStage = 0;
	float ShakeAge = -1.f;
	float CollapseAge = -1.f;
};
