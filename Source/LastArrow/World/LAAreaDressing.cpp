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
	return Area == ELAArea::Swamp ? Lookup(SwampMeshes, MeshName) : FString();
}

FString LAAreaTheme::MaterialFor(ELAArea Area, const FString& MaterialName)
{
	return Area == ELAArea::Swamp ? Lookup(SwampMaterials, MaterialName) : FString();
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
	if (PollTime < 0.4f)
	{
		return;
	}
	PollTime = 0.f;
	const ALAGameState* State = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
	if (State && State->GetArea() != Applied)
	{
		Apply(State->GetArea());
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
			if (UStaticMesh* Current = Component->GetStaticMesh())
			{
				const FString NewMeshName = LAAreaTheme::MeshFor(Area, Current->GetName());
				if (!NewMeshName.IsEmpty())
				{
					if (UStaticMesh* NewMesh = LoadMesh(NewMeshName))
					{
						Component->SetStaticMesh(NewMesh);
						++MeshSwaps;
					}
				}
			}
			for (int32 Slot = 0; Slot < Component->GetNumMaterials(); ++Slot)
			{
				const UMaterialInterface* Material = Component->GetMaterial(Slot);
				const UMaterial* Base = Material ? Material->GetMaterial() : nullptr;
				const FString NewMaterialName = Base ? LAAreaTheme::MaterialFor(Area, Base->GetName()) : FString();
				if (!NewMaterialName.IsEmpty())
				{
					if (UMaterialInterface* NewMaterial = LoadMaterial(NewMaterialName))
					{
						Component->SetMaterial(Slot, NewMaterial);
						++MaterialSwaps;
					}
				}
			}
		}
	}
	UE_LOG(LogLastArrow, Log, TEXT("Gebiet %s: %d Meshes und %d Materialien getauscht"), LAArea::Name(Area), MeshSwaps, MaterialSwaps);
}
