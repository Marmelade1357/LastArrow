#include "World/LAAmbience.h"
#include "Towers/LATowerMath.h"
#include "Misc/CommandLine.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "World/LALayout.h"
#include "World/LATerrainMath.h"

namespace
{
	UStaticMesh* LoadWorldMesh(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/LastArrow/Art/World/%s.%s"), Name, Name), nullptr, LOAD_Quiet | LOAD_NoWarn);
	}
}

ALAAmbience::ALAAmbience()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

namespace
{
	/** Turmplätze aller Burgstufen samt Sockel und Markierung: dort wächst nichts (von oben sähen Pilze und Büsche sonst wie Bauplätze aus). */
	bool NearTowerSite(double X, double Y)
	{
		for (int32 Side = -LALayout::MaxStage - 1; Side <= LALayout::MaxStage + 1; ++Side)
		{
			for (const FVector2D& Spot : LATower::SitesForSide(Side))
			{
				if (FVector2D::DistSquared(Spot, FVector2D(X, Y)) < FMath::Square(400.0))
				{
					return true;
				}
			}
		}
		return false;
	}
}

bool ALAAmbience::IsFreeSpot(double X, double Y)
{
	// Zwischen der Menschenburg und der Schildkuppel, im Tal, abseits von Weg, Fluss und Burgvorplatz
	if (X < -8000.0 || X > LALayout::ShieldCenterX - LALayout::ShieldRadius - 200.0 || FMath::Abs(Y) > 5900.0)
	{
		return false;
	}
	if (LATerrain::RoadDistance(X, Y) < 330.0 || LATerrain::RiverDistance(X, Y) < 760.0 || NearTowerSite(X, Y))
	{
		return false;
	}
	return true;
}

void ALAAmbience::BeginPlay()
{
	Super::BeginPlay();
	SpawnFlowers();
	SpawnMushroomRings();
	SpawnBirds();
	SpawnTuftsAndBushes();
	SpawnBorderFence();
}

void ALAAmbience::SpawnFlowers()
{
	const TCHAR* Names[] = { TEXT("SM_LAFlowerRed"), TEXT("SM_LAFlowerYellow"), TEXT("SM_LAFlowerWhite"), TEXT("SM_LAFlowerBlue") };
	FRandomStream Random(4242);
	TArray<UHierarchicalInstancedStaticMeshComponent*> Components;
	for (const TCHAR* Name : Names)
	{
		UStaticMesh* Shape = LoadWorldMesh(Name);
		if (!Shape)
		{
			return;
		}
		UHierarchicalInstancedStaticMeshComponent* Component = NewObject<UHierarchicalInstancedStaticMeshComponent>(this, NAME_None, RF_Transient);
		Component->SetStaticMesh(Shape);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCanEverAffectNavigation(false);
		Component->SetCastShadow(false);
		Component->SetupAttachment(GetRootComponent());
		Component->RegisterComponent();
		Instanced.Add(Component);
		Components.Add(Component);
	}
	// Farbinseln: jede Insel hat eine Hauptfarbe und etwas Weiß dazwischen
	int32 Islands = 0;
	for (int32 Try = 0; Try < 700 && Islands < 80; ++Try)
	{
		const double Cx = Random.FRandRange(-7800.0, -2700.0);
		const double Cy = Random.FRandRange(-5800.0, 5800.0);
		if (!IsFreeSpot(Cx, Cy))
		{
			continue;
		}
		++Islands;
		const int32 Main = Random.RandRange(0, 3);
		const int32 Count = Random.RandRange(18, 34);
		for (int32 Flower = 0; Flower < Count; ++Flower)
		{
			const double Angle = Random.FRand() * UE_DOUBLE_TWO_PI;
			const double Distance = FMath::Sqrt(Random.FRand()) * 260.0;
			const double X = Cx + FMath::Cos(Angle) * Distance;
			const double Y = Cy + FMath::Sin(Angle) * Distance;
			if (!IsFreeSpot(X, Y))
			{
				continue;
			}
			const int32 Color = Random.FRand() < 0.78f ? Main : 2;
			const float Scale = Random.FRandRange(0.8f, 1.5f);
			const FTransform Transform(FRotator(Random.FRandRange(-6.f, 6.f), Random.FRand() * 360.f, 0.f), FVector(X, Y, LATerrain::Height(X, Y) - 1.0), FVector(Scale));
			Components[Color]->AddInstance(Transform, true);
		}
	}
}

void ALAAmbience::SpawnMushroomRings()
{
	UStaticMesh* Shape = LoadWorldMesh(TEXT("SM_LAMushroom"));
	if (!Shape)
	{
		return;
	}
	UHierarchicalInstancedStaticMeshComponent* Component = NewObject<UHierarchicalInstancedStaticMeshComponent>(this, NAME_None, RF_Transient);
	Component->SetStaticMesh(Shape);
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->SetCanEverAffectNavigation(false);
	Component->SetCastShadow(false);
	Component->SetupAttachment(GetRootComponent());
	Component->RegisterComponent();
	Instanced.Add(Component);
	// Pilze stehen einzeln und in kleinen Gruppen quer über die Wiesen verstreut, nie auf Wegen, am Fluss, bei den Turmplätzen oder in der Burg
	FRandomStream Random(777);
	int32 Spots = 0;
	for (int32 Try = 0; Try < 2000 && Spots < 120; ++Try)
	{
		const double Cx = Random.FRandRange(-7900.0, -2800.0);
		const double Cy = Random.FRandRange(-5800.0, 5800.0);
		if (!IsFreeSpot(Cx, Cy))
		{
			continue;
		}
		++Spots;
		const int32 Count = Random.RandRange(1, 4);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const double X = Cx + Random.FRandRange(-90.0, 90.0);
			const double Y = Cy + Random.FRandRange(-90.0, 90.0);
			if (!IsFreeSpot(X, Y))
			{
				continue;
			}
			const float Scale = Random.FRandRange(0.7f, 1.5f);
			Component->AddInstance(FTransform(FRotator(0.f, Random.FRand() * 360.f, 0.f), FVector(X, Y, LATerrain::Height(X, Y) - 1.0), FVector(Scale)), true);
		}
	}
}

void ALAAmbience::SpawnTuftsAndBushes()
{
	UStaticMesh* TuftMesh = LoadWorldMesh(TEXT("SM_LATuft"));
	UStaticMesh* BushMesh = LoadWorldMesh(TEXT("SM_LABush"));
	UStaticMesh* RockMesh = LoadWorldMesh(TEXT("SM_LARock"));
	auto MakeComponent = [this](UStaticMesh* Shape)
	{
		UHierarchicalInstancedStaticMeshComponent* Component = NewObject<UHierarchicalInstancedStaticMeshComponent>(this, NAME_None, RF_Transient);
		Component->SetStaticMesh(Shape);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCanEverAffectNavigation(false);
		Component->SetCastShadow(false);
		Component->SetupAttachment(GetRootComponent());
		Component->RegisterComponent();
		Instanced.Add(Component);
		return Component;
	};
	FRandomStream Random(2718);
	UHierarchicalInstancedStaticMeshComponent* Tufts = TuftMesh ? MakeComponent(TuftMesh) : nullptr;
	UHierarchicalInstancedStaticMeshComponent* Bushes = BushMesh ? MakeComponent(BushMesh) : nullptr;
	UHierarchicalInstancedStaticMeshComponent* Rocks = RockMesh ? MakeComponent(RockMesh) : nullptr;
	// Gras entlang der Wegränder (dichter) und verstreut auf den Wiesen
	for (int32 Try = 0; Try < 15500 && Tufts; ++Try)
	{
		const double X = Random.FRandRange(-8100.0, LALayout::ShieldCenterX - LALayout::ShieldRadius - 100.0);
		const double Y = Random.FRandRange(-5900.0, 5900.0);
		const double RoadDistance = LATerrain::RoadDistance(X, Y);
		const bool bEdge = RoadDistance > 170.0 && RoadDistance < 290.0;
		if (!IsFreeSpot(X, Y) && !(bEdge && LATerrain::RiverDistance(X, Y) > 760.0 && X > -8000.0 && !NearTowerSite(X, Y)))
		{
			continue;
		}
		if (!bEdge && Random.FRand() > 0.32f)
		{
			continue;
		}
		const float Scale = Random.FRandRange(0.8f, 1.7f);
		Tufts->AddInstance(FTransform(FRotator(0.f, Random.FRand() * 360.f, 0.f), FVector(X, Y, LATerrain::Height(X, Y) - 1.0), FVector(Scale, Scale, Scale * Random.FRandRange(0.8f, 1.3f))), true);
	}
	// Büsche und kleine Felsen, einzeln und in Gruppen
	for (int32 Group = 0; Group < 122; ++Group)
	{
		const double Cx = Random.FRandRange(-7800.0, -2800.0);
		const double Cy = Random.FRandRange(-5800.0, 5800.0);
		if (!IsFreeSpot(Cx, Cy))
		{
			continue;
		}
		const int32 Count = Random.RandRange(1, 3);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const double X = Cx + Random.FRandRange(-120.0, 120.0);
			const double Y = Cy + Random.FRandRange(-120.0, 120.0);
			if (!IsFreeSpot(X, Y))
			{
				continue;
			}
			if (Group % 3 == 0 && Rocks)
			{
				const float Scale = Random.FRandRange(0.35f, 0.9f);
				Rocks->AddInstance(FTransform(FRotator(0.f, Random.FRand() * 360.f, 0.f), FVector(X, Y, LATerrain::Height(X, Y) - 4.0), FVector(Scale)), true);
			}
			else if (Bushes)
			{
				const float Scale = Random.FRandRange(0.8f, 1.5f);
				Bushes->AddInstance(FTransform(FRotator(0.f, Random.FRand() * 360.f, 0.f), FVector(X, Y, LATerrain::Height(X, Y) - 1.0), FVector(Scale)), true);
			}
		}
	}
}

void ALAAmbience::SpawnBirds()
{
	UStaticMesh* BodyMesh = LoadWorldMesh(TEXT("SM_LABirdBody"));
	UStaticMesh* WingMesh = LoadWorldMesh(TEXT("SM_LABirdWing"));
	UStaticMesh* TipMesh = LoadWorldMesh(TEXT("SM_LABirdWingTip"));
	if (!BodyMesh || !WingMesh || !TipMesh)
	{
		return;
	}
	auto MakePart = [this](UStaticMesh* Shape, USceneComponent* Parent)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
		Part->SetStaticMesh(Shape);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetCastShadow(false);
		Part->SetupAttachment(Parent ? Parent : GetRootComponent());
		Part->RegisterComponent();
		return Part;
	};
	FRandomStream Random(31337);
	for (int32 Index = 0; Index < 12; ++Index)
	{
		FBird Bird;
		Bird.Center = FVector2D(Random.FRandRange(-7000.0, -3500.0), Random.FRandRange(-5000.0, 5000.0));
		Bird.Radius = Random.FRandRange(500.0, 1300.0);
		Bird.Height = Random.FRandRange(1500.0, 2700.0);
		Bird.Speed = Random.FRandRange(0.12f, 0.22f) * (Random.FRand() < 0.5f ? 1.f : -1.f);
		Bird.Phase = Random.FRand() * UE_TWO_PI;
		Bird.Body = MakePart(BodyMesh, nullptr);
		Bird.Body->SetRelativeScale3D(FVector(2.2f));
		// Beide Flügel hängen an Schulter-Wurzeln; die rechte Wurzel ist an der Körperachse gespiegelt. Beide Flügel bekommen exakt dieselbe
		// Drehung, die Spiegelung macht die rechte Seite gegengleich (immer parallel zur linken, ohne eigene Animation).
		auto MakeRoot = [this](USceneComponent* Parent)
		{
			USceneComponent* Root = NewObject<USceneComponent>(this, NAME_None, RF_Transient);
			Root->SetupAttachment(Parent);
			Root->RegisterComponent();
			return Root;
		};
		Bird.RootLeft = MakeRoot(Bird.Body);
		Bird.RootRight = MakeRoot(Bird.Body);
		Bird.RootLeft->SetRelativeLocation(FVector(2.f, 0.f, 3.f));
		Bird.RootRight->SetRelativeLocation(FVector(2.f, 0.f, 3.f));
		Bird.RootRight->SetRelativeScale3D(FVector(1.f, -1.f, 1.f));
		Bird.WingLeft = MakePart(WingMesh, Bird.RootLeft);
		Bird.WingRight = MakePart(WingMesh, Bird.RootRight);
		Bird.WingLeft->SetRelativeLocation(FVector(0.f, 4.f, 0.f));
		Bird.WingRight->SetRelativeLocation(FVector(0.f, 4.f, 0.f));
		Bird.TipLeft = MakePart(TipMesh, Bird.WingLeft);
		Bird.TipRight = MakePart(TipMesh, Bird.WingRight);
		Bird.TipLeft->SetRelativeLocation(FVector(-0.4f, 22.f, 0.f));
		Bird.TipRight->SetRelativeLocation(FVector(-0.4f, 22.f, 0.f));
		Birds.Add(Bird);
	}
}

void ALAAmbience::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	for (FBird& Bird : Birds)
	{
		if (!Bird.Body)
		{
			continue;
		}
#if !UE_BUILD_SHIPPING
		// Entwicklung: -LABirdShot hält den ersten Vogel bei (-3000, 0, 520) fest, damit man ihn aus der Nähe fotografieren kann
		static const bool bShot = FParse::Param(FCommandLine::Get(), TEXT("LABirdShot"));
		if (bShot && &Bird == &Birds[0])
		{
			Bird.Body->SetWorldLocationAndRotation(FVector(-3000.0, 0.0, 520.0), FRotator(0.f, 20.f, -10.f));
			const float BeatShot = Age * 8.f;
			const float ArmShot = 8.f + 36.f * FMath::Sin(BeatShot);
			const float HandShot = ArmShot * 0.4f + 34.f * FMath::Sin(BeatShot - 1.0f);
			Bird.WingLeft->SetRelativeRotation(FRotator(0.f, 0.f, ArmShot));
			Bird.WingRight->SetRelativeRotation(FRotator(0.f, 0.f, ArmShot));
			Bird.TipLeft->SetRelativeRotation(FRotator(0.f, 0.f, HandShot));
			Bird.TipRight->SetRelativeRotation(FRotator(0.f, 0.f, HandShot));
			continue;
		}
#endif
		const float Angle = Bird.Phase + Age * Bird.Speed;
		const FVector Position(Bird.Center.X + FMath::Cos(Angle) * Bird.Radius, Bird.Center.Y + FMath::Sin(Angle) * Bird.Radius,
			Bird.Height + 40.f * FMath::Sin(Age * 0.9f + Bird.Phase));
		// Flugrichtung = Tangente; Neigung in der Kurve
		const float Direction = Bird.Speed >= 0.f ? 1.f : -1.f;
		const float Yaw = FMath::RadiansToDegrees(Angle) + 90.f * Direction;
		Bird.Body->SetWorldLocationAndRotation(Position, FRotator(0.f, Yaw, -12.f * Direction));
		// Flügelschlag: Armflügel schlägt, der Handflügel folgt mit Verzögerung und knickt dabei ab; zwischendurch Gleitphasen
		const float Beat = Age * 8.f + Bird.Phase * 3.f;
		const float Glide = FMath::Clamp(FMath::Sin(Age * 0.45f + Bird.Phase * 2.f) * 2.5f + 0.6f, 0.f, 1.f);   // 0 gleiten, 1 schlagen
		const float Arm = (8.f + 36.f * Glide * FMath::Sin(Beat));
		const float Hand = Arm * 0.4f + 34.f * Glide * FMath::Sin(Beat - 1.0f);
		Bird.WingLeft->SetRelativeRotation(FRotator(0.f, 0.f, Arm));
		Bird.WingRight->SetRelativeRotation(FRotator(0.f, 0.f, Arm));
		Bird.TipLeft->SetRelativeRotation(FRotator(0.f, 0.f, Hand));
		Bird.TipRight->SetRelativeRotation(FRotator(0.f, 0.f, Hand));
	}
}

void ALAAmbience::RebuildFence(int32 Stage)
{
	if (FenceComponent)
	{
		Instanced.Remove(FenceComponent);
		FenceComponent->DestroyComponent();
		FenceComponent = nullptr;
	}
	SpawnBorderFence(Stage);
}

void ALAAmbience::SpawnBorderFence(int32 Stage)
{
	UStaticMesh* FenceMesh = LoadWorldMesh(TEXT("SM_LAFence"));
	if (!FenceMesh)
	{
		return;
	}
	UHierarchicalInstancedStaticMeshComponent* Fence = NewObject<UHierarchicalInstancedStaticMeshComponent>(this, NAME_None, RF_Transient);
	Fence->SetStaticMesh(FenceMesh);
	Fence->SetCollisionEnabled(ECollisionEnabled::NoCollision);   // die Grenze hält die Spielfigur (ClampToPlayArea), der Zaun zeigt sie nur
	Fence->SetCanEverAffectNavigation(false);
	Fence->SetCastShadow(false);
	Fence->SetupAttachment(GetRootComponent());
	Fence->RegisterComponent();
	Instanced.Add(Fence);
	FenceComponent = Fence;
	constexpr double Segment = 300.0;   // Länge von SM_LAFence
	const double Edge = LALayout::PlayMaxAbsYForStage(Stage) + 50.0;
	for (const double Side : { -1.0, 1.0 })
	{
		for (double X = LALayout::PlayMinX; X < LALayout::ShieldCenterX + LALayout::ShieldRadius; X += Segment)
		{
			const double Y = Side * Edge;
			if (LATerrain::RiverDistance(X + Segment * 0.5, Y) < 140.0)
			{
				continue;   // nicht mitten im Wasser
			}
			const double H0 = LATerrain::Height(X, Y);
			const double H1 = LATerrain::Height(X + Segment, Y);
			const FRotator Tilt(FMath::RadiansToDegrees(FMath::Atan2(H1 - H0, Segment)), 0.0, 0.0);
			Fence->AddInstance(FTransform(Tilt, FVector(X, Y, H0 - 8.0)), true);
		}
	}
}
