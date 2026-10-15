#include "Combat/LACombatLibrary.h"
#include "Combat/LACombatTarget.h"
#include "Combat/LAHealthComponent.h"

FLAHitInfo ULACombatLibrary::ApplyArrowHit(AActor* DamageCauser, AActor* TargetActor, const FLAArrowPayload& Payload, bool bWeakSpot, const FVector& ShotDirection)
{
	FLAHitInfo Info;
	ILACombatTarget* Target = Cast<ILACombatTarget>(TargetActor);
	ULAHealthComponent* Health = Target ? Target->GetHealthComponent() : nullptr;
	if (!Health || !Health->IsAlive())
	{
		return Info;
	}

	float Damage = Payload.Damage;
	if (Payload.ConditionalDamage.Num() > 0)
	{
		Damage = LAStats::Resolve(Damage, Payload.ConditionalDamage, ELAStat::Damage, Target->GetTargetStatusMask());
	}
	const bool bCrit = Payload.CritChance > 0.f && FMath::FRand() < Payload.CritChance;
	if (bCrit)
	{
		Damage *= Payload.CritMultiplier;
	}
	Damage *= bWeakSpot ? WeakSpotMultiplier : 1.f;
	Damage = Target->ModifyIncomingDamage(Damage, Payload, bWeakSpot, ShotDirection);
	Info.Damage = Health->ApplyDamage(Damage, DamageCauser, Payload.InstigatorController.Get());
	Info.bWeakSpot = bWeakSpot;
	Info.bCrit = bCrit;
	Info.bKilled = !Health->IsAlive();
	if (Info.Damage > 0.f)
	{
		Target->OnArrowHit(Payload, bWeakSpot, TargetActor->GetActorLocation());
	}
	return Info;
}
