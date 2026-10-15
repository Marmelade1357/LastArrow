#include "Arrows/LALoadoutComponent.h"
#include "Arrows/LAArrowDefinition.h"
#include "Arrows/LAUpgradeDefinition.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

ULALoadoutComponent::ULALoadoutComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
	StartArrow = TSoftObjectPtr<ULAArrowDefinition>(FSoftObjectPath(TEXT("/Game/LastArrow/Data/Arrows/DA_Arrow_Basic.DA_Arrow_Basic")));
	Slots.SetNum(MaxSlots);
}

void ULALoadoutComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ULALoadoutComponent, Slots);
	DOREPLIFETIME(ULALoadoutComponent, Upgrades);
	DOREPLIFETIME(ULALoadoutComponent, MetaModifiers);
	DOREPLIFETIME(ULALoadoutComponent, SlotLevels);
}

void ULALoadoutComponent::BeginPlay()
{
	Super::BeginPlay();
	const AActor* Owner = GetOwner();
	if (Owner && Owner->HasAuthority() && !GetSlot(0))
	{
		ResetRun();
	}
}

void ULALoadoutComponent::ResetRun()
{
	Slots.Reset();
	Slots.SetNum(MaxSlots);
	Slots[0] = StartArrow.LoadSynchronous();
	SlotLevels.Init(0, MaxSlots);
	Upgrades.Reset();
	Changed();
}

int32 ULALoadoutComponent::FirstFree() const
{
	return LALoadout::FirstFreeSlot(GetOccupied());
}

TArray<bool> ULALoadoutComponent::GetOccupied() const
{
	TArray<bool> Occupied;
	for (int32 i = 0; i < MaxSlots; ++i)
	{
		Occupied.Add(GetSlot(i) != nullptr);
	}
	return Occupied;
}

int32 ULALoadoutComponent::FindSlot(const ULAArrowDefinition* Arrow) const
{
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		if (Slots[i] && Slots[i] == Arrow)
		{
			return i;
		}
	}
	return INDEX_NONE;
}

int32 ULALoadoutComponent::GiveArrow(ULAArrowDefinition* Arrow)
{
	if (!Arrow || FindSlot(Arrow) != INDEX_NONE)
	{
		return INDEX_NONE;   // jeden Pfeil nur einmal
	}
	if (Slots.Num() < MaxSlots)
	{
		Slots.SetNum(MaxSlots);
	}
	const int32 Free = FirstFree();
	if (Free == INDEX_NONE)
	{
		return INDEX_NONE;
	}
	Slots[Free] = Arrow;
	SlotLevels.SetNumZeroed(MaxSlots);
	SlotLevels[Free] = 0;
	Changed();
	return Free;
}

bool ULALoadoutComponent::SetSlot(int32 Slot, ULAArrowDefinition* Arrow)
{
	if (Slot < 0 || Slot >= MaxSlots || !Arrow)
	{
		return false;
	}
	if (Slots.Num() < MaxSlots)
	{
		Slots.SetNum(MaxSlots);
	}
	const int32 Existing = FindSlot(Arrow);
	if (Existing != INDEX_NONE && Existing != Slot)
	{
		return false;
	}
	Slots[Slot] = Arrow;
	SlotLevels.SetNumZeroed(MaxSlots);
	SlotLevels[Slot] = 0;
	Changed();
	return true;
}

bool ULALoadoutComponent::SetLevel(int32 Slot, int32 Level)
{
	if (Slot < 0 || Slot >= MaxSlots || !GetSlot(Slot))
	{
		return false;
	}
	SlotLevels.SetNumZeroed(MaxSlots);
	SlotLevels[Slot] = uint8(FMath::Clamp(Level, 0, 20));
	Changed();
	return true;
}

bool ULALoadoutComponent::ClearSlot(int32 Slot)
{
	if (Slot < 0 || Slot >= Slots.Num() || !Slots[Slot])
	{
		return false;
	}
	int32 Occupied = 0;
	for (const TObjectPtr<ULAArrowDefinition>& Arrow : Slots)
	{
		Occupied += Arrow ? 1 : 0;
	}
	if (Occupied <= 1)
	{
		return false;   // ohne Pfeil kein Spiel
	}
	Slots[Slot] = nullptr;
	SlotLevels.SetNumZeroed(MaxSlots);
	SlotLevels[Slot] = 0;
	Changed();
	return true;
}

bool ULALoadoutComponent::RemoveUpgradeStack(const ULAUpgradeDefinition* Upgrade)
{
	for (int32 Index = 0; Index < Upgrades.Num(); ++Index)
	{
		if (Upgrades[Index].Definition == Upgrade)
		{
			if (--Upgrades[Index].Stacks <= 0)
			{
				Upgrades.RemoveAt(Index);
			}
			Changed();
			return true;
		}
	}
	return false;
}

bool ULALoadoutComponent::AddUpgrade(ULAUpgradeDefinition* Upgrade)
{
	if (!Upgrade)
	{
		return false;
	}
	for (FLAOwnedUpgrade& Owned : Upgrades)
	{
		if (Owned.Definition == Upgrade)
		{
			if (Owned.Stacks >= Upgrade->MaxStacks)
			{
				return false;
			}
			++Owned.Stacks;
			Changed();
			return true;
		}
	}
	FLAOwnedUpgrade New;
	New.Definition = Upgrade;
	Upgrades.Add(New);
	Changed();
	return true;
}

int32 ULALoadoutComponent::GetStacks(const ULAUpgradeDefinition* Upgrade) const
{
	for (const FLAOwnedUpgrade& Owned : Upgrades)
	{
		if (Owned.Definition == Upgrade)
		{
			return Owned.Stacks;
		}
	}
	return 0;
}

bool ULALoadoutComponent::HasFlag(FName Flag) const
{
	if (Flag.IsNone())
	{
		return false;
	}
	for (const FLAOwnedUpgrade& Owned : Upgrades)
	{
		if (Owned.Definition && Owned.Definition->GrantsFlag == Flag)
		{
			return true;
		}
	}
	return false;
}

int32 ULALoadoutComponent::GetStacksForFlag(FName Flag) const
{
	int32 Total = 0;
	for (const FLAOwnedUpgrade& Owned : Upgrades)
	{
		if (!Flag.IsNone() && Owned.Definition && Owned.Definition->GrantsFlag == Flag)
		{
			Total += Owned.Stacks;
		}
	}
	return Total;
}

void ULALoadoutComponent::SetMetaModifiers(const TArray<FLAStatModifier>& Mods)
{
	MetaModifiers = Mods;
	Changed();
}

void ULALoadoutComponent::GatherModifiers(const ULAArrowDefinition* ForArrow, TArray<FLAStatModifier>& Out) const
{
	Out.Append(MetaModifiers);
	// Ausbaustufen der Waffe: nur für genau diese Waffe
	if (ForArrow)
	{
		for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
		{
			if (Slots[Slot] == ForArrow)
			{
				for (int32 Level = 0; Level < GetLevel(Slot); ++Level)
				{
					Out.Append(ForArrow->LevelModifiers);
				}
			}
		}
	}
	for (const FLAOwnedUpgrade& Owned : Upgrades)
	{
		const ULAUpgradeDefinition* Def = Owned.Definition;
		if (!Def)
		{
			continue;
		}
		if (Def->Scope == ELAUpgradeScope::Arrow)
		{
			if (!ForArrow || (Def->TargetArrow && Def->TargetArrow != ForArrow))
			{
				continue;
			}
		}
		for (int32 Stack = 0; Stack < Owned.Stacks; ++Stack)
		{
			Out.Append(Def->Modifiers);
		}
	}
}

float ULALoadoutComponent::ResolveGlobal(ELAStat Stat, float Base) const
{
	TArray<FLAStatModifier> Mods;
	GatherModifiers(nullptr, Mods);
	return LAStats::Resolve(Base, Mods, Stat);
}

void ULALoadoutComponent::OnRep_Loadout()
{
	OnChanged.Broadcast();
}

void ULALoadoutComponent::Changed()
{
	OnChanged.Broadcast();   // Server (und Host); Clients über OnRep
}
