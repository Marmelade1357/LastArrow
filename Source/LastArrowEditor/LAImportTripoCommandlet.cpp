#include "LAImportTripoCommandlet.h"
#include "LAAssetUtils.h"
#include "AssetImportTask.h"
#include "AssetToolsModule.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/Texture2D.h"
#include "Factories/FbxImportUI.h"
#include "Factories/FbxStaticMeshImportData.h"
#include "HAL/FileManager.h"
#include "IAssetTools.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Misc/Paths.h"
#include "PhysicsEngine/BodySetup.h"

namespace
{
	UAssetImportTask* MakeTask(const FString& SourceFile, const FString& DestFolder, UObject* Options = nullptr)
	{
		UAssetImportTask* Task = NewObject<UAssetImportTask>();
		Task->Filename = SourceFile;
		Task->DestinationPath = DestFolder;
		Task->DestinationName = FPaths::GetBaseFilename(SourceFile);
		Task->bAutomated = true;
		Task->bReplaceExisting = true;
		Task->bReplaceExistingSettings = true;
		Task->bSave = true;
		Task->Options = Options;
		return Task;
	}
}

int32 ULAImportTripoCommandlet::Main(const FString& Params)
{
	FString OnlyGroup;
	FParse::Value(*Params, TEXT("Group="), OnlyGroup);
	if (FParse::Param(*Params, TEXT("Sounds")))
	{
		// Sounds des Gewehrs: Art/Audio/SW_LA_*.wav nach /Game/LastArrow/Audio
		FAssetToolsModule& SoundTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools");
		TArray<FString> Files;
		IFileManager::Get().FindFiles(Files, *(FPaths::ProjectDir() / TEXT("Art/Audio/SW_LA_*.wav")), true, false);
		TArray<UAssetImportTask*> SoundTasks;
		for (const FString& File : Files)
		{
			UAssetImportTask* Task = MakeTask(FPaths::ProjectDir() / TEXT("Art/Audio") / File, TEXT("/Game/LastArrow/Audio"));
			SoundTasks.Add(Task);
		}
		SoundTools.Get().ImportAssetTasks(SoundTasks);
		UE_LOG(LAAsset::LogLAAsset, Display, TEXT("%d Sounds importiert"), SoundTasks.Num());
		return 0;
	}
	const FString Root = FPaths::ProjectDir() / TEXT("Art/Tripo");
	TArray<FString> Groups;
	IFileManager::Get().FindFiles(Groups, *(Root / TEXT("*")), false, true);
	FAssetToolsModule& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools");
	for (const FString& Group : Groups)
	{
		if (!OnlyGroup.IsEmpty() && Group != OnlyGroup)
		{
			continue;
		}
		const FString SourceDir = Root / Group;
		const FString Dest = FString::Printf(TEXT("/Game/LastArrow/Art/Tripo/%s/"), *Group);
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

		TArray<FString> Fbx;
		IFileManager::Get().FindFiles(Fbx, *(SourceDir / TEXT("*.fbx")), true, false);
		TArray<UAssetImportTask*> Tasks;
		for (const TCHAR* Kind : { TEXT("base"), TEXT("normal"), TEXT("rough") })
		{
			const FString File = SourceDir / FString::Printf(TEXT("%s_%s.png"), *Group, Kind);
			if (FPaths::FileExists(File))
			{
				Tasks.Add(MakeTask(File, Dest.LeftChop(1)));
			}
		}
		for (const FString& File : Fbx)
		{
			Tasks.Add(MakeTask(SourceDir / File, Dest.LeftChop(1), Options));
		}
		AssetTools.Get().ImportAssetTasks(Tasks);

		auto Tex = [&](const TCHAR* Kind) { return LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("%s%s_%s.%s_%s"), *Dest, *Group, Kind, *Group, Kind), nullptr, LOAD_Quiet | LOAD_NoWarn); };
		UTexture2D* Base = Tex(TEXT("base"));
		UTexture2D* Normal = Tex(TEXT("normal"));
		UTexture2D* Rough = Tex(TEXT("rough"));
		if (!Base && Group == TEXT("Rifle"))
		{
			// Das Gewehr hat keine Texturen: drei einfache Materialien (Metall, Holz, Magazin), die Netze tragen sie in Slots mit diesen Namen
			UMaterial* Metal = LAAsset::MakeMaterial(Dest, TEXT("M_RifleMetal"), FLinearColor(0.1f, 0.1f, 0.12f), 0.45f, 0.8f);
			UMaterial* Wood = LAAsset::MakeMaterial(Dest, TEXT("M_RifleWood"), FLinearColor(0.32f, 0.15f, 0.05f), 0.7f, 0.f);
			UMaterial* Mag = LAAsset::MakeMaterial(Dest, TEXT("M_RifleMag"), FLinearColor(0.06f, 0.06f, 0.07f), 0.5f, 0.6f);
			LAAsset::Save(Metal); LAAsset::Save(Wood); LAAsset::Save(Mag);
			for (const FString& File : Fbx)
			{
				const FString Name = FPaths::GetBaseFilename(File);
				UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *(Dest + Name + TEXT(".") + Name), nullptr, LOAD_Quiet | LOAD_NoWarn);
				if (!Mesh)
				{
					continue;
				}
				TArray<FStaticMaterial>& Slots = Mesh->GetStaticMaterials();
				for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
				{
					const FString SlotName = Slots[Slot].MaterialSlotName.ToString().ToLower();
					UMaterial* Use = SlotName.Contains(TEXT("wood")) ? Wood : (SlotName.Contains(TEXT("mag")) ? Mag : Metal);
					Mesh->SetMaterial(Slot, Use);
				}
				if (Name == TEXT("Rifle"))
				{
					// Marken im Netz-Raum (cm, aus rifle_info.json): MÃ¼ndung, HÃ¼lsenauswurf
					Mesh->Sockets.Reset();
					auto AddSocket = [Mesh](const TCHAR* SocketName, const FVector& Location)
					{
						UStaticMeshSocket* Socket = NewObject<UStaticMeshSocket>(Mesh);
						Socket->SocketName = SocketName;
						Socket->RelativeLocation = Location;
						Mesh->AddSocket(Socket);
					};
					AddSocket(TEXT("Muzzle"), FVector(63.64, 0.0, 2.1));
					AddSocket(TEXT("Eject"), FVector(3.0, 6.44, 2.82));
				}
				if (UBodySetup* Body = Mesh->GetBodySetup())
				{
					Body->RemoveSimpleCollision();
					// Die Mine blockiert mit ihrer echten Form (Felshügel, Portal, Lore); alles andere nur mit dem einfachen Kasten oder gar nicht
				Body->CollisionTraceFlag = Group == TEXT("Mine") ? CTF_UseComplexAsSimple : CTF_UseSimpleAsComplex;
				}
				Mesh->PostEditChange();
				LAAsset::Save(Mesh);
				UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Tripo Rifle/%s: %d Dreiecke, %d Slots"), *Name, Mesh->GetNumTriangles(0), Slots.Num());
			}
			continue;
		}
		if (!Base)
		{
			UE_LOG(LAAsset::LogLAAsset, Error, TEXT("%s: Farbtextur fehlt"), *Group);
			continue;
		}
		if (Normal) { Normal->CompressionSettings = TC_Normalmap; Normal->SRGB = false; Normal->PostEditChange(); LAAsset::Save(Normal); }
		if (Rough) { Rough->CompressionSettings = TC_Masks; Rough->SRGB = false; Rough->PostEditChange(); LAAsset::Save(Rough); }
		LAAsset::Save(Base);

		const FString MatName = FString::Printf(TEXT("M_%s"), *Group);
		UPackage* Package = CreatePackage(*(Dest + MatName));
		UMaterial* Material = LoadObject<UMaterial>(nullptr, *(Dest + MatName + TEXT(".") + MatName), nullptr, LOAD_Quiet | LOAD_NoWarn);
		if (!Material)
		{
			UMaterialFactoryNew* Factory = NewObject<UMaterialFactoryNew>();
			Material = Cast<UMaterial>(Factory->FactoryCreateNew(UMaterial::StaticClass(), Package, *MatName, RF_Public | RF_Standalone, nullptr, GWarn));
			FAssetRegistryModule::AssetCreated(Material);
		}
		UMaterialEditingLibrary::DeleteAllMaterialExpressions(Material);
		Material->TwoSided = true;   // StoffdÃ¤cher und dÃ¼nne Teile sollen von beiden Seiten sichtbar sein
		auto Sample = [Material](UTexture2D* Texture, EMaterialSamplerType Type, int32 Y)
		{
			UMaterialExpressionTextureSample* Node = Cast<UMaterialExpressionTextureSample>(UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionTextureSample::StaticClass(), -500, Y));
			Node->Texture = Texture;
			Node->SamplerType = Type;
			return Node;
		};
		// Helligkeit der Farbtextur (Parameter "Brightness"): das Spiellicht ist krÃ¤ftig, manche Modelle wirken sonst zu grell
		const float Brightness = (Group == TEXT("Stall") || Group == TEXT("House")) ? 0.7f : ((Group == TEXT("Wall") || Group == TEXT("Pillar")) ? 0.3f : 1.f);
		UMaterialExpressionTextureSample* BaseNode = Sample(Base, SAMPLERTYPE_Color, 0);
		UMaterialExpressionConstant* BrightnessNode = Cast<UMaterialExpressionConstant>(UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionConstant::StaticClass(), -500, -150));
		BrightnessNode->R = Brightness;   // fester Faktor auf die Farbe (ein Parameter-Standardwert wurde hier nicht Ã¼bernommen)
		UMaterialExpressionMultiply* Dim = Cast<UMaterialExpressionMultiply>(UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionMultiply::StaticClass(), -250, 0));
		UMaterialEditingLibrary::ConnectMaterialExpressions(BaseNode, TEXT("RGB"), Dim, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(BrightnessNode, FString(), Dim, TEXT("B"));
		UMaterialEditingLibrary::ConnectMaterialProperty(Dim, FString(), MP_BaseColor);
		if (Normal) { UMaterialEditingLibrary::ConnectMaterialProperty(Sample(Normal, SAMPLERTYPE_Normal, 300), TEXT("RGB"), MP_Normal); }
		if (Rough)
		{
			UMaterialExpressionTextureSample* Packed = Sample(Rough, SAMPLERTYPE_Masks, 600);
			UMaterialEditingLibrary::ConnectMaterialProperty(Packed, TEXT("G"), MP_Roughness);
			UMaterialEditingLibrary::ConnectMaterialProperty(Packed, TEXT("B"), MP_Metallic);
		}
		UMaterialEditingLibrary::RecompileMaterial(Material);
		LAAsset::Save(Material);

		for (const FString& File : Fbx)
		{
			const FString Name = FPaths::GetBaseFilename(File);
			UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *(Dest + Name + TEXT(".") + Name), nullptr, LOAD_Quiet | LOAD_NoWarn);
			if (Mesh && Name == TEXT("Musket"))
			{
				// Mündung vorn (+X, Lauf liegt auf der Mittellinie): hier starten Kugel und Rauch
				Mesh->Sockets.Reset();
				UStaticMeshSocket* Muzzle = NewObject<UStaticMeshSocket>(Mesh);
				Muzzle->SocketName = TEXT("Muzzle");
				Muzzle->RelativeLocation = FVector(60.0, 0.0, 0.0);
				Mesh->AddSocket(Muzzle);
			}
			if (!Mesh)
			{
				UE_LOG(LAAsset::LogLAAsset, Error, TEXT("%s: Netz %s fehlt"), *Group, *Name);
				continue;
			}
			Mesh->SetMaterial(0, Material);
			// Einfache Kollision: der Stand blockiert als Kasten (sonst gar keine; die HÃ¼lle des Netzes wÃ¤re zu fein)
			if (UBodySetup* Body = Mesh->GetBodySetup())
			{
				Body->RemoveSimpleCollision();
				if (Name == TEXT("Stall"))
				{
					const FBox Box = Mesh->GetBoundingBox();
					FKBoxElem Elem;
					Elem.Center = FVector(0.0, 0.0, 150.0);
					Elem.X = float(Box.GetSize().X * 0.9);
					Elem.Y = float(Box.GetSize().Y * 0.95);
					Elem.Z = 300.f;
					Body->AggGeom.BoxElems.Add(Elem);
				}
				Body->CollisionTraceFlag = CTF_UseSimpleAsComplex;
				Body->InvalidatePhysicsData();
				Body->CreatePhysicsMeshes();
			}
			// Der BogenkÃ¶rper bekommt die MÃ¼ndungsmarke des bisherigen Bogens (hier startet der Pfeil)
			if (Group == TEXT("Bow") && Name == TEXT("Bow"))
			{
				if (const UStaticMesh* Old = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Bow/SM_LABow.SM_LABow"), nullptr, LOAD_Quiet | LOAD_NoWarn))
				{
					if (const UStaticMeshSocket* OldMuzzle = Old->FindSocket(TEXT("Muzzle")))
					{
						Mesh->Sockets.Reset();
						UStaticMeshSocket* Muzzle = NewObject<UStaticMeshSocket>(Mesh);
						Muzzle->SocketName = TEXT("Muzzle");
						Muzzle->RelativeLocation = OldMuzzle->RelativeLocation;
						Muzzle->RelativeRotation = OldMuzzle->RelativeRotation;
						Mesh->AddSocket(Muzzle);
						UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Bogen: Muzzle bei %s"), *OldMuzzle->RelativeLocation.ToString());
					}
				}
			}
			Mesh->PostEditChange();
			LAAsset::Save(Mesh);
			const FBox Box = Mesh->GetBoundingBox();
			UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Tripo %s/%s: min %s max %s, %d Dreiecke"), *Group, *Name, *Box.Min.ToString(), *Box.Max.ToString(), Mesh->GetNumTriangles(0));
		}
	}
	return 0;
}
