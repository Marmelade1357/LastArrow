#include "Debug/LATestSpawner.h"
#include "Core/LAGameState.h"
#include "Enemies/LADuckBase.h"
#include "Enemies/LAEnemyRegistry.h"
#include "TimerManager.h"

ALATestSpawner::ALATestSpawner()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;   // spawnt nur auf dem Server; die Enten selbst werden repliziert
}

void ALATestSpawner::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority() && bAutoStart)
	{
		GetWorldTimerManager().SetTimer(SpawnTimer, this, &ALATestSpawner::HandleSpawnTimer, SpawnInterval, true);
	}
}

void ALATestSpawner::HandleSpawnTimer()
{
	SpawnStep();
}

ALADuckBase* ALATestSpawner::SpawnStep()
{
	if (!HasAuthority() || Entries.IsEmpty())
	{
		return nullptr;
	}

	const ALAGameState* GameState = GetWorld()->GetGameState<ALAGameState>();
	if (GameState && GameState->IsRunOver())
	{
		GetWorldTimerManager().ClearTimer(SpawnTimer);
		return nullptr;
	}

	const ULAEnemyRegistry* Registry = GetWorld()->GetSubsystem<ULAEnemyRegistry>();
	if (Registry && Registry->GetNumDucks() >= MaxAlive)
	{
		return nullptr;
	}

	const FLATestSpawnEntry& Entry = Entries[NextEntry++ % Entries.Num()];
	return ALADuckBase::SpawnDuck(GetWorld(), Entry.Type, Entry.Lane, HealthMultiplier);
}
