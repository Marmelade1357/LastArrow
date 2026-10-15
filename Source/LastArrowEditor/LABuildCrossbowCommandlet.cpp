#include "LABuildCrossbowCommandlet.h"
#include "LAAssetUtils.h"
#include "AssetImportTask.h"
#include "AssetToolsModule.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/Texture2D.h"
#include "Factories/FbxImportUI.h"
#include "Factories/FbxStaticMeshImportData.h"
#include "IAssetTools.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Misc/Paths.h"

namespace
{
	const FString Folder = TEXT("/Game/LastArrow/Art/Armbrust/");

	UAssetImportTask* MakeTask(const FString& File, UObject* Options = nullptr)
	{
		UAssetImportTask* Task = NewObject<UAssetImportTask>();
		Task->Filename = FPaths::ProjectDir() / TEXT("Art/Armbrust") / File;
		Task->DestinationPath = Folder.LeftChop(1);
		Task->DestinationName = FPaths::GetBaseFilename(File);
		Task->bAutomated = true;
		Task->bReplaceExisting = true;
		Task->bReplaceExistingSettings = true;
		Task->bSave = true;
		Task->Options = Options;
		return Task;
	}
}

int32 ULABuildCrossbowCommandlet::Main(const FString& Params)
{
	UFbxImportUI* Options = NewObject<UFbxImportUI>();
	Options->bImportMesh = true;
	Options->bImportAsSkeletal = false;
	Options->bImportMaterials = false;
	Options->bImportTextures = false;
	Options->bImportAnimations = false;
	Options->MeshTypeToImport = FBXIT_StaticMesh;
	Options->StaticMeshImportData->bCombineMeshes = true;
	Options->StaticMeshImportData->bAutoGenerateCollision = false;
	Options->StaticMeshImportData->bGenerateLightmapUVs = false;

	TArray<UAssetImportTask*> Tasks = { MakeTask(TEXT("crossbow_base.png")), MakeTask(TEXT("crossbow_normal.png")), MakeTask(TEXT("crossbow_rough.png")), MakeTask(TEXT("SM_LACrossbow.fbx"), Options), MakeTask(TEXT("SM_LACrossbowLimbL.fbx"), Options), MakeTask(TEXT("SM_LACrossbowLimbR.fbx"), Options) };
	FAssetToolsModule& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools");
	AssetTools.Get().ImportAssetTasks(Tasks);

	UTexture2D* Base = LoadObject<UTexture2D>(nullptr, *(Folder + TEXT("crossbow_base.crossbow_base")));
	UTexture2D* Normal = LoadObject<UTexture2D>(nullptr, *(Folder + TEXT("crossbow_normal.crossbow_normal")));
	UTexture2D* Rough = LoadObject<UTexture2D>(nullptr, *(Folder + TEXT("crossbow_rough.crossbow_rough")));
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *(Folder + TEXT("SM_LACrossbow.SM_LACrossbow")));
	if (!Base || !Normal || !Rough || !Mesh)
	{
		UE_LOG(LAAsset::LogLAAsset, Error, TEXT("Import unvollständig (Basis %d, Normal %d, Rauheit %d, Netz %d)"), Base != nullptr, Normal != nullptr, Rough != nullptr, Mesh != nullptr);
		return 1;
	}
	Normal->CompressionSettings = TC_Normalmap;
	Normal->SRGB = false;
	Normal->PostEditChange();
	Rough->CompressionSettings = TC_Masks;
	Rough->SRGB = false;
	Rough->PostEditChange();
	LAAsset::Save(Base);
	LAAsset::Save(Normal);
	LAAsset::Save(Rough);

	// Material: Farbe, Normalen und gepackte Rauheit (G) und Metall (B)
	UPackage* Package = CreatePackage(*(Folder + TEXT("M_LACrossbow")));
	UMaterial* Material = LoadObject<UMaterial>(nullptr, *(Folder + TEXT("M_LACrossbow.M_LACrossbow")), nullptr, LOAD_Quiet | LOAD_NoWarn);
	if (!Material)
	{
		UMaterialFactoryNew* Factory = NewObject<UMaterialFactoryNew>();
		Material = Cast<UMaterial>(Factory->FactoryCreateNew(UMaterial::StaticClass(), Package, TEXT("M_LACrossbow"), RF_Public | RF_Standalone, nullptr, GWarn));
		FAssetRegistryModule::AssetCreated(Material);
	}
	UMaterialEditingLibrary::DeleteAllMaterialExpressions(Material);
	auto Sample = [Material](UTexture2D* Texture, EMaterialSamplerType Type, int32 Y)
	{
		UMaterialExpressionTextureSample* Node = Cast<UMaterialExpressionTextureSample>(UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionTextureSample::StaticClass(), -500, Y));
		Node->Texture = Texture;
		Node->SamplerType = Type;
		return Node;
	};
	UMaterialExpressionTextureSample* BaseNode = Sample(Base, SAMPLERTYPE_Color, 0);
	UMaterialExpressionTextureSample* NormalNode = Sample(Normal, SAMPLERTYPE_Normal, 300);
	UMaterialExpressionTextureSample* RoughNode = Sample(Rough, SAMPLERTYPE_Masks, 600);
	UMaterialEditingLibrary::ConnectMaterialProperty(BaseNode, TEXT("RGB"), MP_BaseColor);
	UMaterialEditingLibrary::ConnectMaterialProperty(NormalNode, TEXT("RGB"), MP_Normal);
	UMaterialEditingLibrary::ConnectMaterialProperty(RoughNode, TEXT("G"), MP_Roughness);
	UMaterialEditingLibrary::ConnectMaterialProperty(RoughNode, TEXT("B"), MP_Metallic);
	UMaterialEditingLibrary::RecompileMaterial(Material);
	LAAsset::Save(Material);

	// Bügel (links und rechts) laufen als eigene Teile mit dem Gelenk als Nullpunkt: Sehne und Bügel bewegen sich beim Spannen
	for (const TCHAR* LimbName : { TEXT("SM_LACrossbowLimbL"), TEXT("SM_LACrossbowLimbR") })
	{
		if (UStaticMesh* Limb = LoadObject<UStaticMesh>(nullptr, *(Folder + LimbName + TEXT(".") + LimbName)))
		{
			Limb->SetMaterial(0, Material);
			Limb->PostEditChange();
			LAAsset::Save(Limb);
			const FBox LimbBox = Limb->GetBoundingBox();
			UE_LOG(LAAsset::LogLAAsset, Display, TEXT("%s: min %s max %s, %d Dreiecke"), LimbName, *LimbBox.Min.ToString(), *LimbBox.Max.ToString(), Limb->GetNumTriangles(0));
		}
	}
	Mesh->SetMaterial(0, Material);
	const FBox Box = Mesh->GetBoundingBox();
	UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Armbrust: Grenzen min %s max %s, %d Dreiecke"), *Box.Min.ToString(), *Box.Max.ToString(), Mesh->GetNumTriangles(0));
	// Mündung vorn (+X) auf der Schaftoberseite; die Bolzen starten dort
	Mesh->Sockets.Reset();
	UStaticMeshSocket* Muzzle = NewObject<UStaticMeshSocket>(Mesh);
	Muzzle->SocketName = TEXT("Muzzle");
	Muzzle->RelativeLocation = FVector(Box.Max.X, 0.0, 4.0);
	Mesh->AddSocket(Muzzle);
	Mesh->PostEditChange();
	LAAsset::Save(Mesh);
	return 0;
}
