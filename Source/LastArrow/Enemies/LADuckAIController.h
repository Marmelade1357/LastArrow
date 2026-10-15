#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "LADuckAIController.generated.h"

class UStateTreeAIComponent;

/**
 * Steuert eine Ente, existiert nur auf dem Server. Detour Crowd verteilt die Enten,
 * der StateTree kommt aus den Typdaten der Ente und startet beim Possess.
 */
UCLASS()
class LASTARROW_API ALADuckAIController : public AAIController
{
	GENERATED_BODY()

public:
	ALADuckAIController(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	UStateTreeAIComponent* GetStateTreeComponent() const { return StateTreeComponent; }

protected:
	virtual void OnPossess(APawn* InPawn) override;

	UPROPERTY(VisibleAnywhere, Category = "AI") TObjectPtr<UStateTreeAIComponent> StateTreeComponent;
};
