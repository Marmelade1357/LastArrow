#include "Run/LARunSave.h"
#include "Kismet/GameplayStatics.h"

bool ULARunSave::Exists()
{
	return UGameplayStatics::DoesSaveGameExist(SlotName, 0);
}

ULARunSave* ULARunSave::LoadSaved()
{
	return Exists() ? Cast<ULARunSave>(UGameplayStatics::LoadGameFromSlot(SlotName, 0)) : nullptr;
}

bool ULARunSave::Write()
{
	SavedAt = FDateTime::Now();
	return UGameplayStatics::SaveGameToSlot(this, SlotName, 0);
}

void ULARunSave::Delete()
{
	UGameplayStatics::DeleteGameInSlot(SlotName, 0);
}
