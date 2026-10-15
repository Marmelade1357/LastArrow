#include "LABuildBowFxCommandlet.h"
#include "LAAssetUtils.h"
#include "AssetImportTask.h"
#include "Sound/SoundWave.h"
#include "AssetToolsModule.h"
#include "HAL/FileManager.h"
#include "IAssetTools.h"
#include "Misc/Paths.h"

namespace
{
	const FString BowFolder = TEXT("/Game/LastArrow/Art/Bow/");
	using Prim = UGeometryScriptLibrary_MeshPrimitiveFunctions;
}

int32 ULABuildBowFxCommandlet::Main(const FString& Params)
{
	// --- Sounds importieren ---
	const FString AudioSource = FPaths::ProjectDir() / TEXT("Art/Audio");
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(AudioSource / TEXT("SW_LA_*.wav")), true, false);
	if (Files.IsEmpty())
	{
		UE_LOG(LAAsset::LogLAAsset, Error, TEXT("Keine WAV-Dateien in %s: zuerst make_sounds.py ausführen"), *AudioSource);
		return 1;
	}
	TArray<UAssetImportTask*> Tasks;
	for (const FString& File : Files)
	{
		UAssetImportTask* Task = NewObject<UAssetImportTask>();
		Task->Filename = AudioSource / File;
		Task->DestinationPath = TEXT("/Game/LastArrow/Audio");
		Task->DestinationName = FPaths::GetBaseFilename(File);
		Task->bAutomated = true;
		Task->bReplaceExisting = true;
		Task->bReplaceExistingSettings = true;
		Task->bSave = true;
		Tasks.Add(Task);
	}
	FAssetToolsModule& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools");
	AssetTools.Get().ImportAssetTasks(Tasks);
	int32 Imported = 0;
	for (const UAssetImportTask* Task : Tasks)
	{
		Imported += Task->GetObjects().Num() > 0 ? 1 : 0;
	}
	UE_LOG(LAAsset::LogLAAsset, Display, TEXT("%d von %d Sounds importiert"), Imported, Tasks.Num());
	// Musikstücke laufen als Schleife
	for (const UAssetImportTask* Task : Tasks)
	{
		if (!Task->DestinationName.StartsWith(TEXT("SW_LA_Music")))
		{
			continue;
		}
		for (UObject* Object : Task->GetObjects())
		{
			if (USoundWave* Wave = Cast<USoundWave>(Object))
			{
				Wave->bLooping = true;
				LAAsset::Save(Wave);
			}
		}
	}
	if (Imported != Tasks.Num())
	{
		return 2;
	}

	// --- Leuchtspur und Effekt-Kugel ---
	UMaterial* Trail = LAAsset::MakeGlowMaterial(BowFolder, TEXT("M_LAArrowTrail"), FLinearColor(1.f, 0.95f, 0.75f), 0.5f, 4.f);
	UMaterial* Burst = LAAsset::MakeGlowMaterial(BowFolder, TEXT("M_LAFxBurst"), FLinearColor(1.f, 0.9f, 0.6f), 1.f, 5.f);
	for (UMaterial* Material : { Trail, Burst })
	{
		if (!Material || !LAAsset::Save(Material))
		{
			UE_LOG(LAAsset::LogLAAsset, Error, TEXT("Material konnte nicht gespeichert werden"));
			return 3;
		}
	}

	// Leuchtspur: Kegel, am Pfeilschwanz 2,8 breit, 300 lang nach hinten (-X) spitz zulaufend
	UDynamicMesh* TrailGeometry = NewObject<UDynamicMesh>(GetTransientPackage());
	Prim::AppendCone(TrailGeometry, LAAsset::WithMaterial(0), FTransform(FRotationMatrix::MakeFromZ(FVector(-1.f, 0.f, 0.f)).ToQuat(), FVector::ZeroVector),
		2.8f, 0.f, 300.f, 10, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
	UStaticMesh* TrailMesh = LAAsset::CreateStaticMesh(BowFolder, TEXT("SM_LAArrowTrail"), TrailGeometry, { Trail });

	// Effekt-Kugel mit Radius 50 (der Effekt skaliert sie)
	UDynamicMesh* SphereGeometry = NewObject<UDynamicMesh>(GetTransientPackage());
	LAAsset::AppendEllipsoid(SphereGeometry, 0, FVector::ZeroVector, FVector(50.f, 50.f, 50.f), FQuat::Identity, 10);
	UStaticMesh* SphereMesh = LAAsset::CreateStaticMesh(BowFolder, TEXT("SM_LAFxSphere"), SphereGeometry, { Burst });

	if (!TrailMesh || !SphereMesh || !LAAsset::Save(TrailMesh) || !LAAsset::Save(SphereMesh))
	{
		UE_LOG(LAAsset::LogLAAsset, Error, TEXT("Effekt-Meshes konnten nicht gebaut oder gespeichert werden"));
		return 4;
	}
	UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Bogen-Effekte gebaut"));
	return 0;
}
