#include "LAExportModelsCommandlet.h"
#include "Engine/StaticMesh.h"
#include "Exporters/Exporter.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "AssetExportTask.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "Materials/MaterialInterface.h"
#include "Materials/Material.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	/** Schreibt Dreiecke und Materialfarben eines Static Mesh als JSON (für den Bau einer Datei mit Skelett außerhalb von Unreal). */
	TSharedPtr<FJsonObject> DumpMesh(const FString& AssetPath)
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *AssetPath, nullptr, LOAD_Quiet | LOAD_NoWarn);
		if (!Mesh || !Mesh->GetMeshDescription(0))
		{
			return nullptr;
		}
		const FMeshDescription& MD = *Mesh->GetMeshDescription(0);
		FStaticMeshConstAttributes Attributes(MD);
		TVertexAttributesConstRef<FVector3f> Positions = Attributes.GetVertexPositions();
		TVertexInstanceAttributesConstRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
		TVertexInstanceAttributesConstRef<FVector2f> UVs = Attributes.GetVertexInstanceUVs();
		TSharedPtr<FJsonObject> Out = MakeShared<FJsonObject>();
		TArray<TSharedPtr<FJsonValue>> Groups;
		for (const FPolygonGroupID GroupID : MD.PolygonGroups().GetElementIDs())
		{
			TSharedPtr<FJsonObject> Group = MakeShared<FJsonObject>();
			const int32 Slot = GroupID.GetValue();
			Group->SetNumberField(TEXT("slot"), Slot);
			FString MaterialName = TEXT("Material");
			float Color[4] = { 0.8f, 0.8f, 0.8f, 1.f };
			const TArray<FStaticMaterial>& Materials = Mesh->GetStaticMaterials();
			if (Materials.IsValidIndex(Slot) && Materials[Slot].MaterialInterface)
			{
				MaterialName = Materials[Slot].MaterialInterface->GetName();
				FLinearColor Value;
				FHashedMaterialParameterInfo Info(TEXT("Color"));
				if (Materials[Slot].MaterialInterface->GetVectorParameterDefaultValue(Info, Value))
				{
					Color[0] = Value.R; Color[1] = Value.G; Color[2] = Value.B; Color[3] = Value.A;
				}
			}
			Group->SetStringField(TEXT("material"), MaterialName);
			TArray<TSharedPtr<FJsonValue>> ColorArray;
			for (const float C : Color) { ColorArray.Add(MakeShared<FJsonValueNumber>(C)); }
			Group->SetArrayField(TEXT("color"), ColorArray);
			// Je Dreieck drei Ecken: x y z nx ny nz u v
			TArray<TSharedPtr<FJsonValue>> Data;
			for (const FPolygonID PolygonID : MD.GetPolygonGroupPolygonIDs(GroupID))
			{
				TArray<FTriangleID> Triangles;
				for (const FTriangleID TriangleID : MD.GetPolygonTriangles(PolygonID))
				{
					for (const FVertexInstanceID InstanceID : MD.GetTriangleVertexInstances(TriangleID))
					{
						const FVector3f P = Positions[MD.GetVertexInstanceVertex(InstanceID)];
						const FVector3f N = Normals[InstanceID];
						const FVector2f T = UVs[InstanceID];
						for (const float V : { P.X, P.Y, P.Z, N.X, N.Y, N.Z, T.X, T.Y })
						{
							Data.Add(MakeShared<FJsonValueNumber>(V));
						}
					}
				}
			}
			Group->SetArrayField(TEXT("data"), Data);
			Groups.Add(MakeShared<FJsonValueObject>(Group));
		}
		Out->SetArrayField(TEXT("groups"), Groups);
		return Out;
	}

	bool ExportMesh(const FString& AssetPath, const FString& TargetFile)
	{
		UObject* Asset = LoadObject<UObject>(nullptr, *AssetPath, nullptr, LOAD_Quiet | LOAD_NoWarn);
		if (!Asset)
		{
			UE_LOG(LogTemp, Error, TEXT("LAExportModels: %s fehlt"), *AssetPath);
			return false;
		}
		UAssetExportTask* Task = NewObject<UAssetExportTask>();
		Task->AddToRoot();
		Task->Object = Asset;
		Task->Exporter = nullptr;   // passend zur Endung .fbx
		Task->Filename = TargetFile;
		Task->bSelected = false;
		Task->bReplaceIdentical = true;
		Task->bPrompt = false;
		Task->bAutomated = true;
		Task->bUseFileArchive = false;
		const bool bOk = UExporter::RunAssetExportTask(Task);
		Task->RemoveFromRoot();
		UE_LOG(LogTemp, Display, TEXT("LAExportModels: %s -> %s (%s)"), *AssetPath, *TargetFile, bOk ? TEXT("ok") : TEXT("FEHLER"));
		return bOk && IFileManager::Get().FileExists(*TargetFile);
	}
}

int32 ULAExportModelsCommandlet::Main(const FString& Params)
{
	FString Out = FPaths::ProjectDir() / TEXT("Export");
	FParse::Value(*Params, TEXT("Out="), Out);
	FString Set = TEXT("Birds");
	FParse::Value(*Params, TEXT("Set="), Set);
	IFileManager::Get().MakeDirectory(*Out, true);

	bool bAllOk = true;
	const bool bAll = Set.Equals(TEXT("All"), ESearchCase::IgnoreCase);
	if (bAll || Set.Equals(TEXT("Birds"), ESearchCase::IgnoreCase))
	{
		const FString Dir = Out / TEXT("Voegel");
		IFileManager::Get().MakeDirectory(*Dir, true);
		for (const TCHAR* Name : { TEXT("SM_LABirdBody"), TEXT("SM_LABirdWing"), TEXT("SM_LABirdWingTip") })
		{
			bAllOk &= ExportMesh(FString::Printf(TEXT("/Game/LastArrow/Art/World/%s.%s"), Name, Name), Dir / (FString(Name) + TEXT(".fbx")));
		}
		const FString Readme =
			TEXT("Vogel - Aufbau im Spiel (Einheiten in cm, Unreal-Achsen: X vorwaerts, Y rechts, Z oben)\r\n")
			TEXT("\r\n")
			TEXT("Teile: SM_LABirdBody (Koerper), SM_LABirdWing (Fluegel), SM_LABirdWingTip (Fluegelspitze, Handschwingen).\r\n")
			TEXT("Der Koerper ist im Spiel auf das 2,2-fache vergroessert.\r\n")
			TEXT("\r\n")
			TEXT("Hierarchie je Seite:\r\n")
			TEXT("  Koerper\r\n")
			TEXT("    Schulterwurzel (links und rechts bei (2, 0, 3) vom Koerper; die rechte Wurzel ist an der Y-Achse gespiegelt)\r\n")
			TEXT("      Fluegel: bei (0, 4, 0) von der Wurzel; dreht sich um die X-Achse (Schlagen)\r\n")
			TEXT("        Fluegelspitze: bei (-0.4, 22, 0) vom Fluegel; dreht sich zusaetzlich um X (Nachschlagen der Hand)\r\n")
			TEXT("\r\n")
			TEXT("Material: Federn, Schnabel, Bauch und Auge (vier Materialplaetze am Koerper, Fluegel nur Federn).\r\n")
			TEXT("Tipp fuer Blender: FBX importieren (Datei - Import - FBX), die drei Teile mit den Drehpunkten oben verknuepfen, dann den Schlag\r\n")
			TEXT("mit Rotationsschluesseln der Fluegel und der Spitze animieren. Fuer Unreal zurueck als FBX exportieren.\r\n");
		FFileHelper::SaveStringToFile(Readme, *(Dir / TEXT("LIESMICH.txt")), FFileHelper::EEncodingOptions::ForceUTF8);
	}
	if (Set.Equals(TEXT("BirdData"), ESearchCase::IgnoreCase))
	{
		// Rohdaten des Vogels für den Bau einer fertigen Datei mit Skelett und Flugbewegung (siehe .superpowers/tools/build_bird_glb.py)
		TSharedPtr<FJsonObject> Root = MakeShared<FJsonObject>();
		for (const TCHAR* Name : { TEXT("SM_LABirdBody"), TEXT("SM_LABirdWing"), TEXT("SM_LABirdWingTip") })
		{
			TSharedPtr<FJsonObject> Mesh = DumpMesh(FString::Printf(TEXT("/Game/LastArrow/Art/World/%s.%s"), Name, Name));
			if (!Mesh)
			{
				UE_LOG(LogTemp, Error, TEXT("LAExportModels: %s ohne Netz"), Name);
				bAllOk = false;
				continue;
			}
			Root->SetObjectField(Name, Mesh);
		}
		FString Json;
		TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Json);
		FJsonSerializer::Serialize(Root.ToSharedRef(), Writer);
		FFileHelper::SaveStringToFile(Json, *(Out / TEXT("Voegel") / TEXT("bird_data.json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	}
	return bAllOk ? 0 : 1;
}
