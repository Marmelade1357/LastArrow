#include "Towers/LACoinBurst.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

ALACoinBurst::ALACoinBurst()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Text = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Text"));
	Text->SetupAttachment(GetRootComponent());
	Text->SetHorizontalAlignment(EHTA_Center);
	Text->SetVerticalAlignment(EVRTA_TextCenter);
	Text->SetWorldSize(34.f);
	Text->SetTextRenderColor(FColor(255, 215, 70));
	Text->SetCastShadow(false);
}

ALACoinBurst* ALACoinBurst::Spawn(UWorld* World, const FVector& Location, int32 Gold)
{
	if (!World)
	{
		return nullptr;
	}
	ALACoinBurst* Burst = World->SpawnActor<ALACoinBurst>(Location, FRotator::ZeroRotator);
	if (!Burst)
	{
		return nullptr;
	}
	Burst->Text->SetText(FText::FromString(FString::Printf(TEXT("+%d"), Gold)));
	UStaticMesh* CoinMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Towers/SM_LATowerCoinBit.SM_LATowerCoinBit"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	const int32 Count = FMath::Clamp(4 + Gold / 6, 5, 12);
	for (int32 Index = 0; Index < Count && CoinMesh; ++Index)
	{
		UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(Burst, NAME_None, RF_Transient);
		Mesh->SetStaticMesh(CoinMesh);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetCastShadow(false);
		Mesh->SetupAttachment(Burst->GetRootComponent());
		Mesh->RegisterComponent();
		Mesh->SetRelativeScale3D(FVector(1.1f));
		FBit Bit;
		Bit.Mesh = Mesh;
		const float Angle = FMath::FRandRange(0.f, UE_TWO_PI);
		Bit.Velocity = FVector(FMath::Cos(Angle) * FMath::FRandRange(60.f, 150.f), FMath::Sin(Angle) * FMath::FRandRange(60.f, 150.f), FMath::FRandRange(320.f, 520.f));
		Bit.Spin = FMath::FRandRange(360.f, 900.f) * (FMath::RandBool() ? 1.f : -1.f);
		Burst->Bits.Add(Bit);
	}
	return Burst;
}

void ALACoinBurst::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	for (FBit& Bit : Bits)
	{
		Bit.Velocity.Z -= 980.f * DeltaSeconds;
		Bit.Mesh->AddRelativeLocation(Bit.Velocity * DeltaSeconds);
		Bit.Mesh->AddLocalRotation(FRotator(Bit.Spin * DeltaSeconds, 0.f, Bit.Spin * 0.4f * DeltaSeconds));
		const float Shrink = FMath::Clamp((Lifetime - Age) / 0.3f, 0.f, 1.f);
		Bit.Mesh->SetRelativeScale3D(FVector(1.1f * Shrink));
	}
	// Das "+Gold" steigt auf, blickt zum Spieler und verblasst
	Text->AddRelativeLocation(FVector(0.f, 0.f, 70.f * DeltaSeconds));
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (PC->PlayerCameraManager)
		{
			const FVector ToCamera = PC->PlayerCameraManager->GetCameraLocation() - Text->GetComponentLocation();
			Text->SetWorldRotation(FRotator(0.f, ToCamera.Rotation().Yaw, 0.f));
		}
	}
	const float Fade = FMath::Clamp((Lifetime - Age) / 0.5f, 0.f, 1.f);
	Text->SetTextRenderColor(FColor(255, 215, 70, uint8(255.f * Fade)));
	Text->SetWorldSize(34.f * (0.8f + 0.2f * Fade));
	if (Age >= Lifetime)
	{
		Destroy();
	}
}
