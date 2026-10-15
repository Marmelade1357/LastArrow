#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LAEnemyRegistry.generated.h"

class ALADuckBase;

DECLARE_MULTICAST_DELEGATE_OneParam(FLAOnDuckCountChanged, int32 /*NumDucks*/);

/**
 * Liste der lebenden Enten (Architektur 3.5), ersetzt GetAllActorsOfClass im Hot Path.
 * Enten melden sich auf Server und Clients an: Türme (Server) und HUD (Client) nutzen dieselbe Quelle.
 */
UCLASS()
class LASTARROW_API ULAEnemyRegistry : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void Register(ALADuckBase* Duck);
	void Unregister(ALADuckBase* Duck);

	const TArray<TObjectPtr<ALADuckBase>>& GetDucks() const { return Ducks; }

	UFUNCTION(BlueprintPure, Category = "Enemies") int32 GetNumDucks() const { return Ducks.Num(); }

	FLAOnDuckCountChanged OnDuckCountChanged;

private:
	UPROPERTY(Transient) TArray<TObjectPtr<ALADuckBase>> Ducks;
};
