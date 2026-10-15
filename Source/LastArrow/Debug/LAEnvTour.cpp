#include "Debug/LAEnvTour.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/PlatformMisc.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"

bool ALAEnvTour::bActive = false;
bool ALAEnvTour::bStudio = false;

ALAEnvTour::ALAEnvTour()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
}

void ALAEnvTour::BeginPlay()
{
	Super::BeginPlay();
	FString Arg;
	FParse::Value(FCommandLine::Get(), TEXT("LAEnvTour="), Arg, false);
	FParse::Value(FCommandLine::Get(), TEXT("LAEnvTourTime="), Hold);
	TArray<FString> Items;
	Arg.ParseIntoArray(Items, TEXT(";"));
	for (const FString& Item : Items)
	{
		TArray<FString> V;
		Item.ParseIntoArray(V, TEXT(","));
		if (V.Num() >= 5)
		{
			Views.Add({ FVector(FCString::Atod(*V[0]), FCString::Atod(*V[1]), FCString::Atod(*V[2])), FRotator(FCString::Atod(*V[4]), FCString::Atod(*V[3]), 0.0) });
		}
	}
	bTrailer = FParse::Param(FCommandLine::Get(), TEXT("LATrailer"));
	if (bTrailer)
	{
		FParse::Value(FCommandLine::Get(), TEXT("LATrailerStart="), TrailerStart);
		BuildTrailerShots();
	}
	bActive = Views.Num() > 0 || bTrailer;
}

void ALAEnvTour::BuildTrailerShots()
{
	auto Fly = [this](float Dur, FVector A, FVector B, FVector LookA, FVector LookB, float FovA, float FovB)
	{
		FShot S; S.Duration = Dur; S.PosA = A; S.PosB = B; S.LookA = LookA; S.LookB = LookB; S.FovA = FovA; S.FovB = FovB;
		Shots.Add(S);
	};
	auto Orbit = [this](float Dur, FVector Center, float Radius, float Height, float A0, float A1, float Fov)
	{
		FShot S; S.Duration = Dur; S.bOrbit = true; S.Center = Center; S.Radius = Radius; S.Height = Height; S.AngleA = A0; S.AngleB = A1; S.FovA = Fov; S.FovB = Fov;
		Shots.Add(S);
	};
	Fly(6.f, FVector(-3500, -2500, 1500), FVector(-5200, -1200, 900), FVector(-8200, 0, 300), FVector(-8200, 0, 300), 62.f, 58.f);      // Burg aus der Luft
	Orbit(4.f, FVector(-7650, -1640, 300), 600.f, 330.f, 160.f, 250.f, 58.f);   // Kanonenturm
	Orbit(4.f, FVector(-7650, -760, 300), 600.f, 330.f, 110.f, 200.f, 58.f);    // Frostturm
	Orbit(4.f, FVector(-7650, -440, 300), 600.f, 330.f, 200.f, 290.f, 58.f);    // Münzturm
	Fly(6.f, FVector(-7300, 0, 220), FVector(-7000, 200, 260), FVector(-4500, 0, 250), FVector(-4000, -100, 250), 66.f, 62.f);   // Kobolde stürmen heran
	Fly(6.f, FVector(-6500, 900, 1000), FVector(-6800, 900, 1000), FVector(-5200, 0, 1300), FVector(-7200, 0, 1300), 55.f, 55.f);   // Vögel tragen Kobolde
	Fly(6.f, FVector(-8000, -300, 500), FVector(-7800, 300, 450), FVector(-7000, 0, 150), FVector(-7000, 0, 150), 60.f, 56.f);   // Kampf am Tor
	Orbit(6.f, FVector(-7650, 760, 300), 800.f, 450.f, 120.f, 230.f, 55.f);   // Frostzauber auf Türme
	Fly(6.f, FVector(-8200, 0, 350), FVector(-9500, 0, 2200), FVector(-6000, 0, 200), FVector(-5000, 0, 100), 58.f, 70.f);   // Rückzug in die Weite
}

void ALAEnvTour::TickTrailer(float DeltaSeconds)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn || Shots.IsEmpty())
	{
		return;
	}
	const float GameTime = GetWorld()->GetTimeSeconds();
	Pawn->SetActorHiddenInGame(true);
	if (UCharacterMovementComponent* Move = Pawn->FindComponentByClass<UCharacterMovementComponent>())
	{
		Move->GravityScale = 0.f;
		Move->Velocity = FVector::ZeroVector;
	}
	// Vor dem Start hält die Kamera am ersten Bild, damit alles geladen und die Türme gebaut sind
	const bool bRecording = GameTime >= TrailerStart;
	if (bRecording)
	{
		TrailerTime += DeltaSeconds;
	}
	float Remaining = TrailerTime;
	const FShot* Shot = &Shots[0];
	float Local = 0.f;
	bool bEnded = true;
	for (const FShot& S : Shots)
	{
		if (Remaining < S.Duration)
		{
			Shot = &S;
			Local = Remaining / S.Duration;
			bEnded = false;
			break;
		}
		Remaining -= S.Duration;
	}
	if (bEnded)
	{
		FPlatformMisc::RequestExit(false);
		return;
	}
	const float Ease = Local * Local * (3.f - 2.f * Local);
	FVector Pos, Look;
	if (Shot->bOrbit)
	{
		const float Angle = FMath::DegreesToRadians(FMath::Lerp(Shot->AngleA, Shot->AngleB, Local));
		Pos = Shot->Center + FVector(FMath::Cos(Angle) * Shot->Radius, FMath::Sin(Angle) * Shot->Radius, 0.f);
		Pos.Z = Shot->Height;
		Look = Shot->Center + FVector(0.f, 0.f, 90.f);
	}
	else
	{
		Pos = FMath::Lerp(Shot->PosA, Shot->PosB, Ease);
		Look = FMath::Lerp(Shot->LookA, Shot->LookB, Ease);
	}
	Pawn->SetActorLocation(Pos - FVector(0.0, 0.0, 70.0), false, nullptr, ETeleportType::TeleportPhysics);
	PC->SetControlRotation((Look - Pos).Rotation());
	if (UCameraComponent* Camera = Pawn->FindComponentByClass<UCameraComponent>())
	{
		Camera->SetFieldOfView(FMath::Lerp(Shot->FovA, Shot->FovB, Ease));
	}
	if (bRecording)
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Trailer/f_%05d.png"), TrailerFrame++), false, false);
	}
}

void ALAEnvTour::EndPlay(const EEndPlayReason::Type Reason)
{
	bActive = false;
	Super::EndPlay(Reason);
}

void ALAEnvTour::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bTrailer)
	{
		TickTrailer(DeltaSeconds);
		return;
	}
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn || Views.IsEmpty())
	{
		return;
	}
	Time += DeltaSeconds;
	const FView& View = Views[int32(Time / FMath::Max(Hold, 0.5f)) % Views.Num()];
	Pawn->SetActorHiddenInGame(true);
	if (UCharacterMovementComponent* Move = Pawn->FindComponentByClass<UCharacterMovementComponent>())
	{
		Move->GravityScale = 0.f;
		Move->Velocity = FVector::ZeroVector;
	}
	Pawn->SetActorLocation(View.Location - FVector(0.0, 0.0, 70.0), false, nullptr, ETeleportType::TeleportPhysics);
	PC->SetControlRotation(View.Rotation);
}
