#include "Weapons/LAProjectilePool.h"
#include "Weapons/LAArrowProjectile.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

ALAArrowProjectile* ULAProjectilePool::Acquire(TSubclassOf<ALAArrowProjectile> ArrowClass, AActor* Shooter)
{
	if (!ArrowClass)
	{
		ArrowClass = ALAArrowProjectile::StaticClass();
	}

	ALAArrowProjectile* Arrow = nullptr;
	FLAArrowPoolBucket& Bucket = Buckets.FindOrAdd(ArrowClass.Get());
	while (!Arrow && Bucket.Free.Num() > 0)
	{
		Arrow = Bucket.Free.Pop(EAllowShrinking::No);
		if (!IsValid(Arrow))
		{
			Arrow = nullptr;
		}
	}

	if (!Arrow)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.ObjectFlags |= RF_Transient;
		Arrow = GetWorld()->SpawnActor<ALAArrowProjectile>(ArrowClass, FTransform::Identity, Params);
	}

	Arrow->SetOwner(Shooter);
	Arrow->SetInstigator(Cast<APawn>(Shooter));
	Arrow->MarkInPool(false);
	return Arrow;
}

void ULAProjectilePool::Release(ALAArrowProjectile* Arrow)
{
	if (!IsValid(Arrow) || Arrow->IsInPool())
	{
		return;
	}
	Arrow->MarkInPool(true);
	Buckets.FindOrAdd(Arrow->GetClass()).Free.Push(Arrow);
}

bool ULAProjectilePool::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}
