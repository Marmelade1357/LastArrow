#include "Debug/LAShowcase.h"
#include "Combat/LAHealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Characters/LACharacterLibrary.h"
#include "Data/LADuckTypeData.h"
#include "Engine/GameInstance.h"
#include "Enemies/LADuckBase.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"

bool ALAShowcase::bActive = false;
FString ALAShowcase::Label;
bool ALAShowcase::bBuilderActive = false;

namespace
{
	/** Dauer jeder Phase in Sekunden. */
	constexpr float Durations[] = { 3.f, 3.5f, 3.f, 3.5f, 3.f, 3.f, 3.f, 2.5f, 3.f, 2.5f };
	const TCHAR* Names[] = { TEXT("Stehen"), TEXT("Schleichen"), TEXT("Rennen"), TEXT("Angriff (Keulenhieb)"), TEXT("Plündern"),
		TEXT("Treffer am Körper"), TEXT("Kopftreffer"), TEXT("Frost"), TEXT("Feuer"), TEXT("Tod") };
}

const TCHAR* ALAShowcase::PhaseName(EPhase Phase)
{
	return Names[int32(Phase)];
}

ALAShowcase::ALAShowcase()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
}

FVector ALAShowcase::GroundAt(const FVector& XY) const
{
	FHitResult Hit;
	const FVector From(XY.X, XY.Y, 4000.0);
	if (GetWorld()->LineTraceSingleByChannel(Hit, From, From - FVector(0.0, 0.0, 8000.0), ECC_Visibility))
	{
		return Hit.ImpactPoint;
	}
	return FVector(XY.X, XY.Y, 0.0);
}

void ALAShowcase::BeginPlay()
{
	Super::BeginPlay();
	bActive = true;
	bBuilderActive = bBuilder;

	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (APawn* Pawn = PC->GetPawn())
		{
			SavedPawnLocation = Pawn->GetActorLocation();
			SavedControlRotation = PC->GetControlRotation();
			bSavedPawnHidden = Pawn->IsHidden();
			if (const UCharacterMovementComponent* Move = Pawn->FindComponentByClass<UCharacterMovementComponent>())
			{
				SavedGravity = Move->GravityScale;
			}
			bSaved = true;
		}
	}
	if (bBuilder)
	{
		Stage = GroundAt(FVector(-7300.0, 0.0, 0.0));
		return;   // der Kobold entsteht mit SetBuilderRecipe
	}

	FString Wanted;
	FParse::Value(FCommandLine::Get(), TEXT("LAShowcase="), Wanted, false);
	const TCHAR* All[] = { TEXT("Standard"), TEXT("Tank"), TEXT("Speed"), TEXT("Berserker"), TEXT("Shield"), TEXT("Healer"), TEXT("Archer"), TEXT("Thief"), TEXT("Explosive"), TEXT("Elite"), TEXT("King"), TEXT("Spitter"), TEXT("FrogRider"), TEXT("SwampCrawler"), TEXT("SwampCaptain"), TEXT("SwampKing"), TEXT("Witch") };
	for (const TCHAR* Name : All)
	{
		if (Wanted.Equals(TEXT("All"), ESearchCase::IgnoreCase) || Wanted.Equals(Name, ESearchCase::IgnoreCase))
		{
			const FString Asset = FString::Printf(TEXT("DA_Duck_%s"), Name);
			if (ULADuckTypeData* Type = LoadObject<ULADuckTypeData>(nullptr, *FString::Printf(TEXT("/Game/LastArrow/Data/Ducks/%s.%s"), *Asset, *Asset)))
			{
				Types.Add(Type);
			}
		}
	}
	FString OnlyName;
	if (FParse::Value(FCommandLine::Get(), TEXT("LAShowcaseOnly="), OnlyName, false))
	{
		for (int32 i = 0; i < int32(EPhase::Count); ++i)
		{
			const FString Eng[] = { TEXT("Idle"), TEXT("Walk"), TEXT("Run"), TEXT("Attack"), TEXT("Loot"), TEXT("HitBody"), TEXT("HitHead"), TEXT("Frost"), TEXT("Fire"), TEXT("Death") };
			if (OnlyName.Equals(Eng[i], ESearchCase::IgnoreCase))
			{
				OnlyPhase = i;
			}
		}
	}
	// Bühne vor der Menschenburg auf dem flachen Platz (Architektur 7.11), weit weg von Wellen und Toren
	Stage = GroundAt(FVector(-7300.0, 0.0, 0.0));
	SpawnSubject();
}

void ALAShowcase::EndPlay(const EEndPlayReason::Type Reason)
{
	bActive = false;
	bBuilderActive = false;
	if (Subject)
	{
		Subject->Destroy();
		Subject = nullptr;
	}
	if (bSaved)
	{
		if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
		{
			if (APawn* Pawn = PC->GetPawn())
			{
				Pawn->SetActorHiddenInGame(bSavedPawnHidden);
				Pawn->SetActorLocation(SavedPawnLocation, false, nullptr, ETeleportType::TeleportPhysics);
				if (UCharacterMovementComponent* Move = Pawn->FindComponentByClass<UCharacterMovementComponent>())
				{
					Move->GravityScale = SavedGravity;
				}
				PC->SetControlRotation(SavedControlRotation);
			}
		}
	}
	Super::EndPlay(Reason);
}

void ALAShowcase::SetBuilderRecipe(const FLAKoboldRecipe& Recipe)
{
	UGameInstance* GameInstance = GetGameInstance();
	ULACharacterLibrary* Library = GameInstance ? GameInstance->GetSubsystem<ULACharacterLibrary>() : nullptr;
	if (!Library)
	{
		return;
	}
	BuilderType = Library->BuildType(Recipe);
	Types.Reset();
	Types.Add(BuilderType);
	if (Subject && IsValid(Subject) && BuilderTemplate == Recipe.Template)
	{
		Subject->ApplyPreviewType(BuilderType);   // gleiche Vorlage: live umbauen, die Animation läuft weiter
		return;
	}
	BuilderTemplate = Recipe.Template;
	TypeIndex = 0;
	SpawnSubject();
}

void ALAShowcase::SpawnSubject()
{
	if (Types.IsEmpty())
	{
		return;
	}
	if (Subject)
	{
		Subject->Destroy();
		Subject = nullptr;
	}
	ULADuckTypeData* Type = Types[TypeIndex % Types.Num()];
	const FTransform Transform(FRotator(0.f, 0.f, 0.f), Stage + FVector(0.0, 0.0, 120.0));
	ALADuckBase* Duck = GetWorld()->SpawnActorDeferred<ALADuckBase>(Type->DuckClass, Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Duck)
	{
		return;
	}
	Duck->AutoPossessAI = EAutoPossessAI::Disabled;   // wir steuern selbst, ohne KI
	Duck->InitDuck(Type, nullptr, 1000.f);            // viel Leben, damit Treffer nicht töten
	Duck->FinishSpawning(Transform);
	Duck->GetCharacterMovement()->bRunPhysicsWithNoController = true;
	Subject = Duck;
	EnterPhase(OnlyPhase >= 0 ? EPhase(OnlyPhase) : EPhase::Idle);
}

void ALAShowcase::EnterPhase(EPhase NewPhase)
{
	Phase = NewPhase;
	PhaseTime = 0.f;
	HitTimer = 0.f;
	if (!Subject)
	{
		return;
	}
	// Alles zurücksetzen und auf die Bühne stellen
	Subject->SetAttacking(false);
	Subject->SetLooting(false);
	Subject->SetRushing(false);
	Subject->SetPreviewSpeed(bBuilder && (NewPhase == EPhase::Walk || NewPhase == EPhase::Run) ? (NewPhase == EPhase::Run ? 1.f : 0.6f) : -1.f);
	Subject->SetActorLocationAndRotation(Stage + FVector(0.0, 0.0, 120.0), FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
	switch (NewPhase)
	{
	case EPhase::Attack: Subject->SetAttacking(true); break;
	case EPhase::Loot: Subject->SetLooting(true); break;
	case EPhase::Run: Subject->SetRushing(true); break;
	case EPhase::Frost: Subject->ApplyFreeze(2.4f); Subject->ApplySlow(0.45f, 3.f); break;
	case EPhase::Fire: Subject->ApplyBurn(1.f, 2.8f, nullptr); break;
	case EPhase::Death: Subject->GetHealthComponent()->ApplyDamage(1.0e9f, nullptr, nullptr); break;
	default: break;
	}
	Label = FString::Printf(TEXT("%s  |  %s"), Subject && Subject->GetTypeData() ? *Subject->GetTypeData()->DisplayName.ToString() : TEXT("?"), Names[int32(NewPhase)]);
}

void ALAShowcase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Subject || !IsValid(Subject))
	{
		if (Phase == EPhase::Death && OnlyPhase < 0 && !bBuilder)
		{
			++TypeIndex;   // der Kobold ist nach dem Tod verschwunden: nächste Art
		}
		SpawnSubject();
		return;
	}
	PhaseTime += DeltaSeconds;

	// Laufen: ohne Controller selbst Bewegung eingeben; am Ende der Bühne zurücksetzen
	if ((Phase == EPhase::Walk || Phase == EPhase::Run) && !bBuilder)
	{
		Subject->AddMovementInput(FVector::ForwardVector, 1.f);
	}
	// Treffer: alle 0,8 s ein Treffer am Körper oder Kopf
	if (Phase == EPhase::HitBody || Phase == EPhase::HitHead)
	{
		HitTimer += DeltaSeconds;
		if (HitTimer >= 0.8f)
		{
			HitTimer = 0.f;
			FLAArrowPayload Payload;
			Subject->OnArrowHit(Payload, Phase == EPhase::HitHead, Subject->GetActorLocation());
		}
	}
	if (bBuilder)
	{
		// Von Hand gewählte Phase bleibt stehen; Frost und Feuer wiederholen sich, nach dem Tod entsteht der Kobold neu (Tick oben)
		if (PhaseTime >= Durations[int32(Phase)] && (Phase == EPhase::Frost || Phase == EPhase::Fire))
		{
			EnterPhase(Phase);
		}
	}
	else if (PhaseTime >= Durations[int32(Phase)])
	{
		const int32 Next = int32(Phase) + 1;
		if (OnlyPhase >= 0)
		{
			++TypeIndex;      // dieselbe Phase mit der nächsten Art (bei einer Art: mit frischem Kobold)
			SpawnSubject();
		}
		else if (Next >= int32(EPhase::Count))
		{
			++TypeIndex;
			SpawnSubject();   // nächste Art (oder dieselbe frisch nach dem Tod)
		}
		else
		{
			EnterPhase(EPhase(Next));
		}
	}
	UpdateCamera(DeltaSeconds);
}

void ALAShowcase::UpdateCamera(float DeltaSeconds)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn || !Subject)
	{
		return;
	}
	Pawn->SetActorHiddenInGame(true);   // kein Bogen im Bild
	if (UCharacterMovementComponent* Move = Pawn->FindComponentByClass<UCharacterMovementComponent>())
	{
		Move->GravityScale = 0.f;
		Move->Velocity = FVector::ZeroVector;
	}
	// Umkreisen: langsam um den Kobold, Abstand nach Größe; beim Laufen folgt die Kamera ihm
	if (!bBuilder || bAutoRotate)
	{
		OrbitAngle += 22.f * DeltaSeconds;
	}
	const float Scale = FMath::Max(Subject->GetBodyScale(), 0.6f);
	const float Distance = 330.f * Scale * (bBuilder ? FMath::Max(CameraZoom, 0.2f) : 1.f);
	const FVector Focus = Subject->GetActorLocation() + FVector(0.0, 0.0, 15.0 + 55.0 * Scale + (bBuilder ? CameraHeight : 0.f));
	const FVector Offset = FVector(FMath::Cos(FMath::DegreesToRadians(OrbitAngle)), FMath::Sin(FMath::DegreesToRadians(OrbitAngle)), 0.0) * Distance;
	FVector CamLoc = Focus + Offset + FVector(0.0, 0.0, 20.0);
	const FRotator Look = (Focus - CamLoc).Rotation();
	if (bBuilder)
	{
		// Parallel zur Seite verschieben: der Kobold steht im freien Bereich rechts neben dem Menü
		CamLoc -= FRotationMatrix(Look).GetScaledAxis(EAxis::Y) * Distance * StageShift;
	}
	Pawn->SetActorLocation(CamLoc - FVector(0.0, 0.0, 70.0), false, nullptr, ETeleportType::TeleportPhysics);   // Augenhöhe der Figur ca. +70
	PC->SetControlRotation(Look);
}
