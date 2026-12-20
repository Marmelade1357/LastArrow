#include "Meta/LAMetaSubsystem.h"
#include "Arrows/LAArrowDefinition.h"
#include "Kismet/GameplayStatics.h"
#include "Meta/LAMetaMath.h"
#include "Meta/LAMetaTypes.h"

namespace
{
	const TCHAR* SlotName = TEXT("DDMeta");
}

void ULAMetaSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Catalog = LoadObject<ULAMetaCatalog>(nullptr, TEXT("/Game/LastArrow/Data/Meta/DA_Meta_Catalog.DA_Meta_Catalog"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	Save = Cast<ULAMetaSave>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
	if (!Save)
	{
		Save = Cast<ULAMetaSave>(UGameplayStatics::CreateSaveGameObject(ULAMetaSave::StaticClass()));
	}
}

void ULAMetaSubsystem::ResetProfile(bool bSave)
{
	Save = Cast<ULAMetaSave>(UGameplayStatics::CreateSaveGameObject(ULAMetaSave::StaticClass()));
	bPersistence = bSave;
	if (bSave)
	{
		Persist();
	}
}

TArray<ULAArrowDefinition*> ULAMetaSubsystem::GetUnlockedStartArrows() const
{
	TArray<ULAArrowDefinition*> Out;
	if (Catalog)
	{
		for (const ULAMetaUpgradeDefinition* Upgrade : Catalog->Upgrades)
		{
			if (Upgrade && Upgrade->UnlocksArrow && GetLevel(Upgrade) > 0)
			{
				Out.AddUnique(Upgrade->UnlocksArrow);
			}
		}
	}
	return Out;
}

ULAArrowDefinition* ULAMetaSubsystem::GetStartArrow() const
{
	if (!Save || Save->StartArrow.IsNone())
	{
		return nullptr;
	}
	for (ULAArrowDefinition* Arrow : GetUnlockedStartArrows())
	{
		if (Arrow->GetFName() == Save->StartArrow)
		{
			return Arrow;
		}
	}
	return nullptr;
}

void ULAMetaSubsystem::SetStartArrow(const ULAArrowDefinition* Arrow)
{
	if (Save)
	{
		Save->StartArrow = Arrow ? Arrow->GetFName() : NAME_None;
		Persist();
	}
}

void ULAMetaSubsystem::Persist() const
{
	if (bPersistence && Save)
	{
		UGameplayStatics::SaveGameToSlot(Save, SlotName, 0);
	}
}

int32 ULAMetaSubsystem::GetShards() const
{
	return Save ? Save->Shards : 0;
}

int32 ULAMetaSubsystem::GetLevel(const ULAMetaUpgradeDefinition* Upgrade) const
{
	if (!Save || !Upgrade)
	{
		return 0;
	}
	const int32* Level = Save->Levels.Find(Upgrade->GetFName());
	return Level ? *Level : 0;
}

int32 ULAMetaSubsystem::GetNextCost(const ULAMetaUpgradeDefinition* Upgrade) const
{
	return Upgrade ? LAMeta::CostForNextLevel(Upgrade->BaseCost, Upgrade->CostGrowth, GetLevel(Upgrade)) : 0;
}

bool ULAMetaSubsystem::CanBuy(const ULAMetaUpgradeDefinition* Upgrade) const
{
	return Upgrade && LAMeta::CanBuy(GetShards(), GetLevel(Upgrade), Upgrade->MaxLevel, GetNextCost(Upgrade));
}

bool ULAMetaSubsystem::Purchase(const ULAMetaUpgradeDefinition* Upgrade)
{
	if (!CanBuy(Upgrade))
	{
		return false;
	}
	Save->Shards -= GetNextCost(Upgrade);
	Save->Levels.FindOrAdd(Upgrade->GetFName()) = GetLevel(Upgrade) + 1;
	Persist();
	return true;
}

bool ULAMetaSubsystem::IsArrowUnlocked(const ULAArrowDefinition* Arrow) const
{
	if (!Arrow)
	{
		return false;
	}
	if (!Catalog)
	{
		return true;
	}
	bool bLocked = false;
	for (const ULAMetaUpgradeDefinition* Upgrade : Catalog->Upgrades)
	{
		if (Upgrade && Upgrade->UnlocksArrow == Arrow)
		{
			bLocked = true;
			if (GetLevel(Upgrade) > 0)
			{
				return true;
			}
		}
	}
	return !bLocked;
}

void ULAMetaSubsystem::GatherModifiers(TArray<FLAStatModifier>& Out) const
{
	if (!Catalog)
	{
		return;
	}
	for (const ULAMetaUpgradeDefinition* Upgrade : Catalog->Upgrades)
	{
		for (int32 Level = 0; Upgrade && Level < GetLevel(Upgrade); ++Level)
		{
			Out.Append(Upgrade->ModifiersPerLevel);
		}
	}
}

float ULAMetaSubsystem::ResolveStat(ELAStat Stat, float Base) const
{
	TArray<FLAStatModifier> Mods;
	GatherModifiers(Mods);
	return LAStats::Resolve(Base, Mods, Stat);
}

bool ULAMetaSubsystem::RecordRun(int32 Chapter, int32 Waves, int32 Kills)
{
	if (!Save)
	{
		return false;
	}
	const bool bRecord = Chapter > Save->BestChapter || (Chapter == Save->BestChapter && Waves > Save->BestWaves);
	if (bRecord)
	{
		Save->BestChapter = Chapter;
		Save->BestWaves = Waves;
	}
	Save->BestKills = FMath::Max(Save->BestKills, Kills);
	Persist();
	return bRecord;
}

int32 ULAMetaSubsystem::AwardRun(int32 StepsCompleted, int32 Kills, bool bWon)
{
	if (!Save)
	{
		return 0;
	}
	const int32 Reward = LAMeta::RunReward(StepsCompleted, Kills, bWon);
	Save->Shards += Reward;
	++Save->Runs;
	Save->Wins += bWon ? 1 : 0;
	Save->BestStep = FMath::Max(Save->BestStep, StepsCompleted);
	Persist();
	return Reward;
}
