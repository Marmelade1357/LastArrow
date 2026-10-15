#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Tests/LATestWorld.h"
#include "Data/LADuckTypeData.h"
#include "Enemies/LADuckBase.h"
#include "Enemies/LAEnemyLane.h"
#include "UObject/Package.h"

namespace LATest
{
	/** Typdaten ohne StateTree; DuckClass ist die C++-Ente mit Platzhalter-Optik. */
	inline ULADuckTypeData* MakeDuckType()
	{
		ULADuckTypeData* Type = NewObject<ULADuckTypeData>(GetTransientPackage());
		Type->DuckClass = ALADuckBase::StaticClass();
		return Type;
	}

	/** Gerade Lane entlang X: Punkte bei 0, 1000, 2000, 3000. */
	inline ALAEnemyLane* MakeStraightLane(FLATestWorld& W)
	{
		ALAEnemyLane* Lane = W.Spawn<ALAEnemyLane>();
		Lane->SetLanePoints({ FVector(0, 0, 0), FVector(1000, 0, 0), FVector(2000, 0, 0), FVector(3000, 0, 0) });
		return Lane;
	}

	/** Ente ohne AIController, damit Tests nur den Zustand der Ente prüfen. */
	inline ALADuckBase* SpawnIdleDuck(FLATestWorld& W, const ULADuckTypeData* Type, ALAEnemyLane* Lane, const FVector& Location)
	{
		const FTransform Transform(Location);
		ALADuckBase* Duck = W.World->SpawnActorDeferred<ALADuckBase>(ALADuckBase::StaticClass(), Transform, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		Duck->AutoPossessAI = EAutoPossessAI::Disabled;
		Duck->InitDuck(Type, Lane, 1.f);
		Duck->FinishSpawning(Transform);
		return Duck;
	}
}

#endif
