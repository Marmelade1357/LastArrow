#include "Enemies/LADuckAIController.h"
#include "LastArrow.h"
#include "Components/StateTreeAIComponent.h"
#include "Data/LADuckTypeData.h"
#include "Enemies/LADuckBase.h"
#include "Navigation/CrowdFollowingComponent.h"
#include "StateTree.h"

ALADuckAIController::ALADuckAIController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UCrowdFollowingComponent>(TEXT("PathFollowingComponent")))
{
	StateTreeComponent = CreateDefaultSubobject<UStateTreeAIComponent>(TEXT("StateTree"));
	StateTreeComponent->SetStartLogicAutomatically(false);   // erst starten, wenn die Ente besessen ist
	BrainComponent = StateTreeComponent;
}

void ALADuckAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// Kobolde sollen aneinander vorbeikommen: schnellere laufen auf ihrer eigenen Spur (LADuckBase::LaneOffset) an langsameren vorbei, statt im
	// Gedraenge der Detour-Crowd hinter ihnen zu haengen
	if (UCrowdFollowingComponent* Crowd = Cast<UCrowdFollowingComponent>(GetPathFollowingComponent()))
	{
		Crowd->SetCrowdObstacleAvoidance(false);
		Crowd->SetCrowdSeparation(false);
	}

	const ALADuckBase* Duck = Cast<ALADuckBase>(InPawn);
	UStateTree* Tree = (Duck && Duck->GetTypeData()) ? Duck->GetTypeData()->StateTree.Get() : nullptr;
	if (!Tree)
	{
		UE_LOG(LogLastArrow, Warning, TEXT("%s: kein StateTree in den Typdaten, Ente bleibt stehen"), *GetNameSafe(InPawn));
		return;
	}
	StateTreeComponent->SetStateTree(Tree);
	StateTreeComponent->StartLogic();
}
