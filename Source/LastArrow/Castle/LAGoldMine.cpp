#include "Castle/LAGoldMine.h"
#include "Towers/LACoinBurst.h"
#include "Castle/LATreasureVault.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/LAGameState.h"
#include "Core/LASfx.h"
#include "Engine/StaticMesh.h"
#include "Engine/CollisionProfile.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"
#include "Components/BoxComponent.h"
#include "PhysicsEngine/BodySetup.h"
#include "LastArrow.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Weapons/LAImpactFx.h"
#include "Weapons/LAImpactFxMath.h"

ALAGoldMine::ALAGoldMine()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	bReplicates = true;
	bAlwaysRelevant = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Root);
	Glow->SetRelativeLocation(FVector(80.f, 0.f, 90.f));
	Glow->SetIntensity(3500.f);
	Glow->SetAttenuationRadius(520.f);
	Glow->SetLightColor(FLinearColor(1.f, 0.72f, 0.2f));
	Glow->SetCastShadows(false);
}

UStaticMeshComponent* ALAGoldMine::AddPart(const TCHAR* Name, UStaticMesh* Mesh, const FVector& Location, const FVector& Scale, const FLinearColor& Color, const FRotator& Rotation)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this, Name);
	Part->SetupAttachment(Root);
	Part->SetStaticMesh(Mesh);
	Part->SetRelativeLocationAndRotation(Location, Rotation);
	Part->SetRelativeScale3D(Scale);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCanEverAffectNavigation(false);
	Part->SetCastShadow(true);
	Part->RegisterComponent();
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"), nullptr, LOAD_Quiet | LOAD_NoWarn))
	{
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Base, Part);
		Material->SetVectorParameterValue(TEXT("Color"), Color);
		Part->SetMaterial(0, Material);
	}
	return Part;
}

void ALAGoldMine::BeginPlay()
{
	Super::BeginPlay();

	// Aussehen aus Grundformen (Architektur 8): Steinsockel mit Stolleneingang, Holzrahmen, Loren-Kiste voller Gold
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UStaticMesh* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	if (!Cube || !Sphere || !Cone)
	{
		return;
	}
	const FLinearColor Stone(0.09f, 0.085f, 0.1f);
	const FLinearColor Wood(0.16f, 0.08f, 0.03f);
	const FLinearColor Dark(0.005f, 0.005f, 0.008f);
	const FLinearColor Gold(1.f, 0.62f, 0.05f);

	// Das Modell (Felshuegel, Stollen, Schienen, Lore, Laterne) kommt aus dem Editor-Befehl LABuildCastle; ohne Modell bleiben die Grundformen
	// Das Tripo-Modell (Art/Tripo/Mine) hat Vorrang; ohne es bleibt das selbstgebaute
	const UStaticMesh* Model = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Tripo/Mine/Mine.Mine"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	if (!Model)
	{
		Model = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Towers/SM_LAGoldMine.SM_LAGoldMine"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	}
	if (Model)
	{
		UStaticMeshComponent* Body = NewObject<UStaticMeshComponent>(this, TEXT("Model"));
		Body->SetupAttachment(Root);
		Body->SetStaticMesh(const_cast<UStaticMesh*>(Model));
		const bool bTripoModel = Model->GetPathName().Contains(TEXT("/Tripo/"));
		// Das Tripo-Modell blockiert mit seiner echten Form (Spieler, Kobolde, Pfeile); die alte Mine bleibt ohne Kollision
		Body->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		Body->SetCanEverAffectNavigation(false);
		Body->RegisterComponent();
		const bool bTripoMine = Model->GetPathName().Contains(TEXT("/Tripo/"));
		bHasTripoModel = bTripoMine;
		if (bTripoMine)
		{
			// Der Fels war zu flach: nach hinten tiefer machen (die Vorderseite mit Portal und Lore bleibt stehen)
			Body->SetRelativeScale3D(FVector(1.5f, 1.f, 1.f));
			Body->SetRelativeLocation(FVector(-82.f, 0.f, 0.f));
		}
		if (bTripoMine)
		{
			// Kollision: ein Kasten für den Felshügel (hinten, die Lore und die Schienen vorn bleiben frei) und je ein Pfosten für das Portal
			const FBox Raw = Model->GetBoundingBox();
			const FVector Min = FVector(Raw.Min.X * 1.5, Raw.Min.Y, Raw.Min.Z) + FVector(-82.0, 0.0, 0.0);
			const FVector Size = FVector(Raw.GetSize().X * 1.5, Raw.GetSize().Y, Raw.GetSize().Z);
			UE_LOG(LogTemp, Display, TEXT("Mine Maße: Min %s, Größe %s"), *Min.ToString(), *Size.ToString());
			UBoxComponent* Rock = NewObject<UBoxComponent>(this, TEXT("RockBlock"));
			Rock->SetupAttachment(Root);
			const double RockDepth = Size.X * 0.58;
			Rock->SetBoxExtent(FVector(RockDepth * 0.5, Size.Y * 0.46, Size.Z * 0.5));
			Rock->SetRelativeLocation(Min + FVector(RockDepth * 0.5, Size.Y * 0.5, Size.Z * 0.5));
			Rock->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
			Rock->SetCanEverAffectNavigation(true);
			Rock->RegisterComponent();
			if (FParse::Param(FCommandLine::Get(), TEXT("LAMineMarker")))
			{
				Rock->SetHiddenInGame(false);
				Rock->ShapeColor = FColor::Cyan;
				DrawDebugBox(GetWorld(), Rock->GetComponentLocation(), Rock->GetScaledBoxExtent(), Rock->GetComponentQuat(), FColor::Cyan, true, -1.f, 0, 2.f);
			}
		}
		if (bTripoMine && FParse::Param(FCommandLine::Get(), TEXT("LAMineMarker")))
		{
			AddPart(TEXT("Marker"), Sphere, FVector(CartForward, CartRight, 95.f), FVector(0.3f), FLinearColor(1.f, 0.f, 0.f));
		}
		Glow->SetRelativeLocation(bTripoMine ? FVector(190.f, 60.f, 90.f) : FVector(165.f, 80.f, 120.f));
		NuggetScale = 0.22f;
		for (int32 i = 0; i < (bTripoMine ? 0 : 5); ++i)   // das Tripo-Modell bringt sein Gold in der Lore selbst mit
		{
			// Das Tripo-Modell trägt seine Lore am Eingang: die Goldstücke steigen von dort auf
			const FVector Offset(bTripoMine ? 120.f + 10.f * (i % 3) : 218.f + 14.f * (i % 3), 12.f * (i - 2) - (bTripoMine ? 30.f : 0.f), (bTripoMine ? 60.f : 58.f) + 5.f * (i % 2));
			Nuggets.Add(AddPart(*FString::Printf(TEXT("Nugget%d"), i), Sphere, Offset, FVector(0.22f), Gold));
		}
		return;
	}
	AddPart(TEXT("Hill"), Sphere, FVector(0.f, 0.f, 60.f), FVector(3.6f, 3.2f, 1.9f), Stone);
	AddPart(TEXT("Entrance"), Cube, FVector(150.f, 0.f, 50.f), FVector(0.3f, 1.1f, 1.0f), Dark);
	AddPart(TEXT("PostL"), Cube, FVector(158.f, -75.f, 55.f), FVector(0.25f, 0.18f, 1.25f), Wood);
	AddPart(TEXT("PostR"), Cube, FVector(158.f, 75.f, 55.f), FVector(0.25f, 0.18f, 1.25f), Wood);
	AddPart(TEXT("Beam"), Cube, FVector(158.f, 0.f, 118.f), FVector(0.25f, 1.9f, 0.2f), Wood);
	AddPart(TEXT("Cart"), Cube, FVector(235.f, 0.f, 28.f), FVector(0.9f, 0.7f, 0.4f), Wood);
	for (int32 i = 0; i < 5; ++i)
	{
		const FVector Offset(225.f + 22.f * (i % 3 - 1), 18.f * (i - 2), 62.f + 6.f * (i % 2));
		Nuggets.Add(AddPart(*FString::Printf(TEXT("Nugget%d"), i), Sphere, Offset, FVector(0.28f), Gold));
	}
	AddPart(TEXT("Pickaxe"), Cone, FVector(205.f, 95.f, 30.f), FVector(0.1f, 0.1f, 0.7f), Wood, FRotator(0.f, 0.f, 70.f));
}

void ALAGoldMine::InitMine(ALATreasureVault* InVault, int32 InGoldPerPayout, float InInterval)
{
	Vault = InVault;
	GoldPerPayout = FMath::Max(1, InGoldPerPayout);
	Interval = FMath::Max(0.5f, InInterval);
}

void ALAGoldMine::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bHasTripoModel && !bProbed && GetGameTimeSinceCreation() > 1.f && FParse::Param(FCommandLine::Get(), TEXT("LAMineMarker")))
	{
		bProbed = true;
			// Kontrolle der Kollision: Kapsel (wie die Spielfigur) von vorn gegen die Mine schieben
		FHitResult Hit;
		FCollisionQueryParams Query(NAME_None, false);
		Query.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this, 0));
		const FVector From = GetActorLocation() + FVector(0.0, 0.0, 140.0) + GetActorForwardVector() * 450.0;
		const FVector To = GetActorLocation() + FVector(0.0, 0.0, 140.0) - GetActorForwardVector() * 150.0;
		const bool bHit = GetWorld()->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_LA_Player, FCollisionShape::MakeCapsule(34.f, 90.f), Query);
		{
			TArray<UStaticMeshComponent*> Comps; GetComponents(Comps);
			for (UStaticMeshComponent* C : Comps)
			{
				if (C->GetName() == TEXT("Model") && C->GetStaticMesh() && C->GetStaticMesh()->GetBodySetup())
				{
					UE_LOG(LogTemp, Display, TEXT("Mine Body: Trace %d, Profil %s, Enabled %d, Kasten %d"), int32(C->GetStaticMesh()->GetBodySetup()->CollisionTraceFlag), *C->GetCollisionProfileName().ToString(), int32(C->GetCollisionEnabled()), C->GetStaticMesh()->GetBodySetup()->AggGeom.BoxElems.Num());
				}
			}
		}
		UE_LOG(LogTemp, Display, TEXT("Mine Kollision bei %s: %s, Abstand zur Mitte %.0f cm, Objekt %s"), *GetActorLocation().ToString(), bHit ? TEXT("blockiert") : TEXT("FREI"), bHit ? FVector::Dist2D(Hit.Location, GetActorLocation()) : 0.0, bHit && Hit.GetActor() ? *(Hit.GetActor()->GetName() + TEXT(" ") + Hit.GetActor()->GetActorLocation().ToString()) : TEXT("-"));
	}
	// Beim Auszahlen pulsieren Licht und Gold kurz
	PulseAge += DeltaSeconds;
	const float Pulse = FMath::Clamp(1.f - PulseAge / 0.5f, 0.f, 1.f);
	Glow->SetIntensity(3500.f + 9000.f * Pulse);
	for (UStaticMeshComponent* Nugget : Nuggets)
	{
		if (Nugget)
		{
			Nugget->SetRelativeScale3D(FVector((Nuggets.Num() ? NuggetScale : 0.28f) * (1.f + 0.25f * Pulse)));
		}
	}

	if (!HasAuthority() || !Vault || Vault->IsHeartDestroyed())
	{
		return;
	}
	// Nur während einer Welle; Vorbereitung, Belohnung und Ende pausieren die Mine (kein Abwarten für Gold)
	const ALAGameState* State = GetWorld()->GetGameState<ALAGameState>();
	if (State)
	{
		const ELARunPhase Phase = State->GetRunPhase();
		if (Phase != ELARunPhase::Wave)
		{
			return;
		}
	}
	Timer += DeltaSeconds;
	if (Timer >= Interval)
	{
		Timer -= Interval;
		Vault->AddGold(GoldPerPayout);
		TotalPaid += GoldPerPayout;
		Multicast_Payout();
	}
}

void ALAGoldMine::Multicast_Payout_Implementation()
{
	PulseAge = 0.f;
	// Bei der Tripo-Mine steigt das Gold aus der Lore auf (vorn rechts am Eingang), sonst vor dem Eingang
	const FVector At = bHasTripoModel
		? GetActorLocation() + GetActorForwardVector() * CartForward + GetActorRightVector() * CartRight + FVector(0.0, 0.0, 95.0)
		: GetActorLocation() + GetActorForwardVector() * 230.f + FVector(0.0, 0.0, 80.0);
	ALAImpactFx::Spawn(GetWorld(), At, FVector::UpVector, LAFx::EKind::Spark, FLinearColor(1.f, 0.8f, 0.2f));
	if (bHasTripoModel)
	{
		ALACoinBurst::Spawn(GetWorld(), At, GoldPerPayout);
	}
	ULASfxSubsystem::PlayAt(this, ELASfx::StickGround, At, 0.5f, 1.6f);
}
