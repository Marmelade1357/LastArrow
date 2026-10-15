#include "World/LAShopBuilding.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Components/TextRenderComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Materials/MaterialInterface.h"

ALAShopBuilding::ALAShopBuilding()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

ALAShopBuilding* ALAShopBuilding::Find(UWorld* World)
{
	for (TActorIterator<ALAShopBuilding> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

void ALAShopBuilding::BeginPlay()
{
	Super::BeginPlay();
	// Das Tripo-Modell des Waffenhändlers (Art/Tripo/Stall) hat Vorrang; ohne es bleibt der selbstgebaute Stand
	UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Tripo/Stall/Stall.Stall"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	const bool bTripo = Shape != nullptr;
	if (!Shape)
	{
		Shape = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Castle/SM_LAShop.SM_LAShop"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	}
	MarkerHeight = bTripo ? 400.f : 430.f;
	if (!Shape)
	{
		return;
	}
	UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
	Component->SetStaticMesh(Shape);
	Component->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	Component->SetCanEverAffectNavigation(false);
	Component->SetupAttachment(GetRootComponent());
	Component->RegisterComponent();

	// Markierung: drehende Goldmünze und Schriftzug über dem Dach
	if (UStaticMesh* Disc = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), nullptr, LOAD_Quiet | LOAD_NoWarn))
	{
		Coin = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
		Coin->SetStaticMesh(Disc);
		Coin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Coin->SetCanEverAffectNavigation(false);
		Coin->SetCastShadow(false);
		Coin->SetupAttachment(GetRootComponent());
		Coin->SetRelativeScale3D(FVector(0.75f, 0.75f, 0.09f));
		Coin->SetRelativeLocation(FVector(0.f, 0.f, MarkerHeight));
		if (UMaterialInterface* Gold = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/LastArrow/Art/Ducks/M_LAGold.M_LAGold"), nullptr, LOAD_Quiet | LOAD_NoWarn))
		{
			Coin->SetMaterial(0, Gold);
		}
		Coin->RegisterComponent();
	}
	Label = NewObject<UTextRenderComponent>(this, NAME_None, RF_Transient);
	Label->SetText(FText::FromString(TEXT("WAFFENHÄNDLER")));
	Label->SetTextRenderColor(FColor(255, 214, 80));
	Label->SetWorldSize(46.f);
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetCastShadow(false);
	Label->SetupAttachment(GetRootComponent());
	Label->SetRelativeLocation(FVector(0.f, 0.f, MarkerHeight + 60.f));
	Label->RegisterComponent();
}

void ALAShopBuilding::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (Coin)
	{
		Coin->SetRelativeLocation(FVector(0.f, 0.f, MarkerHeight + 10.f * FMath::Sin(Age * 1.6f)));
		Coin->SetRelativeRotation(FRotator(90.f, Age * 80.f, 0.f));   // Scheibe steht aufrecht und dreht sich
	}
	if (Label)
	{
		if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
		{
			if (PC->PlayerCameraManager)
			{
				const FVector ToCamera = PC->PlayerCameraManager->GetCameraLocation() - Label->GetComponentLocation();
				Label->SetWorldRotation(FRotator(0.f, ToCamera.Rotation().Yaw, 0.f));
			}
		}
	}
}
