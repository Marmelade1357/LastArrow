#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Core/LAGameState.h"

/**
 * Spielwelt für Automation-Tests. Ohne GameMode löst UWorld::BeginPlay kein Actor-BeginPlay aus,
 * deshalb ruft der Konstruktor NotifyBeginPlay selbst auf. Aufgeräumt wird im Destruktor.
 */
struct FLATestWorld
{
	UWorld* World = nullptr;

	FLATestWorld()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
		Context.SetCurrentWorld(World);
		World->InitializeActorsForPlay(FURL());
		World->BeginPlay();
		World->GetWorldSettings()->NotifyBeginPlay();
	}

	~FLATestWorld()
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	}

	template <typename T>
	T* Spawn(const FVector& Location = FVector::ZeroVector, UClass* Class = T::StaticClass())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<T>(Class, Location, FRotator::ZeroRotator, Params);
	}

	/** Legt einen LAGameState an, damit GetGameState<ALAGameState>() im Spielcode etwas findet. */
	ALAGameState* MakeGameState()
	{
		ALAGameState* GameState = Spawn<ALAGameState>();
		World->SetGameState(GameState);
		return GameState;
	}

	void Tick(float Seconds, float Step = 0.05f)
	{
		for (float Elapsed = 0.f; Elapsed < Seconds; Elapsed += Step)
		{
			// Ohne Engine-Schleife zählt niemand den Frame weiter; der TimerManager tickt aber nur einmal pro Frame
			++GFrameCounter;
			World->Tick(LEVELTICK_All, Step);
		}
	}
};

#endif
