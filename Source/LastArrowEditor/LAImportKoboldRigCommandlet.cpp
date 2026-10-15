#include "LAImportKoboldRigCommandlet.h"
#include "LAAssetUtils.h"
#include "AssetImportTask.h"
#include "AssetToolsModule.h"
#include "Animation/Skeleton.h"
#include "Engine/SkeletalMesh.h"
#include "IAssetTools.h"
#include "Misc/Paths.h"
#include "ReferenceSkeleton.h"

int32 ULAImportKoboldRigCommandlet::Main(const FString& Params)
{
	const FString File = FPaths::ProjectDir() / TEXT("Art/KoboldImport/kobold.glb");
	if (!FPaths::FileExists(File))
	{
		UE_LOG(LAAsset::LogLAAsset, Error, TEXT("kobold.glb fehlt: zuerst make_rig.py ausführen"));
		return 1;
	}
	UAssetImportTask* Task = NewObject<UAssetImportTask>();
	Task->Filename = File;
	Task->DestinationPath = TEXT("/Game/LastArrow/Art/Ducks");
	Task->DestinationName = TEXT("SK_LAKobold");
	Task->bAutomated = true;
	Task->bReplaceExisting = true;
	Task->bReplaceExistingSettings = true;
	Task->bSave = true;
	FAssetToolsModule& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools");
	AssetTools.Get().ImportAssetTasks({ Task });

	USkeletalMesh* Mesh = nullptr;
	for (UObject* Object : Task->GetObjects())
	{
		UE_LOG(LAAsset::LogLAAsset, Display, TEXT("importiert: %s (%s)"), *Object->GetPathName(), *Object->GetClass()->GetName());
		if (!Mesh)
		{
			Mesh = Cast<USkeletalMesh>(Object);
		}
	}
	if (!Mesh)
	{
		Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/LastArrow/Art/Ducks/kobold/SkeletalMeshes/SK_LAKobold.SK_LAKobold"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	}
	if (!Mesh)
	{
		UE_LOG(LAAsset::LogLAAsset, Error, TEXT("Kein Skeletal Mesh importiert (Interchange-glTF-Import fehlgeschlagen?)"));
		return 2;
	}

	const FBoxSphereBounds Bounds = Mesh->GetBounds();
	UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Bounds: Mitte %s, Ausdehnung %s"), *Bounds.Origin.ToString(), *Bounds.BoxExtent.ToString());
	const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
	UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Knochen: %d"), Ref.GetNum());
	TArray<FTransform> Global;
	for (int32 Index = 0; Index < Ref.GetNum(); ++Index)
	{
		const int32 Parent = Ref.GetParentIndex(Index);
		FTransform World = Ref.GetRefBonePose()[Index];
		if (Parent >= 0)
		{
			World = World * Global[Parent];
		}
		Global.Add(World);
		UE_LOG(LAAsset::LogLAAsset, Display, TEXT("  %2d %-12s Eltern %2d  Welt %s  Rot %s"), Index, *Ref.GetBoneName(Index).ToString(), Parent, *World.GetLocation().ToString(), *World.Rotator().ToString());
	}

	// Augen: Augapfel knallweiß (leuchtet leicht, damit Schatten ihn nicht vergrauen), Pupille tiefschwarz und stumpf
	{
		const FString DuckFolder(TEXT("/Game/LastArrow/Art/Ducks/"));
		UMaterial* White = LAAsset::MakeMaterial(DuckFolder, TEXT("M_LADuckEyeWhite"), FLinearColor(1.f, 1.f, 1.f), 0.25f, 0.f, FLinearColor(0.3f, 0.3f, 0.3f));
		UMaterial* Black = LAAsset::MakeMaterial(DuckFolder, TEXT("M_LAKoboldBlack"), FLinearColor(0.f, 0.f, 0.f), 0.95f, 0.f);
		for (UMaterial* Eye : { White, Black })
		{
			if (Eye)
			{
				LAAsset::Save(Eye);
			}
		}
	}

	// Farb-Materialien den Slots zuweisen (Slotnamen enthalten die Nummer: KoboldSlot0_Skin ...)
	const TCHAR* MaterialNames[] = { TEXT("M_LADuckBody"), TEXT("M_LADuckBeak"), TEXT("M_LAKoboldBlack"), TEXT("M_LADuckEyeWhite"), TEXT("M_LAKoboldTongue"), TEXT("M_LAKoboldBrown") };
	TArray<FSkeletalMaterial>& SlotMaterials = Mesh->GetMaterials();
	for (int32 Index = 0; Index < SlotMaterials.Num(); ++Index)
	{
		const FString SlotName = SlotMaterials[Index].MaterialSlotName.ToString();
		int32 Number = Index;
		const int32 Found = SlotName.Find(TEXT("KoboldSlot"));
		if (Found != INDEX_NONE)
		{
			Number = FCString::Atoi(*SlotName.Mid(Found + 10, 1));
		}
		if (Number >= 0 && Number < UE_ARRAY_COUNT(MaterialNames))
		{
			UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, *(FString(TEXT("/Game/LastArrow/Art/Ducks/")) + MaterialNames[Number] + TEXT(".") + MaterialNames[Number]));
			SlotMaterials[Index].MaterialInterface = Material;
			UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Slot %d (%s) -> %s"), Index, *SlotName, Material ? MaterialNames[Number] : TEXT("FEHLT"));
		}
	}
	Mesh->MarkPackageDirty();
	if (!LAAsset::Save(Mesh))
	{
		UE_LOG(LAAsset::LogLAAsset, Error, TEXT("Skeletal Mesh konnte nicht gespeichert werden"));
		return 3;
	}
	UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Kobold-Rig importiert"));
	return 0;
}
