#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LAProjectilePool.generated.h"

class ALAArrowProjectile;

USTRUCT()
struct FLAArrowPoolBucket
{
	GENERATED_BODY()

	UPROPERTY() TArray<TObjectPtr<ALAArrowProjectile>> Free;
};

/** Wiederverwendete Pfeile. Jede Maschine hat ihren eigenen Pool, Pfeile werden nicht repliziert. */
UCLASS()
class LASTARROW_API ULAProjectilePool : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	ALAArrowProjectile* Acquire(TSubclassOf<ALAArrowProjectile> ArrowClass, AActor* Shooter);
	void Release(ALAArrowProjectile* Arrow);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	UPROPERTY() TMap<TObjectPtr<UClass>, FLAArrowPoolBucket> Buckets;
};
