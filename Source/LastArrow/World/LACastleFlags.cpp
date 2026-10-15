#include "World/LACastleFlags.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "World/LALayout.h"
#include "Components/BoxComponent.h"
#include "Engine/CollisionProfile.h"

ALACastleFlags::ALACastleFlags()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

TArray<FVector> ALACastleFlags::FlagLocations(int32 Stage)
{
	TArray<FVector> Out;
	Stage = FMath::Clamp(Stage, 0, LALayout::MaxStage);
	const double CornerY = LALayout::GateY(1 + Stage) + 800.0;   // Stufe 0: 2000
	// Ecktürme: Stange auf dem Turmdach (Plattform 400 + 470 + 50)
	for (const FVector2D& Corner : { FVector2D(-8500.0, -CornerY), FVector2D(-8500.0, CornerY), FVector2D(-10500.0, -CornerY), FVector2D(-10500.0, CornerY) })
	{
		Out.Add(FVector(Corner.X, Corner.Y, 920.0));
	}
	// Begehbare Türme zwischen je zwei Toren: Stange an der Außenecke
	for (int32 Side = -(1 + Stage); Side < 1 + Stage; ++Side)
	{
		const double Middle = 0.5 * (LALayout::GateY(Side) + LALayout::GateY(Side + 1));
		Out.Add(FVector(-8500.0 + 170.0, Middle + 170.0, 685.0));
	}
	return Out;
}

void ALACastleFlags::BeginPlay()
{
	Super::BeginPlay();
	ClothMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Castle/SM_LAFlag.SM_LAFlag"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	HouseMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Tripo/House/House.House"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	Rebuild(0);
}

void ALACastleFlags::Rebuild(int32 Stage)
{
	for (UStaticMeshComponent* Old : Cloths)
	{
		if (Old)
		{
			Old->DestroyComponent();
		}
	}
	Cloths.Reset();
	// Häuser: zwei in der Rückecke (die Tür zeigt in den Hof), je ein Kasten als Kollision gegen die Figuren
	for (UActorComponent* Old : HouseParts)
	{
		if (Old)
		{
			Old->DestroyComponent();
		}
	}
	HouseParts.Reset();
	if (HouseMesh)
	{
		const double CornerY = LALayout::GateY(1 + FMath::Clamp(Stage, 0, LALayout::MaxStage)) + 800.0;
		const double SideY = CornerY - 660.0;   // das Haus ist 850 breit und endet vor dem Eckturm
		const FBox Bounds = HouseMesh->GetBoundingBox();
		int32 Index = 0;
		for (const double Side : { 1.0, -1.0 })
		{
			const float Scale = Index++ == 0 ? 1.f : 0.93f;
			const FVector At(-10030.0, Side * SideY, 0.0);
			UStaticMeshComponent* Body = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
			Body->SetStaticMesh(HouseMesh);
			Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Body->SetCanEverAffectNavigation(false);
			Body->SetupAttachment(GetRootComponent());
			Body->SetWorldLocation(At);
			Body->SetWorldScale3D(FVector(Scale));
			Body->RegisterComponent();
			HouseParts.Add(Body);
			UBoxComponent* Block = NewObject<UBoxComponent>(this, NAME_None, RF_Transient);
			Block->SetBoxExtent(FVector(Bounds.GetExtent().X * 0.88, Bounds.GetExtent().Y * 0.92, 300.0) * Scale);
			Block->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
			Block->SetCanEverAffectNavigation(true);
			Block->SetupAttachment(GetRootComponent());
			Block->SetWorldLocation(At + FVector(0.0, 0.0, 300.0 * Scale));
			Block->RegisterComponent();
			HouseParts.Add(Block);
		}
	}
	if (!ClothMesh)
	{
		return;
	}
	for (const FVector& Location : FlagLocations(Stage))
	{
		UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
		Component->SetStaticMesh(ClothMesh);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCanEverAffectNavigation(false);
		Component->SetCastShadow(false);
		Component->SetupAttachment(GetRootComponent());
		Component->SetWorldLocation(Location);
		if (Location.Z > 900.0)
		{
			Component->SetWorldScale3D(FVector(1.4f));   // die Fahnen der Ecktürme sind größer
		}
		Component->RegisterComponent();
		Cloths.Add(Component);
	}
}
