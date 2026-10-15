#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LATestSpawner.generated.h"

class ALADuckBase;
class ALAEnemyLane;
class ULADuckTypeData;

USTRUCT(BlueprintType)
struct FLATestSpawnEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Spawn") TObjectPtr<ULADuckTypeData> Type;
	UPROPERTY(EditAnywhere, Category = "Spawn") TObjectPtr<ALAEnemyLane> Lane;
};

/**
 * Nur zum Testen von Schritt 3: spawnt reihum Enten aus Entries, solange weniger als MaxAlive leben.
 * Läuft nur auf dem Server und stoppt am Run-Ende. Wird in Schritt 4 durch den WaveManager ersetzt.
 */
UCLASS()
class LASTARROW_API ALATestSpawner : public AActor
{
	GENERATED_BODY()

public:
	ALATestSpawner();

	/** Nur Server. Ein Spawn-Schritt; vom Timer aufgerufen, öffentlich für Tests. */
	ALADuckBase* SpawnStep();

	void SetEntries(const TArray<FLATestSpawnEntry>& InEntries) { Entries = InEntries; }
	void SetMaxAlive(int32 InMaxAlive) { MaxAlive = InMaxAlive; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, Category = "Spawn") TArray<FLATestSpawnEntry> Entries;
	UPROPERTY(EditAnywhere, Category = "Spawn", meta = (ClampMin = "0.1")) float SpawnInterval = 1.5f;
	UPROPERTY(EditAnywhere, Category = "Spawn", meta = (ClampMin = "1")) int32 MaxAlive = 20;
	UPROPERTY(EditAnywhere, Category = "Spawn", meta = (ClampMin = "0.1")) float HealthMultiplier = 1.f;
	UPROPERTY(EditAnywhere, Category = "Spawn") bool bAutoStart = true;

private:
	void HandleSpawnTimer();

	FTimerHandle SpawnTimer;
	int32 NextEntry = 0;
};
