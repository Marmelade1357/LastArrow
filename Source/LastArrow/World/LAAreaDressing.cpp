#include "World/LAAreaDressing.h"
#include "Components/StaticMeshComponent.h"
#include "Core/LAGameState.h"
#include "LastArrow.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"

namespace
{
	const TCHAR* WorldFolder = TEXT("/Game/LastArrow/Art/World/");

	struct FPair { const TCHAR* From; const TCHAR* To; };

	const FPair SwampMeshes[] = {
		{ TEXT("SM_LATreePine"), TEXT("SM_LATreeDead") },
		{ TEXT("SM_LATreeOak"), TEXT("SM_LATreeWillow") },
		{ TEXT("SM_LAFlowerRed"), TEXT("SM_LAReed") },
		{ TEXT("SM_LAFlowerYellow"), TEXT("SM_LAReed") },
		{ TEXT("SM_LAFlowerWhite"), TEXT("SM_LAReed") },
		{ TEXT("SM_LAFlowerBlue"), TEXT("SM_LAReed") },
	};

	const FPair SwampMaterials[] = {
		{ TEXT("M_LAGrass"), TEXT("M_LASwampMoss") },
		{ TEXT("M_LAPath"), TEXT("M_LASwampMud") },
		{ TEXT("M_LAPathRut"), TEXT("M_LASwampMudRut") },
		{ TEXT("M_LAWater"), TEXT("M_LASwampWater") },
		{ TEXT("M_LAFoam"), TEXT("M_LASwampFoam") },
		{ TEXT("M_LABark"), TEXT("M_LASwampBark") },
		{ TEXT("M_LALeafPine"), TEXT("M_LASwampLeaf") },
		{ TEXT("M_LALeafOak"), TEXT("M_LASwampLeaf") },
		{ TEXT("M_LAMushCap"), TEXT("M_LASwampMushCap") },
		{ TEXT("M_LAGrassBlade"), TEXT("M_LASwampReedBlade") },
		{ TEXT("M_LABushLeaf"), TEXT("M_LASwampBushLeaf") },
		{ TEXT("M_LABridgeWood"), TEXT("M_LASwampWood") },
		{ TEXT("M_LAFirefly"), TEXT("M_LASwampWisp") },
		{ TEXT("M_LAEnemyStone"), TEXT("M_LASwampStone") },
		{ TEXT("M_LAEnemyStone2"), TEXT("M_LASwampStone2") },
		{ TEXT("M_LAEnemyMoss"), TEXT("M_LASwampSlime") },
		{ TEXT("M_LAEnemyRoof"), TEXT("M_LASwampThatch") },
	};

	// Frostland: kahle Eichen, Schnee statt Gras, Eiswasser, weiße Tannen
	const FPair FrostMeshes[] = {
		{ TEXT("SM_LATreeOak"), TEXT("SM_LATreeDead") },
		{ TEXT("SM_LAFlowerRed"), TEXT("SM_LAReed") },
		{ TEXT("SM_LAFlowerYellow"), TEXT("SM_LAReed") },
		{ TEXT("SM_LAFlowerWhite"), TEXT("SM_LAReed") },
		{ TEXT("SM_LAFlowerBlue"), TEXT("SM_LAReed") },
	};
	const FPair FrostMaterials[] = {
		{ TEXT("M_LAGrass"), TEXT("M_LAFrostSnow") },
		{ TEXT("M_LAPath"), TEXT("M_LAFrostPath") },
		{ TEXT("M_LAPathRut"), TEXT("M_LAFrostPathRut") },
		{ TEXT("M_LAWater"), TEXT("M_LAFrostWater") },
		{ TEXT("M_LAFoam"), TEXT("M_LAFrostFoam") },
		{ TEXT("M_LABark"), TEXT("M_LAFrostBark") },
		{ TEXT("M_LALeafPine"), TEXT("M_LAFrostLeaf") },
		{ TEXT("M_LALeafOak"), TEXT("M_LAFrostLeaf") },
		{ TEXT("M_LAMushCap"), TEXT("M_LAFrostCrystal") },
		{ TEXT("M_LAGrassBlade"), TEXT("M_LAFrostBlade") },
		{ TEXT("M_LABushLeaf"), TEXT("M_LAFrostBushLeaf") },
		{ TEXT("M_LABridgeWood"), TEXT("M_LAFrostWood") },
		{ TEXT("M_LAFirefly"), TEXT("M_LAFrostSpark") },
		{ TEXT("M_LAEnemyStone"), TEXT("M_LAFrostStone") },
		{ TEXT("M_LAEnemyStone2"), TEXT("M_LAFrostStone2") },
		{ TEXT("M_LAEnemyMoss"), TEXT("M_LAFrostIce") },
		{ TEXT("M_LAEnemyRoof"), TEXT("M_LAFrostRoof") },
		{ TEXT("M_LARock"), TEXT("M_LAFrostStone2") },
		{ TEXT("M_LASwampBark"), TEXT("M_LAFrostBark") },
		{ TEXT("M_LASwampLeaf"), TEXT("M_LAFrostLeaf") },
		{ TEXT("M_LASwampReedBlade"), TEXT("M_LAFrostBlade") },
		{ TEXT("M_LACattail"), TEXT("M_LAFrostBlade") },
	};

	// Aschland: verbrannte Bäume, Asche statt Gras, Lava statt Wasser, roter Fels
	const FPair EmberMeshes[] = {
		{ TEXT("SM_LATreePine"), TEXT("SM_LATreeDead") },
		{ TEXT("SM_LATreeOak"), TEXT("SM_LATreeDead") },
		{ TEXT("SM_LAFlowerRed"), TEXT("SM_LAReed") },
		{ TEXT("SM_LAFlowerYellow"), TEXT("SM_LAReed") },
		{ TEXT("SM_LAFlowerWhite"), TEXT("SM_LAReed") },
		{ TEXT("SM_LAFlowerBlue"), TEXT("SM_LAReed") },
	};
	const FPair EmberMaterials[] = {
		{ TEXT("M_LAGrass"), TEXT("M_LAEmberAsh") },
		{ TEXT("M_LAPath"), TEXT("M_LAEmberPath") },
		{ TEXT("M_LAPathRut"), TEXT("M_LAEmberPathRut") },
		{ TEXT("M_LAWater"), TEXT("M_LAEmberLava") },
		{ TEXT("M_LAFoam"), TEXT("M_LAEmberFoam") },
		{ TEXT("M_LABark"), TEXT("M_LAEmberBark") },
		{ TEXT("M_LALeafPine"), TEXT("M_LAEmberLeaf") },
		{ TEXT("M_LALeafOak"), TEXT("M_LAEmberLeaf") },
		{ TEXT("M_LAMushCap"), TEXT("M_LAEmberGlow") },
		{ TEXT("M_LAGrassBlade"), TEXT("M_LAEmberBlade") },
		{ TEXT("M_LABushLeaf"), TEXT("M_LAEmberBushLeaf") },
		{ TEXT("M_LABridgeWood"), TEXT("M_LAEmberWood") },
		{ TEXT("M_LAFirefly"), TEXT("M_LAEmberSpark") },
		{ TEXT("M_LAEnemyStone"), TEXT("M_LAEmberStone") },
		{ TEXT("M_LAEnemyStone2"), TEXT("M_LAEmberStone2") },
		{ TEXT("M_LAEnemyMoss"), TEXT("M_LAEmberMagma") },
		{ TEXT("M_LAEnemyRoof"), TEXT("M_LAEmberRoof") },
		{ TEXT("M_LARock"), TEXT("M_LAEmberStone2") },
		{ TEXT("M_LASwampBark"), TEXT("M_LAEmberBark") },
		{ TEXT("M_LASwampLeaf"), TEXT("M_LAEmberLeaf") },
		{ TEXT("M_LASwampReedBlade"), TEXT("M_LAEmberBlade") },
		{ TEXT("M_LACattail"), TEXT("M_LAEmberBlade") },
	};

	template <int32 N>
	FString Lookup(const FPair (&Table)[N], const FString& Name)
	{
		for (const FPair& Pair : Table)
		{
			if (Name == Pair.From)
			{
				return Pair.To;
			}
		}
		return FString();
	}
}

FString LAAreaTheme::MeshFor(ELAArea Area, const FString& MeshName)
{
	switch (Area)
	{
	case ELAArea::Swamp: return Lookup(SwampMeshes, MeshName);
	case ELAArea::Frost: return Lookup(FrostMeshes, MeshName);
	case ELAArea::Ember: return Lookup(EmberMeshes, MeshName);
	default: return FString();
	}
}

FString LAAreaTheme::MaterialFor(ELAArea Area, const FString& MaterialName)
{
	switch (Area)
	{
	case ELAArea::Swamp: return Lookup(SwampMaterials, MaterialName);
	case ELAArea::Frost: return Lookup(FrostMaterials, MaterialName);
	case ELAArea::Ember: return Lookup(EmberMaterials, MaterialName);
	default: return FString();
	}
}

ALAAreaDressing::ALAAreaDressing()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;   // jeder Rechner liest das Gebiet aus dem GameState
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

UStaticMesh* ALAAreaDressing::LoadMesh(const FString& Name)
{
	if (const TObjectPtr<UStaticMesh>* Found = Meshes.Find(Name))
	{
		return Found->Get();
	}
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s%s.%s"), WorldFolder, *Name, *Name), nullptr, LOAD_Quiet | LOAD_NoWarn);
	Meshes.Add(Name, Mesh);
	return Mesh;
}

UMaterialInterface* ALAAreaDressing::LoadMaterial(const FString& Name)
{
	if (const TObjectPtr<UMaterialInterface>* Found = Materials.Find(Name))
	{
		return Found->Get();
	}
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s%s.%s"), WorldFolder, *Name, *Name), nullptr, LOAD_Quiet | LOAD_NoWarn);
	Materials.Add(Name, Material);
	return Material;
}

void ALAAreaDressing::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	PollTime += DeltaSeconds;
	if (ReapplyIn > 0.f)
	{
		ReapplyIn -= DeltaSeconds;
		if (ReapplyIn <= 0.f)
		{
			Apply(Applied);   // der Ausbau hat neue Bauteile gebracht
		}
	}
	if (PollTime < 0.4f)
	{
		return;
	}
	PollTime = 0.f;
	const ALAGameState* State = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
	if (!State)
	{
		return;
	}
	if (State->GetArea() != Applied)
	{
		Apply(State->GetArea());
		ReapplyIn = 2.f;
	}
	if (State->GetStage() != SeenStage)
	{
		SeenStage = State->GetStage();
		ReapplyIn = 2.f;
	}
}

void ALAAreaDressing::Apply(ELAArea Area)
{
	Applied = Area;
	int32 MeshSwaps = 0;
	int32 MaterialSwaps = 0;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		TArray<UStaticMeshComponent*> Components;
		It->GetComponents(Components);
		for (UStaticMeshComponent* Component : Components)
		{
			// Beim ersten Mal den Zustand des Waldes merken: so kommt jeder Wechsel (auch zurück in den Wald) von der Vorlage aus
			FOriginal* Saved = Originals.Find(Component);
			if (!Saved)
			{
				FOriginal Fresh;
				Fresh.Mesh = Component->GetStaticMesh();
				for (int32 Slot = 0; Slot < Component->GetNumMaterials(); ++Slot)
				{
					Fresh.Materials.Add(Component->GetMaterial(Slot));
				}
				Saved = &Originals.Add(Component, MoveTemp(Fresh));
			}
			UStaticMesh* OriginalMesh = Saved->Mesh.Get();
			if (!OriginalMesh)
			{
				continue;
			}
			UStaticMesh* UseMesh = OriginalMesh;
			bool bMeshSwapped = false;
			const FString NewMeshName = LAAreaTheme::MeshFor(Area, OriginalMesh->GetName());
			if (!NewMeshName.IsEmpty())
			{
				if (UStaticMesh* NewMesh = LoadMesh(NewMeshName))
				{
					UseMesh = NewMesh;
					bMeshSwapped = true;
					++MeshSwaps;
				}
			}
			Component->EmptyOverrideMaterials();
			if (Component->GetStaticMesh() != UseMesh)
			{
				Component->SetStaticMesh(UseMesh);
			}
			for (int32 Slot = 0; Slot < Component->GetNumMaterials(); ++Slot)
			{
				UMaterialInterface* Source = (bMeshSwapped || !Saved->Materials.IsValidIndex(Slot)) ? Component->GetMaterial(Slot) : Saved->Materials[Slot].Get();
				const UMaterial* Base = Source ? Source->GetMaterial() : nullptr;
				const FString NewMaterialName = Base ? LAAreaTheme::MaterialFor(Area, Base->GetName()) : FString();
				UMaterialInterface* NewMaterial = !NewMaterialName.IsEmpty() ? LoadMaterial(NewMaterialName) : nullptr;
				if (NewMaterial)
				{
					Component->SetMaterial(Slot, NewMaterial);
					++MaterialSwaps;
				}
				else if (!bMeshSwapped && Source && Source != Component->GetMaterial(Slot))
				{
					Component->SetMaterial(Slot, Source);   // Vorlage mit eigenem Material wiederherstellen
				}
			}
		}
	}
	UE_LOG(LogLastArrow, Log, TEXT("Gebiet %s: %d Meshes und %d Materialien getauscht"), LAArea::Name(Area), MeshSwaps, MaterialSwaps);
}
