#include "LACheckNaniteCommandlet.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

int32 ULACheckNaniteCommandlet::Main(const FString& Params)
{
	FAssetRegistryModule& Module = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
	Module.Get().SearchAllAssets(true);
	TArray<FAssetData> Assets;
	Module.Get().GetAssetsByClass(UStaticMesh::StaticClass()->GetClassPathName(), Assets, true);
	for (const FAssetData& Data : Assets)
	{
		if (!Data.PackageName.ToString().StartsWith(TEXT("/Game/LastArrow")))
		{
			continue;
		}
		if (const UStaticMesh* Mesh = Cast<UStaticMesh>(Data.GetAsset()))
		{
			const FBox Box = Mesh->GetBoundingBox();
			UE_LOG(LogTemp, Display, TEXT("NANITECHECK Mesh %s | Nanite %d | Dreiecke %d | Ausdehnung %.0f x %.0f x %.0f"), *Mesh->GetName(), Mesh->IsNaniteEnabled() ? 1 : 0,
				Mesh->GetNumTriangles(0), Box.GetSize().X, Box.GetSize().Y, Box.GetSize().Z);
		}
	}
	UPackage* Package = LoadPackage(nullptr, TEXT("/Game/LastArrow/Maps/Lvl_LATest"), LOAD_None);
	UWorld* World = Package ? UWorld::FindWorldInPackage(Package) : nullptr;
	UE_LOG(LogTemp, Display, TEXT("NANITECHECK Welt geladen: %d, Akteure: %d"), World ? 1 : 0, World && World->PersistentLevel ? World->PersistentLevel->Actors.Num() : 0);
	if (World && World->PersistentLevel)
	{
		for (AActor* Actor : World->PersistentLevel->Actors)
		{
			if (!Actor)
			{
				continue;
			}
			TArray<UPrimitiveComponent*> Components;
			Actor->GetComponents(Components);
			for (const UPrimitiveComponent* Component : Components)
			{
				const UStaticMeshComponent* StaticComponent = Cast<UStaticMeshComponent>(Component);
				const UStaticMesh* Mesh = StaticComponent ? StaticComponent->GetStaticMesh() : nullptr;
				const FVector Size = Component->Bounds.BoxExtent * 2.0;
				UE_LOG(LogTemp, Display, TEXT("NANITECHECK Level %s | %s (%s) | Mesh %s | Nanite %d | Groesse %.0f x %.0f x %.0f | Schatten %d"), *Actor->GetName(), *Component->GetName(),
					*Component->GetClass()->GetName(), Mesh ? *Mesh->GetName() : TEXT("-"), Mesh && Mesh->IsNaniteEnabled() ? 1 : 0, Size.X, Size.Y, Size.Z, Component->CastShadow ? 1 : 0);
			}
		}
	}
	return 0;
}
