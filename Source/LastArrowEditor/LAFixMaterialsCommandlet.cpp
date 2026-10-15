#include "LAFixMaterialsCommandlet.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "LAAssetUtils.h"
#include "Materials/Material.h"

int32 ULAFixMaterialsCommandlet::Main(const FString& Params)
{
	FAssetRegistryModule& Module = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
	Module.Get().SearchAllAssets(true);
	TArray<FAssetData> Assets;
	Module.Get().GetAssetsByClass(UMaterial::StaticClass()->GetClassPathName(), Assets, true);
	int32 Fixed = 0;
	int32 Failed = 0;
	for (const FAssetData& Data : Assets)
	{
		if (!Data.PackageName.ToString().StartsWith(TEXT("/Game/LastArrow")))
		{
			continue;
		}
		UMaterial* Material = Cast<UMaterial>(Data.GetAsset());
		if (!Material)
		{
			continue;
		}
		if (Material->bUsedWithNanite && Material->bUsedWithInstancedStaticMeshes && Material->bUsedWithSkeletalMesh)
		{
			continue;
		}
		Material->bUsedWithNanite = true;
		Material->bUsedWithInstancedStaticMeshes = true;
		Material->bUsedWithSkeletalMesh = true;
		Material->PostEditChange();
		if (LAAsset::Save(Material))
		{
			++Fixed;
		}
		else
		{
			++Failed;
			UE_LOG(LAAsset::LogLAAsset, Error, TEXT("%s konnte nicht gespeichert werden"), *Material->GetPathName());
		}
	}
	UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Materialien angepasst: %d, fehlgeschlagen: %d"), Fixed, Failed);
	return Failed > 0 ? 1 : 0;
}
