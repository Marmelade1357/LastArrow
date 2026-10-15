#include "Combat/LAHealthComponent.h"
#include "Net/UnrealNetwork.h"

ULAHealthComponent::ULAHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void ULAHealthComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetOwner()->HasAuthority())
	{
		Health = MaxHealth;
	}
}

void ULAHealthComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ULAHealthComponent, MaxHealth);
	DOREPLIFETIME(ULAHealthComponent, Health);
}

float ULAHealthComponent::ApplyDamage(float Amount, AActor* DamageCauser, AController* InstigatorController)
{
	if (!GetOwner()->HasAuthority() || Amount <= 0.f || !IsAlive())
	{
		return 0.f;
	}

	const float Applied = FMath::Min(Amount, Health);
	SetHealth(Health - Applied, InstigatorController);
	return Applied;
}

float ULAHealthComponent::Heal(float Amount)
{
	if (!GetOwner()->HasAuthority() || Amount <= 0.f || !IsAlive())
	{
		return 0.f;
	}
	const float Healed = FMath::Min(Amount, MaxHealth - Health);
	if (Healed > 0.f)
	{
		SetHealth(Health + Healed, nullptr);
	}
	return FMath::Max(Healed, 0.f);
}

void ULAHealthComponent::ResetHealth()
{
	if (GetOwner()->HasAuthority())
	{
		SetHealth(MaxHealth, nullptr);
	}
}

void ULAHealthComponent::SetMaxHealth(float NewMaxHealth, bool bRefill)
{
	if (!GetOwner()->HasAuthority())
	{
		return;
	}
	MaxHealth = FMath::Max(1.f, NewMaxHealth);
	SetHealth(bRefill ? MaxHealth : FMath::Min(Health, MaxHealth), nullptr);
}

void ULAHealthComponent::SetHealth(float NewHealth, AController* Killer)
{
	const float OldHealth = Health;
	Health = NewHealth;
	if (FMath::IsNearlyEqual(OldHealth, Health))
	{
		return;
	}

	OnHealthChanged.Broadcast(this, Health, Health - OldHealth);
	if (OldHealth > 0.f && Health <= 0.f)
	{
		OnDied.Broadcast(this, Killer);
	}
}

void ULAHealthComponent::OnRep_Health(float OldHealth)
{
	OnHealthChanged.Broadcast(this, Health, Health - OldHealth);
	if (OldHealth > 0.f && Health <= 0.f)
	{
		OnDied.Broadcast(this, nullptr);
	}
}
