#include "World/LAScenery.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Enemies/LAEnemyLane.h"
#include "World/LALayout.h"
#include "World/LAScatterMath.h"
#include "World/LATerrainMath.h"

namespace
{
	FLASceneryKind MakeKind(const TCHAR* MeshName, int32 Count, float MinScale, float MaxScale, bool bCollision, bool bCastShadow, float HeightMin = 0.f, float HeightMax = 0.f)
	{
		FLASceneryKind Kind;
		Kind.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FString::Printf(TEXT("/Game/LastArrow/Art/World/%s.%s"), MeshName, MeshName)));
		Kind.Count = Count;
		Kind.MinScale = MinScale;
		Kind.MaxScale = MaxScale;
		Kind.bCollision = bCollision;
		Kind.bCastShadow = bCastShadow;
		Kind.HeightMin = HeightMin;
		Kind.HeightMax = HeightMax;
		return Kind;
	}
}

ALAScenery::ALAScenery()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	// Verwunschener Wald: viele Bäume, dazwischen leuchtende Pilze, Felsen und Kristalle
	Kinds.Add(MakeKind(TEXT("SM_LATreePine"), 1400, 0.8f, 1.6f, true, true));
	Kinds.Add(MakeKind(TEXT("SM_LATreeOak"), 1000, 0.8f, 1.5f, true, true));
	Kinds.Add(MakeKind(TEXT("SM_LAMushroom"), 450, 0.8f, 2.4f, false, false));
	Kinds.Add(MakeKind(TEXT("SM_LARock"), 200, 0.7f, 2.2f, true, true));
	Kinds.Add(MakeKind(TEXT("SM_LACrystal"), 110, 0.8f, 2.4f, false, false));
	// Glühwürmchen schweben knapp über dem Boden und leuchten im Dämmerlicht
	Kinds.Add(MakeKind(TEXT("SM_LAFirefly"), 700, 0.7f, 1.6f, false, false, 60.f, 420.f));

	// Dichter Wald im Norden zwischen Waldpfad und Talrand (Layout 7.15)
	for (const TCHAR* Tree : { TEXT("SM_LATreePine"), TEXT("SM_LATreeOak") })
	{
		FLASceneryKind Dense = MakeKind(Tree, 260, 0.9f, 1.7f, true, true);
		Dense.bLimitToArea = true;
		Dense.LimitMin = FVector2D(-7600.0, 5900.0);   // hinter dem Platz der ausgebauten Burg (Architektur 8.26)
		Dense.LimitMax = FVector2D(-3000.0, 7700.0);
		Kinds.Add(Dense);
	}

	FLASceneryZone Castle;
	Castle.Min = FVector2D(-10700.0, -6300.0);
	Castle.Max = FVector2D(-8200.0, 6300.0);
	// Das Spielfeld zwischen Burg und Fluss bleibt offen, der Wald steht am Talrand und in den Hügeln
	FLASceneryZone Arena;
	Arena.Min = FVector2D(-8200.0, -5900.0);
	Arena.Max = FVector2D(-1100.0, 5900.0);
	// Die Koboldburg samt Vorplatz
	FLASceneryZone Fortress;
	Fortress.Min = FVector2D(-1100.0, -2300.0);
	Fortress.Max = FVector2D(2200.0, 2300.0);
	// Ruinenhügel und Steinkreis bleiben frei von Bäumen
	FLASceneryZone Ruin;
	Ruin.Min = FVector2D(-6200.0, -8400.0);
	Ruin.Max = FVector2D(-3000.0, -5200.0);
	FLASceneryZone Circle;
	Circle.Min = FVector2D(-4800.0, -1400.0);
	Circle.Max = FVector2D(-3800.0, -400.0);
	KeepOut = { Castle, Arena, Fortress, Ruin, Circle };
}

void ALAScenery::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Rebuild();
}

void ALAScenery::BeginPlay()
{
	Super::BeginPlay();
	if (GetNumInstances() == 0)
	{
		Rebuild();
	}
}

int32 ALAScenery::GetNumInstances() const
{
	int32 Total = 0;
	for (const UHierarchicalInstancedStaticMeshComponent* Component : Instances)
	{
		Total += Component ? Component->GetInstanceCount() : 0;
	}
	return Total;
}

void ALAScenery::Rebuild()
{
	for (UHierarchicalInstancedStaticMeshComponent* Old : Instances)
	{
		if (Old)
		{
			Old->DestroyComponent();
		}
	}
	Instances.Reset();

	LAScatter::FRules Rules;
	Rules.LaneClearance = LaneClearance;
	Rules.ZoneMargin = ZoneMargin;
	for (const ALAEnemyLane* Lane : Lanes)
	{
		if (!Lane)
		{
			continue;
		}
		TArray<FVector2D> Path;
		for (int32 Index = 0; Index < Lane->GetNumPoints(); ++Index)
		{
			const FVector Point = Lane->GetPointLocation(Index);
			Path.Add(FVector2D(Point.X, Point.Y));
		}
		Rules.Lanes.Add(MoveTemp(Path));
	}
	// Auch die Wege der späteren Burgstufen bleiben frei von Bäumen
	for (const int32 Side : { -3, -2, 2, 3 })
	{
		TArray<FVector2D> Path;
		for (const FVector2D& Point : LALayout::Lane(Side))
		{
			Path.Add(Point);
		}
		Rules.Lanes.Add(MoveTemp(Path));
	}
	for (const FLASceneryZone& Zone : KeepOut)
	{
		Rules.Zones.Add({ Zone.Min, Zone.Max });
	}

	const FBox2D Area(AreaMin, AreaMax);
	FRandomStream Random(Seed);
	for (int32 KindIndex = 0; KindIndex < Kinds.Num(); ++KindIndex)
	{
		const FLASceneryKind& Kind = Kinds[KindIndex];
		UStaticMesh* Mesh = Kind.Mesh.LoadSynchronous();   // fehlt das Mesh (vor LABuildWorld), bleibt die Art einfach leer
		if (!Mesh || Kind.Count <= 0)
		{
			continue;
		}

		const FBox2D KindArea = Kind.bLimitToArea ? FBox2D(Kind.LimitMin, Kind.LimitMax) : Area;
		const TArray<FVector2D> Spots = LAScatter::Place(KindArea, Kind.Count, Seed + KindIndex * 977, Rules);
		TArray<FTransform> Transforms;
		Transforms.Reserve(Spots.Num());
		for (const FVector2D& Spot : Spots)
		{
			const float Scale = Random.FRandRange(Kind.MinScale, Kind.MaxScale);
			const float Yaw = Random.FRandRange(0.f, 360.f);
			if (LATerrain::Slope(Spot.X, Spot.Y) > MaxSlope)
			{
				continue;   // auf Steilhängen wächst nichts
			}
			if (LATerrain::RiverDistance(Spot.X, Spot.Y) < LATerrain::RiverHalfWidth + 250.0 && LATerrain::RiverWeight(Spot.X, Spot.Y) > 0.0)
			{
				continue;   // nicht im Fluss
			}
			// Der Hang bestimmt die Höhe; ein Stück eingesunken, damit nichts schwebt
			Transforms.Add(FTransform(FRotator(0.f, Yaw, 0.f), FVector(Spot.X, Spot.Y, LATerrain::Height(Spot.X, Spot.Y) - 8.0 + (Kind.HeightMax > 0.f ? Random.FRandRange(Kind.HeightMin, Kind.HeightMax) + 8.0 : 0.0)), FVector(Scale)));
		}

		UHierarchicalInstancedStaticMeshComponent* Component = NewObject<UHierarchicalInstancedStaticMeshComponent>(this, NAME_None, RF_Transient);
		Component->SetupAttachment(GetRootComponent());
		Component->SetStaticMesh(Mesh);
		Component->SetCollisionProfileName(Kind.bCollision ? TEXT("BlockAll") : TEXT("NoCollision"));
		Component->SetCastShadow(Kind.bCastShadow);
		Component->SetCanEverAffectNavigation(Kind.bCollision);
		Component->RegisterComponent();
		Component->AddInstances(Transforms, false, true);
		Instances.Add(Component);
	}
}
