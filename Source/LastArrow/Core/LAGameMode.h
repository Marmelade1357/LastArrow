#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "LAGameMode.generated.h"

class ALATreasureVault;

/**
 * Ablauf des Runs, nur auf dem Server. Ein Run endet, wenn die Schatzkammer leer ist.
 * Wellen kommen in Schritt 4 dazu, die Belohnung in Schritt 7.
 */
UCLASS()
class LASTARROW_API ALAGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ALAGameMode();

protected:
	virtual void BeginPlay() override;

	/** Für Ende-Bildschirm, Musik usw. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Run") void BP_OnRunOver();

private:
	UFUNCTION() void HandleVaultEmptied();
};
