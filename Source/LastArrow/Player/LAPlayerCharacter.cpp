#include "Player/LAPlayerCharacter.h"
#include "Run/LARunSave.h"
#include "Castle/LATreasureVault.h"
#include "Castle/LADefenseStructure.h"
#include "Combat/LAHealthComponent.h"
#include "Settings/LASettings.h"
#include "Settings/LAKeys.h"
#include "Towers/LATowerSite.h"
#include "UI/LAUiInput.h"
#include "World/LAShopBuilding.h"
#include "InputMappingContext.h"
#include "Containers/Ticker.h"
#include "GameFramework/WorldSettings.h"
#include "Core/LASfx.h"
#include "Kismet/GameplayStatics.h"
#include "LastArrow.h"
#include "Player/LACharacterMovementComponent.h"
#include "Player/LAMovementMath.h"
#include "Weapons/LABowComponent.h"
#include "Arrows/LALoadoutComponent.h"
#include "Meta/LAMetaSubsystem.h"
#include "Debug/LABotComponent.h"
#include "Run/LARunDirector.h"
#include "Core/LAGameState.h"
#include "Misc/CommandLine.h"
#include "Debug/LAShowcase.h"
#include "Debug/LAEnvTour.h"
#include "World/LALayout.h"
#include "World/LAShieldDome.h"
#include "EngineUtils.h"
#include "Arrows/LAArrowDefinition.h"
#include "Arrows/LAUpgradeDefinition.h"
#include "UI/LAHitFeedbackMath.h"
#include "UI/LAHUD.h"
#include "Weapons/LABowViewComponent.h"
#include "Weapons/LABowViewMath.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"

ALAPlayerCharacter::ALAPlayerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<ULACharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(40.f, 92.f);
	// Keine Pfeile auf Mitspieler (kein Friendly Fire, Pfeile bleiben nicht an Spielern hängen)
	GetCapsuleComponent()->SetCollisionObjectType(ECC_LA_Player);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);   // Enten blockieren den Spieler nicht
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_LA_Projectile, ECR_Ignore);
	GetMesh()->SetCollisionResponseToChannel(ECC_LA_Projectile, ECR_Ignore);
	GetMesh()->SetOwnerNoSee(true);   // eigener Körper ist in der Ego-Perspektive unsichtbar

	bUseControllerRotationYaw = true;
	GetCharacterMovement()->bOrientRotationToMovement = false;
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0.f, 0.f, 70.f));
	Camera->bUsePawnControlRotation = true;
	Camera->SetFieldOfView(DefaultFOV);

	// Sichtbarer Bogen hängt an der Kamera; Meshes kommen aus /Game/LastArrow/Art/Bow (Editor-Befehl LABuildBow)
	auto MakePart = [this](TObjectPtr<UStaticMeshComponent>& Out, FName Name, USceneComponent* Parent)
	{
		Out = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Out->SetupAttachment(Parent);
		ULABowViewComponent::SetupPart(Out);
	};
	MakePart(BowMeshPart, ULABowViewComponent::BowMeshName, Camera);
	MakePart(BowStringUpperPart, ULABowViewComponent::StringUpperName, BowMeshPart);
	MakePart(BowStringLowerPart, ULABowViewComponent::StringLowerName, BowMeshPart);
	MakePart(BowArrowPart, ULABowViewComponent::ArrowMeshName, BowMeshPart);
	MakePart(BowLimbUpperPart, ULABowViewComponent::LimbUpperName, BowMeshPart);
	MakePart(BowLimbLowerPart, ULABowViewComponent::LimbLowerName, BowMeshPart);
	MakePart(BowMagPart, ULABowViewComponent::MagMeshName, BowMeshPart);
	BowView = CreateDefaultSubobject<ULABowViewComponent>(TEXT("BowView"));

	Bow = CreateDefaultSubobject<ULABowComponent>(TEXT("Bow"));
	Loadout = CreateDefaultSubobject<ULALoadoutComponent>(TEXT("Loadout"));
	Bot = CreateDefaultSubobject<ULABotComponent>(TEXT("Bot"));
}

void ALAPlayerCharacter::ApplyViewSettings()
{
	if (!IsLocallyControlled())
	{
		return;
	}
	const FLASettings& Prefs = ULASettingsSubsystem::Get(this);
	const float BaseFOV = LASettingsMath::ScaleFov(Bow->IsAiming() ? AimFOV : DefaultFOV, DefaultFOV, Prefs.Fov);
	Camera->PostProcessSettings.bOverride_MotionBlurAmount = !Prefs.bMotionBlur;
	Camera->PostProcessSettings.MotionBlurAmount = 0.f;
	Camera->SetFieldOfView(BaseFOV - ChargeZoom * Bow->GetCharge());
	// Im Pausen- und Hauptmenü tickt der Spielercontroller nicht: die Kamera muss von Hand nachziehen, sonst sieht man das neue Blickfeld erst nach dem Schließen
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->UpdateCamera(0.f);
		}
	}
}

void ALAPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();
	if (ULASettingsSubsystem* Prefs = ULASettingsSubsystem::Find(this))
	{
		Prefs->OnCommitted.AddUObject(this, &ALAPlayerCharacter::ApplyViewSettings);   // gebunden wird immer: ob die Figur schon besessen ist, weiß BeginPlay noch nicht
	}
	StartTransform = GetActorTransform();
	Bow->SetLoadout(Loadout);
#if !UE_BUILD_SHIPPING
	// Entwicklung: -LAGive=GoldMine,GoldMine,Chain gibt beim Start Upgrades (DA_Upgrade_*) und Pfeile (DA_Arrow_*)
	FString GiveList;
	if (HasAuthority() && FParse::Value(FCommandLine::Get(), TEXT("LAGive="), GiveList, false))
	{
		TArray<FString> Names;
		GiveList.ParseIntoArray(Names, TEXT(","));
		for (const FString& Name : Names)
		{
			Server_GiveAsset_Implementation(TEXT("Upgrade"), Name);
			Server_GiveAsset_Implementation(TEXT("Arrow"), Name);
		}
	}
	// Entwicklung: -LACam=x,y,z,yaw,pitch setzt den Spieler an eine Stelle (für Bildschirmfotos)
	FString CamArg;
	if (FParse::Value(FCommandLine::Get(), TEXT("LACam="), CamArg, false))
	{
		TArray<FString> V;
		CamArg.ParseIntoArray(V, TEXT(","));
		if (V.Num() >= 5)
		{
			SetActorLocation(FVector(FCString::Atod(*V[0]), FCString::Atod(*V[1]), FCString::Atod(*V[2])));
			if (AController* C = GetController())
			{
				C->SetControlRotation(FRotator(FCString::Atod(*V[4]), FCString::Atod(*V[3]), 0.0));
			}
		}
	}
#endif
	if (HasAuthority())
	{
		ApplyMetaProfile();
	}
	Loadout->OnChanged.AddDynamic(this, &ALAPlayerCharacter::HandleLoadoutChanged);
	Bow->OnArrowKindChanged.AddDynamic(this, &ALAPlayerCharacter::HandleKindChanged);
	Bow->OnReloadStarted.AddDynamic(this, &ALAPlayerCharacter::HandleReloadStarted);
	HandleLoadoutChanged();
	if (IsLocallyControlled() && FParse::Param(FCommandLine::Get(), TEXT("LACrossbow")))
	{
		LACrossbow(1);   // Entwicklung: Armbrust gleich zeigen
	}
	Bow->OnFired.AddDynamic(this, &ALAPlayerCharacter::HandleBowFired);
	Bow->OnHitConfirmed.AddDynamic(this, &ALAPlayerCharacter::HandleHitConfirmed);
	UStaticMeshComponent* BowMesh = BowView->GetBowMesh();
	if (BowMesh && BowMesh->GetStaticMesh() && BowMesh->DoesSocketExist(TEXT("Muzzle")))
	{
		Bow->SetMuzzle(BowMesh, TEXT("Muzzle"));
	}
}

void ALAPlayerCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
			ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			if (DefaultMappingContext)
			{
				Subsystem->AddMappingContext(DefaultMappingContext, 0);
			}
		}
	}
	AppliedKeyRevision = -1;   // im nächsten Tick mit den gewählten Tasten neu setzen
}

void ALAPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Input)
	{
		UE_LOG(LogLastArrow, Error, TEXT("%s braucht einen EnhancedInputComponent"), *GetNameSafe(this));
		return;
	}

	if (MoveAction)   Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ALAPlayerCharacter::Move);
	if (LookAction)   Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &ALAPlayerCharacter::Look);
	if (JumpAction)
	{
		Input->BindAction(JumpAction, ETriggerEvent::Started, this, &ALAPlayerCharacter::JumpPressed);
		Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &ALAPlayerCharacter::JumpReleased);
		Input->BindAction(JumpAction, ETriggerEvent::Canceled, this, &ALAPlayerCharacter::JumpReleased);
	}
	if (FireAction)
	{
		Input->BindAction(FireAction, ETriggerEvent::Started, this, &ALAPlayerCharacter::FirePressed);
		Input->BindAction(FireAction, ETriggerEvent::Completed, this, &ALAPlayerCharacter::FireReleased);
		Input->BindAction(FireAction, ETriggerEvent::Canceled, this, &ALAPlayerCharacter::FireReleased);
	}
	if (AimAction)
	{
		Input->BindAction(AimAction, ETriggerEvent::Started, this, &ALAPlayerCharacter::AimPressed);
		Input->BindAction(AimAction, ETriggerEvent::Completed, this, &ALAPlayerCharacter::AimReleased);
	}
	if (SprintAction)
	{
		Input->BindAction(SprintAction, ETriggerEvent::Started, this, &ALAPlayerCharacter::SprintPressed);
		Input->BindAction(SprintAction, ETriggerEvent::Completed, this, &ALAPlayerCharacter::SprintReleased);
	}

	// Feste Tasten (Pfeilarten, Zielhilfe, Wertetafel, Händler, Pause) sind im Einstellungsmenü umlegbar
	BoundInput = PlayerInputComponent;
	BindKeys();
}

const UInputAction* ALAPlayerCharacter::ActionFor(FName Id) const
{
	if (Id == TEXT("Jump")) return JumpAction;
	if (Id == TEXT("Fire")) return FireAction;
	if (Id == TEXT("Aim")) return AimAction;
	if (Id == TEXT("Sprint")) return SprintAction;
	return nullptr;
}

FKey ALAPlayerCharacter::GetBoundKey(FName Id) const
{
	const LAKeys::FAction* Action = LAKeys::Find(Id);
	if (!Action)
	{
		return FKey();
	}
	if (const FKey* Own = ULASettingsSubsystem::Get(this).KeyOverrides.Find(Id))
	{
		return *Own;
	}
	if (Action->bEnhanced && DefaultMappingContext)
	{
		const UInputAction* Wanted = ActionFor(Id);
		for (const FEnhancedActionKeyMapping& Mapping : DefaultMappingContext->GetMappings())
		{
			if (Mapping.Action == Wanted)
			{
				return Mapping.Key;
			}
		}
	}
	return Action->Default;
}

void ALAPlayerCharacter::BindKeys()
{
	UInputComponent* Comp = BoundInput.Get();
	if (!Comp)
	{
		return;
	}
	Comp->KeyBindings.Reset();
	Comp->BindKey(GetBoundKey(TEXT("SkipPrep")), IE_Pressed, this, &ALAPlayerCharacter::SkipPrepPressed);
	Comp->BindKey(GetBoundKey(TEXT("Shop")), IE_Pressed, this, &ALAPlayerCharacter::ShopKeyPressed);
	Comp->BindKey(GetBoundKey(TEXT("Tower")), IE_Pressed, this, &ALAPlayerCharacter::TowerKeyPressed);
	Comp->BindKey(GetBoundKey(TEXT("Weapons")), IE_Pressed, this, &ALAPlayerCharacter::WeaponsKeyPressed);
	Comp->BindKey(GetBoundKey(TEXT("Kind1")), IE_Pressed, this, &ALAPlayerCharacter::SelectKind0);
	Comp->BindKey(GetBoundKey(TEXT("Kind2")), IE_Pressed, this, &ALAPlayerCharacter::SelectKind1);
	Comp->BindKey(GetBoundKey(TEXT("Kind3")), IE_Pressed, this, &ALAPlayerCharacter::SelectKind2);
	Comp->BindKey(GetBoundKey(TEXT("Kind4")), IE_Pressed, this, &ALAPlayerCharacter::SelectKind3);
	Comp->BindKey(GetBoundKey(TEXT("NextKind")), IE_Pressed, this, &ALAPlayerCharacter::NextKind);
	Comp->BindKey(GetBoundKey(TEXT("PrevKind")), IE_Pressed, this, &ALAPlayerCharacter::PreviousKind);
	Comp->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &ALAPlayerCharacter::NextKind);
	Comp->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &ALAPlayerCharacter::PreviousKind);
	Comp->BindKey(GetBoundKey(TEXT("AimAssist")), IE_Pressed, this, &ALAPlayerCharacter::CycleAimAssist);
	Comp->BindKey(GetBoundKey(TEXT("Stats")), IE_Pressed, this, &ALAPlayerCharacter::StatsPanelPressed);
	Comp->BindKey(GetBoundKey(TEXT("Stats")), IE_Released, this, &ALAPlayerCharacter::StatsPanelReleased);
	// Pause: Esc (im Editor beendet Esc das Spiel, dort hilft die Pausentaste) – auch während der Pause aktiv, damit sie sich wieder schließt
	Comp->BindKey(EKeys::Escape, IE_Pressed, this, &ALAPlayerCharacter::PausePressed).bExecuteWhenPaused = true;
	Comp->BindKey(GetBoundKey(TEXT("Pause")), IE_Pressed, this, &ALAPlayerCharacter::PausePressed).bExecuteWhenPaused = true;
	UE_LOG(LogLastArrow, Log, TEXT("Tasten gebunden: Pause=%s, Händler=%s, Springen=%s, Schießen=%s"), *GetBoundKey(TEXT("Pause")).ToString(), *GetBoundKey(TEXT("Shop")).ToString(),
		*GetBoundKey(TEXT("Jump")).ToString(), *GetBoundKey(TEXT("Fire")).ToString());
}

void ALAPlayerCharacter::ApplyMappings()
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	UEnhancedInputLocalPlayerSubsystem* Subsystem = PC ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()) : nullptr;
	if (!Subsystem || !DefaultMappingContext)
	{
		return;
	}
	const FLASettings& Prefs = ULASettingsSubsystem::Get(this);
	if (ActiveContext)
	{
		Subsystem->RemoveMappingContext(ActiveContext);
		ActiveContext = nullptr;
	}
	Subsystem->RemoveMappingContext(DefaultMappingContext);
	UInputMappingContext* Context = DefaultMappingContext;
	if (Prefs.KeyOverrides.Num() > 0)
	{
		// Kopie mit den gewählten Tasten; der Original-Kontext im Asset bleibt unverändert
		ActiveContext = DuplicateObject<UInputMappingContext>(DefaultMappingContext, this);
		for (const LAKeys::FAction& Action : LAKeys::All())
		{
			const FKey* Own = Action.bEnhanced ? Prefs.KeyOverrides.Find(Action.Id) : nullptr;
			if (Own)
			{
				const UInputAction* Wanted = ActionFor(Action.Id);
				ActiveContext->UnmapAllKeysFromAction(Wanted);
				ActiveContext->MapKey(Wanted, *Own);
			}
		}
		Context = ActiveContext;
	}
	Subsystem->AddMappingContext(Context, 0);
}

bool ALAPlayerCharacter::IsUiBlocking() const
{
	// Solange irgendein Fenster (Händler, Belohnung, Pause ...) offen ist, gehört die Eingabe dem Fenster: kein Laufen, Umsehen, Springen, Spannen
	return LAUiInput::IsAnyOpen(Cast<APlayerController>(GetController()));
}

void ALAPlayerCharacter::Move(const FInputActionValue& Value)
{
	if (IsUiBlocking())
	{
		return;
	}
	const FVector2D Axis = Value.Get<FVector2D>();
	const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
	AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), Axis.X);
}

void ALAPlayerCharacter::Look(const FInputActionValue& Value)
{
	if (IsUiBlocking())
	{
		return;
	}
	const FLASettings& Prefs = ULASettingsSubsystem::Get(this);
	const float Sensitivity = (Bow->IsAiming() ? AimSensitivity * Prefs.AimSensitivity : 1.f) * Prefs.MouseSensitivity;
	const FVector2D Axis = Value.Get<FVector2D>() * Sensitivity;
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Prefs.bInvertY ? -Axis.Y : Axis.Y);
}

void ALAPlayerCharacter::FirePressed()
{
	if (IsUiBlocking())
	{
		return;   // ein Klick im Fenster ist kein Schuss
	}
	bWantsSprint = false;   // Spannen bricht den Sprint ab
	Bow->PressFire();
}

void ALAPlayerCharacter::FireReleased()  { Bow->ReleaseFire(); }
void ALAPlayerCharacter::AimPressed()
{
	if (IsUiBlocking())
	{
		return;
	}
	Bow->SetAiming(ULASettingsSubsystem::Get(this).bAimToggle ? !Bow->IsAiming() : true);
}

void ALAPlayerCharacter::AimReleased()
{
	if (!ULASettingsSubsystem::Get(this).bAimToggle)
	{
		Bow->SetAiming(false);
	}
}

void ALAPlayerCharacter::SprintPressed()
{
	if (IsUiBlocking())
	{
		return;
	}
	bWantsSprint = ULASettingsSubsystem::Get(this).bSprintToggle ? !bWantsSprint : true;
}

void ALAPlayerCharacter::SprintReleased()
{
	if (!ULASettingsSubsystem::Get(this).bSprintToggle)
	{
		bWantsSprint = false;
	}
}

void ALAPlayerCharacter::PausePressed()
{
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (ALAHUD* HUD = Cast<ALAHUD>(PC->GetHUD()))
		{
			if (!HUD->IsPauseOpen() && !HUD->IsShopOpen())
			{
				Bow->SetAiming(false);   // die losgelassene Taste kommt im Menü nicht mehr an
				bWantsSprint = false;
			}
			HUD->HandleEscape();
		}
	}
}

void ALAPlayerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const bool bUiBlockingNow = IsLocallyControlled() && IsUiBlocking();
	if (bUiBlockingNow)
	{
		bWantsSprint = false;
		if (Bow->IsAiming())
		{
			Bow->SetAiming(false);
		}
		if (!bWasUiBlocking && Bow->IsCharging())
		{
			Bow->ReleaseFire();   // ein halb gespannter Pfeil geht los, wenn ein Fenster aufgeht (kein Festhalten im Fenster)
		}
		GetCharacterMovement()->Velocity.X = 0.f;
		GetCharacterMovement()->Velocity.Y = 0.f;
	}
	bWasUiBlocking = bUiBlockingNow;

	// Neue Tastenwahl aus den Einstellungen übernehmen
	if (IsLocallyControlled())
	{
		if (const ULASettingsSubsystem* Prefs = ULASettingsSubsystem::Find(this))
		{
			if (Prefs->GetKeyRevision() != AppliedKeyRevision)
			{
				AppliedKeyRevision = Prefs->GetKeyRevision();
				BindKeys();
				ApplyMappings();
			}
		}
	}

	// Spielfeldgrenze: der Spieler bleibt bei seiner Burg (Entwicklungs-Kameras sind ausgenommen)
	if (!ALAShowcase::IsActive() && !ALAEnvTour::IsActive())
	{
		FVector Location = GetActorLocation();
		const bool bAtShield = LALayout::ShieldDistance(Location) < 4.0;
		const ALAGameState* StageState = GetWorld()->GetGameState<ALAGameState>();
		if (LALayout::ClampToPlayArea(Location, StageState ? StageState->GetStage() : 0))
		{
			if (bAtShield && IsLocallyControlled() && GetWorld()->GetTimeSeconds() - ShieldHitTime > 0.4f)
			{
				ALAShieldDome::Flash(GetWorld());
				ShieldHitTime = GetWorld()->GetTimeSeconds();
			}
			SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
			GetCharacterMovement()->Velocity.X = 0.f;
			GetCharacterMovement()->Velocity.Y = 0.f;
		}
		// Falls er doch irgendwo durchrutscht oder in eine Schlucht springt: zurück an die letzte sichere Stelle am Boden
		// Hinter der Rückmauer der Burg (über die Mauer gesprungen) gibt es kein Zurück: dort zählt nichts als sicher, die Spielfigur wird zurückgeholt
		const bool bBehindCastle = Location.X < LALayout::RearWallOuterX;
		if (bBehindCastle && bHasSafeLocation)
		{
			SetActorLocation(LastSafeLocation + FVector(0.0, 0.0, 40.0), false, nullptr, ETeleportType::TeleportPhysics);
			GetCharacterMovement()->Velocity = FVector::ZeroVector;
		}
		else if (GetCharacterMovement()->IsMovingOnGround() && LALayout::ShieldDistance(Location) > 20.0 && !bBehindCastle)
		{
			LastSafeLocation = GetActorLocation();
			bHasSafeLocation = true;
		}
		else if (GetActorLocation().Z < -300.0 && bHasSafeLocation)
		{
			SetActorLocation(LastSafeLocation + FVector(0.0, 0.0, 40.0), false, nullptr, ETeleportType::TeleportPhysics);
			GetCharacterMovement()->Velocity = FVector::ZeroVector;
		}
	}

	if (!IsLocallyControlled())
	{
		return;
	}

	// FOV: Zielen zoomt, Spannen zoomt ein wenig dazu
	const FLASettings& Prefs = ULASettingsSubsystem::Get(this);
	const float BaseFOV = LASettingsMath::ScaleFov(Bow->IsAiming() ? AimFOV : DefaultFOV, DefaultFOV, Prefs.Fov);
	const float TargetFOV = BaseFOV - ChargeZoom * Bow->GetCharge();
	Camera->PostProcessSettings.bOverride_MotionBlurAmount = !Prefs.bMotionBlur;
	Camera->PostProcessSettings.MotionBlurAmount = 0.f;
	if (!ALAEnvTour::IsActive())
	{
		Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, TargetFOV, DeltaSeconds, FOVInterpSpeed));
	}

	// Kamera-Ruck: Pitch und Blickfeld federn nach dem Schuss zurück
	const float KickDt = FMath::Min(DeltaSeconds, 1.f / 30.f);
	LABowView::StepSpring(KickPitch, KickPitchVelocity, 0.f, 220.f, 16.f, KickDt);
	LABowView::StepSpring(KickFov, KickFovVelocity, 0.f, 220.f, 16.f, KickDt);
	Camera->ClearAdditiveOffset();
	Camera->AddAdditiveOffset(FTransform(FRotator(KickPitch, 0.f, 0.f)), KickFov);

	if (ULACharacterMovementComponent* Move = Cast<ULACharacterMovementComponent>(GetCharacterMovement()))
	{
		FLABowViewInput View;
		View.Charge = Bow->GetCharge();
		View.bCharging = Bow->IsCharging();
		View.bAiming = Bow->IsAiming();
		View.bSprinting = Move->WantsSprint();
		View.Speed01 = Move->IsMovingOnGround()
			? FMath::Clamp(GetVelocity().Size2D() / FMath::Max(Move->GetSprintSpeed(), 1.f), 0.f, 1.f)
			: 0.f;
		BowView->UpdateView(DeltaSeconds, View);

		const bool bSlowed = Bow->IsCharging();
		Move->SetWantsSlow(bSlowed);
		Move->SetWantsSprint(bWantsSprint && !bSlowed && !Bow->IsAiming());

		// Auto-Hop und Sprung-Puffer: Jump() setzt bPressedJump, das als Flag in die vorhergesagte Bewegung geht
		if (LAMove::ShouldAutoJump(Move->IsMovingOnGround(), bPressedJump, bAutoHop, bJumpHeld,
			GetWorld()->GetTimeSeconds(), JumpPressedTime, JumpBufferTime))
		{
			Jump();
			JumpPressedTime = -1000.0;   // Puffer verbraucht
		}
	}
}

void ALAPlayerCharacter::JumpPressed()
{
	if (IsUiBlocking())
	{
		return;
	}
	bJumpHeld = true;
	JumpPressedTime = GetWorld()->GetTimeSeconds();
	Jump();
}

void ALAPlayerCharacter::JumpReleased()
{
	bJumpHeld = false;
	StopJumping();
}

bool ALAPlayerCharacter::CanJumpInternal_Implementation() const
{
	if (Super::CanJumpInternal_Implementation())
	{
		return true;
	}
	// Kantensprung: kurz nach dem Verlassen einer Kante noch springen
	const ULACharacterMovementComponent* Move = Cast<ULACharacterMovementComponent>(GetCharacterMovement());
	return Move && Move->CanCoyoteJump();
}

void ALAPlayerCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	if (IsLocallyControlled())
	{
		BowView->NotifyLanded();
	}
}

void ALAPlayerCharacter::HandleBowFired(float Charge, bool bFullCharge)
{
	// Auf allen Maschinen gemeldet; die Ego-Anzeige gibt es nur beim lokalen Spieler
	if (IsLocallyControlled())
	{
		BowView->NotifyFired(Charge);
		// Dauerfeuer: sehr leichter Kick, sonst würde der Bildschirm bei zehn Schuss pro Sekunde wackeln
		const ULAArrowDefinition* Fired = Bow->GetDefinition(Bow->GetSelectedKind());
		const LAHitFeedback::FKick Kick = LAHitFeedback::KickFor(Fired && Fired->bAutomatic ? 0.04f : Charge);
		KickPitch = Kick.PitchDegrees;
		KickPitchVelocity = 0.f;
		KickFov = Kick.FovDegrees;
		KickFovVelocity = 0.f;
	}
}

namespace
{
	TAutoConsoleVariable<int32> CVarHitStop(TEXT("dd.HitStop"), 1, TEXT("1 = kurzer Zeitlupen-Moment bei Kopftreffern und Abschüssen (nur im Einzelspiel)."));
}

void ALAPlayerCharacter::HandleHitConfirmed(const FLAHitInfo& Info)
{
	if (!IsLocallyControlled() || Info.Damage <= 0.f)
	{
		return;
	}
	// Ton für den Schützen: Abschuss knackt, Kopftreffer klingt hell
	if (Info.bKilled)
	{
		ULASfxSubsystem::Play2D(this, ELASfx::HitKill, 0.9f);
	}
	else if (Info.bWeakSpot)
	{
		ULASfxSubsystem::Play2D(this, ELASfx::HitHead, 1.f);
	}

	if (Info.bKilled || Info.bWeakSpot)
	{
		// Kleiner Blickfeld-Ruck und (nur im Einzelspiel) ein Zeitlupen-Moment von 60 ms echter Zeit
		KickFov += Info.bKilled ? 3.5f : 2.f;
		UWorld* World = GetWorld();
		if (CVarHitStop.GetValueOnGameThread() > 0 && World && World->GetNetMode() == NM_Standalone && World->GetWorldSettings()
			&& FMath::IsNearlyEqual(World->GetWorldSettings()->TimeDilation, 1.f, 0.01f))
		{
			UGameplayStatics::SetGlobalTimeDilation(World, 0.12f);
			TWeakObjectPtr<UWorld> WeakWorld = World;
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakWorld](float)
			{
				if (WeakWorld.IsValid())
				{
					UGameplayStatics::SetGlobalTimeDilation(WeakWorld.Get(), 1.f);
				}
				return false;
			}), 0.06f);
		}
	}
}

void ALAPlayerCharacter::SelectKind0() { Bow->SelectKind(0); }
void ALAPlayerCharacter::SelectKind1() { Bow->SelectKind(1); }
void ALAPlayerCharacter::SelectKind2() { Bow->SelectKind(2); }
void ALAPlayerCharacter::SelectKind3() { Bow->SelectKind(3); }
void ALAPlayerCharacter::NextKind() { Bow->CycleKind(1); }
void ALAPlayerCharacter::PreviousKind() { Bow->CycleKind(-1); }

void ALAPlayerCharacter::SkipPrepPressed()
{
	if (IsTypingInShop())
	{
		return;   // Tasten im Codefeld des Waffenhändlers sind Text
	}
	Server_SkipPrep();
}

void ALAPlayerCharacter::Server_ChooseOffer_Implementation(int32 OfferIndex, int32 ReplaceSlot)
{
	for (TActorIterator<ALARunDirector> It(GetWorld()); It; ++It)
	{
		It->ChooseOffer(this, OfferIndex, ReplaceSlot);
		return;
	}
}

void ALAPlayerCharacter::Server_ContinueShop_Implementation()
{
	for (TActorIterator<ALARunDirector> It(GetWorld()); It; ++It)
	{
		It->ContinueFromShop();
		return;
	}
}

void ALAPlayerCharacter::ShopKeyPressed()
{
	if (IsTypingInShop())
	{
		return;   // Tasten im Codefeld des Waffenhändlers sind Text
	}
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (ALAHUD* HUD = Cast<ALAHUD>(PC->GetHUD()))
		{
			HUD->ToggleShop();
		}
	}
}

void ALAPlayerCharacter::Server_ShopBuy_Implementation(int32 Index, int32 ReplaceSlot)
{
	for (TActorIterator<ALARunDirector> It(GetWorld()); It; ++It)
	{
		It->ShopBuy(this, Index, ReplaceSlot);
		return;
	}
}

void ALAPlayerCharacter::Server_ChooseRoute_Implementation(bool bHard)
{
	for (TActorIterator<ALARunDirector> It(GetWorld()); It; ++It)
	{
		It->ChooseRoute(bHard);
		return;
	}
}

void ALAPlayerCharacter::Server_RerollOffer_Implementation(int32 Index)
{
	for (TActorIterator<ALARunDirector> It(GetWorld()); It; ++It)
	{
		It->RerollOffer(Index);
		return;
	}
}

void ALAPlayerCharacter::LAGold(int32 Amount) { Server_DevCommand(0, Amount); }
void ALAPlayerCharacter::LAChapter(int32 Number) { Server_DevCommand(1, Number); }
void ALAPlayerCharacter::LANextChapter() { Server_DevCommand(3, 0); }
void ALAPlayerCharacter::LASkipWave() { Server_DevCommand(2, 0); }

void ALAPlayerCharacter::Server_DevCommand_Implementation(int32 Command, int32 Value)
{
#if !UE_BUILD_SHIPPING
	ALAGameState* State = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
	switch (Command)
	{
	case 0:
		if (State && State->GetVault())
		{
			State->GetVault()->AddGold(FMath::Clamp(Value, -1000000, 1000000));
		}
		break;
	case 1:
	case 2:
	case 3:
		for (TActorIterator<ALARunDirector> It(GetWorld()); It; ++It)
		{
			if (Command == 1)
			{
				It->JumpToChapter(Value);
			}
			else if (Command == 3)
			{
				It->JumpToChapter(It->GetChapterNumber() + 1);
			}
			else
			{
				It->DevSkipStep();
			}
			break;
		}
		break;
	default:
		break;
	}
#endif
}

void ALAPlayerCharacter::Server_ShopReroll_Implementation()
{
	for (TActorIterator<ALARunDirector> It(GetWorld()); It; ++It)
	{
		It->ShopReroll();
		return;
	}
}

bool ALAPlayerCharacter::IsTypingInShop() const
{
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (const ALAHUD* HUD = Cast<ALAHUD>(PC->GetHUD()))
		{
			return HUD->IsShopTyping();
		}
	}
	return false;
}

void ALAPlayerCharacter::WeaponsKeyPressed()
{
	if (IsTypingInShop())
	{
		return;   // Tasten im Codefeld des Waffenhändlers sind Text
	}
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (ALAHUD* HUD = Cast<ALAHUD>(PC->GetHUD()))
		{
			HUD->ToggleWeaponShop();
		}
	}
}

void ALAPlayerCharacter::Server_WeaponBuy_Implementation(int32 CatalogIndex, int32 ReplaceSlot)
{
	for (TActorIterator<ALARunDirector> It(GetWorld()); It; ++It)
	{
		It->WeaponBuy(this, CatalogIndex, ReplaceSlot);
		return;
	}
}

void ALAPlayerCharacter::Server_WeaponUpgrade_Implementation(int32 Slot)
{
	for (TActorIterator<ALARunDirector> It(GetWorld()); It; ++It)
	{
		It->WeaponUpgrade(this, Slot);
		return;
	}
}

void ALAPlayerCharacter::Server_WeaponSell_Implementation(int32 Slot)
{
	for (TActorIterator<ALARunDirector> It(GetWorld()); It; ++It)
	{
		It->WeaponSell(this, Slot);
		return;
	}
}

void ALAPlayerCharacter::UpdateWeaponView()
{
	if (!IsLocallyControlled() || !BowView || !Bow)
	{
		return;
	}
	const ULAArrowDefinition* Weapon = Bow->GetDefinition(Bow->GetSelectedKind());
	const bool bCrossbowNow = Weapon && Weapon->ViewStyle == ELAWeaponStyle::Crossbow;
	const bool bRifleNow = Weapon && Weapon->ViewStyle == ELAWeaponStyle::Rifle;
	const bool bMusketNow = Weapon && Weapon->ViewStyle == ELAWeaponStyle::Musket;
#if !UE_BUILD_SHIPPING
	static const bool bForced = FParse::Param(FCommandLine::Get(), TEXT("LACrossbow"));   // Entwicklung: Armbrust unabhängig von der Waffe zeigen
	static const bool bForcedRifle = FParse::Param(FCommandLine::Get(), TEXT("LARifleView"));   // Entwicklung: Gewehr unabhängig von der Waffe zeigen
	if (bForcedRifle)
	{
		BowView->SetRifle(true);
	}
	else
#endif
	{
		BowView->SetMusket(bMusketNow);
		BowView->SetRifle(bRifleNow);
	}
	if (!bRifleNow && !bMusketNow
#if !UE_BUILD_SHIPPING
		&& !bForcedRifle
#endif
		)
	{
#if !UE_BUILD_SHIPPING
		LACrossbow((bCrossbowNow || bForced) ? 1 : 0);
#else
		LACrossbow(bCrossbowNow ? 1 : 0);
#endif
	}
	else
	{
		// Mündungsmarke des Gewehrs
		if (UStaticMeshComponent* GunMesh = BowView->GetBowMesh())
		{
			if (GunMesh->DoesSocketExist(TEXT("Muzzle")))
			{
				Bow->SetMuzzle(GunMesh, TEXT("Muzzle"));
			}
		}
	}
}

void ALAPlayerCharacter::HandleReloadStarted(float Seconds)
{
	if (IsLocallyControlled() && BowView)
	{
		BowView->NotifyReload(Seconds);
	}
}

void ALAPlayerCharacter::LARifle()
{
	Server_GiveRifle();
}

void ALAPlayerCharacter::Server_RedeemCode_Implementation(const FString& Code)
{
	const FString Clean = Code.TrimStartAndEnd().ToLower();
	if (Clean == TEXT("sturmgewehr") || Clean == TEXT("rifle") || Clean == TEXT("ak"))
	{
		ULAArrowDefinition* Rifle = LoadObject<ULAArrowDefinition>(nullptr, TEXT("/Game/LastArrow/Data/Arrows/DA_Arrow_Rifle.DA_Arrow_Rifle"), nullptr, LOAD_Quiet | LOAD_NoWarn);
		if (Rifle && Loadout->FindSlot(Rifle) != INDEX_NONE)
		{
			Client_Say(TEXT("Das Sturmgewehr hast du schon."));
			return;
		}
		Server_GiveRifle_Implementation();
		Client_Say(TEXT("Sturmgewehr freigeschaltet! Wechseln mit den Tasten 1 bis 3."));
		return;
	}
	Client_Say(TEXT("Unbekannter Code."));
}

void ALAPlayerCharacter::Server_GiveRifle_Implementation()
{
	// Das Sturmgewehr ist ein Scherz: gibt es nur über diesen Befehl. Ist alles belegt, ersetzt es Platz 3.
	ULAArrowDefinition* Rifle = LoadObject<ULAArrowDefinition>(nullptr, TEXT("/Game/LastArrow/Data/Arrows/DA_Arrow_Rifle.DA_Arrow_Rifle"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	if (!Rifle || Loadout->FindSlot(Rifle) != INDEX_NONE)
	{
		return;
	}
	if (Loadout->GiveArrow(Rifle) == INDEX_NONE)
	{
		Loadout->SetSlot(ULALoadoutComponent::MaxSlots - 1, Rifle);
	}
}

void ALAPlayerCharacter::Server_ShopSell_Implementation(bool bArrow, int32 Index)
{
	for (TActorIterator<ALARunDirector> It(GetWorld()); It; ++It)
	{
		It->ShopSell(this, bArrow, Index);
		return;
	}
}

void ALAPlayerCharacter::Server_SkipPrep_Implementation()
{
	for (TActorIterator<ALARunDirector> It(GetWorld()); It; ++It)
	{
		if (It->GetPhase() == ELARunPhase::Prep)
		{
			It->SkipPhase();
		}
		return;
	}
}

void ALAPlayerCharacter::TowerKeyPressed()
{
	if (IsTypingInShop())
	{
		return;   // Tasten im Codefeld des Waffenhändlers sind Text
	}
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (ALAHUD* HUD = Cast<ALAHUD>(PC->GetHUD()))
		{
			HUD->ToggleTower();
		}
	}
}

void ALAPlayerCharacter::Server_TowerAction_Implementation(ALATowerSite* Site, uint8 Action)
{
	if (!Site || Action > uint8(ELATowerAction::ToggleAir))
	{
		return;
	}
	// Türme baut und verbessert man beim Händler (Turmkommando) oder direkt am Platz; aus der Ferne geht es nicht
	// Der Händler ist von überall mit R erreichbar; der Server prüft nur, dass das Turmkommando wirklich offen sein darf (kein Menü)
	Site->Perform(ELATowerAction(Action));
}

void ALAPlayerCharacter::ApplyMetaProfile()
{
	// Dauerhafte Boni aus dem Profil des Spielers (Host)
	if (const UGameInstance* GI = GetGameInstance())
	{
		if (const ULAMetaSubsystem* Meta = GI->GetSubsystem<ULAMetaSubsystem>())
		{
			TArray<FLAStatModifier> MetaMods;
			Meta->GatherModifiers(MetaMods);
			Loadout->SetMetaModifiers(MetaMods);
			// Gewählter, freigeschalteter Start-Pfeil: liegt zusätzlich zum Basis-Pfeil im Köcher
			if (ULAArrowDefinition* StartArrow = Meta->GetStartArrow())
			{
				Loadout->GiveArrow(StartArrow);
			}
		}
	}
}

void ALAPlayerCharacter::Server_StartGame_Implementation(int32 Area)
{
	// Der Start-Pfeil wird im Menü gewählt, nachdem die Figur schon da ist: deshalb beim Spielstart noch einmal anwenden
	ApplyMetaProfile();
	for (TActorIterator<ALARunDirector> It(GetWorld()); It; ++It)
	{
		It->StartFromMenu(LAArea::FromIndex(Area));
		return;
	}
}

void ALAPlayerCharacter::Server_Unstuck_Implementation()
{
	// Gegen Missbrauch: der Client verlangt 5 s Halten, der Server zusätzlich 20 s Abstand zwischen zwei Rücksetzungen
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - LastUnstuckTime < 20.0)
	{
		return;
	}
	LastUnstuckTime = Now;
	TeleportTo(StartTransform.GetLocation() + FVector(0.0, 0.0, 30.0), StartTransform.Rotator());
	GetCharacterMovement()->Velocity = FVector::ZeroVector;
	LastSafeLocation = GetActorLocation();
	bHasSafeLocation = true;
}

void ALAPlayerCharacter::LACrossbow(int32 On)
{
	BowView->SetCrossbow(On != 0);
	if (UStaticMeshComponent* BowMesh = BowView->GetBowMesh())
	{
		if (BowMesh->DoesSocketExist(TEXT("Muzzle")))
		{
			Bow->SetMuzzle(BowMesh, TEXT("Muzzle"));
		}
	}
}

void ALAPlayerCharacter::LABuyMine()
{
	Server_BuyMine();
}

void ALAPlayerCharacter::Client_Say_Implementation(const FString& Text)
{
	UE_LOG(LogLastArrow, Log, TEXT("%s"), *Text);
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->ClientMessage(Text);
	}
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 4.f, FColor::Yellow, Text);
	}
}

void ALAPlayerCharacter::Server_RepairGate_Implementation(ALADefenseStructure* Gate)
{
	const ALAGameState* State = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
	ALATreasureVault* Vault = State ? State->GetVault() : nullptr;
	if (!Gate || !Vault)
	{
		return;
	}
	const int32 Cost = Gate->GetRepairCost();
	if (Cost <= 0)
	{
		return;
	}
	if (!Vault->SpendGold(Cost, 0))
	{
		Client_Say(FString::Printf(TEXT("Zu wenig Gold: die Reparatur kostet %d."), Cost));
		return;
	}
	Gate->Repair();
}

void ALAPlayerCharacter::Server_CastleUpgrade_Implementation(uint8 Kind)
{
	for (TActorIterator<ALARunDirector> It(GetWorld()); It; ++It)
	{
		It->BuyCastleUpgrade(Kind);
		return;
	}
}

void ALAPlayerCharacter::LAGateTest(int32 Number, float Percent)
{
	Server_GateDev(Number, Percent, false);
}

void ALAPlayerCharacter::LARepairGate(int32 Number)
{
	Server_GateDev(Number, 0.f, true);
}

void ALAPlayerCharacter::Server_GateDev_Implementation(int32 Number, float Percent, bool bRepair)
{
#if !UE_BUILD_SHIPPING
	TArray<ALADefenseStructure*> Gates;
	for (TActorIterator<ALADefenseStructure> It(GetWorld()); It; ++It)
	{
		Gates.Add(*It);
	}
	Gates.Sort([](const ALADefenseStructure& A, const ALADefenseStructure& B) { return A.GetActorLocation().Y < B.GetActorLocation().Y; });
	if (!Gates.IsValidIndex(Number - 1))
	{
		return;
	}
	ALADefenseStructure* Gate = Gates[Number - 1];
	if (bRepair)
	{
		Server_RepairGate_Implementation(Gate);
		UE_LOG(LogLastArrow, Log, TEXT("Tor %d repariert, Zustand jetzt %.0f %%, zerstoert=%d"), Number, Gate->GetHealth()->GetHealthPercent() * 100.f, Gate->IsDestroyed() ? 1 : 0);
		return;
	}
	const float Wanted = FMath::Clamp(Percent, 0.f, 100.f) / 100.f;
	Gate->DamageStructure(Gate->GetHealth()->GetMaxHealth() * (Gate->GetHealth()->GetHealthPercent() - Wanted) + (Wanted <= 0.f ? 1.f : 0.f), nullptr);
	UE_LOG(LogLastArrow, Log, TEXT("Tor %d beschaedigt auf %.0f %%, zerstoert=%d"), Number, Gate->GetHealth()->GetHealthPercent() * 100.f, Gate->IsDestroyed() ? 1 : 0);
#endif
}

void ALAPlayerCharacter::Server_BuyMine_Implementation()
{
	const ULAUpgradeDefinition* Upgrade = LoadObject<ULAUpgradeDefinition>(nullptr, TEXT("/Game/LastArrow/Data/Upgrades/DA_Upgrade_GoldMine.DA_Upgrade_GoldMine"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	const ALAGameState* State = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
	ALATreasureVault* Vault = State ? State->GetVault() : nullptr;
	if (!Upgrade || !Vault || !Loadout)
	{
		Client_Say(TEXT("Goldmine: gerade nicht möglich."));
		return;
	}
	const int32 Owned = Loadout->GetStacks(Upgrade);
	if (Owned >= Upgrade->MaxStacks)
	{
		Client_Say(FString::Printf(TEXT("Goldmine: schon %d von %d gebaut."), Owned, Upgrade->MaxStacks));
		return;
	}
	const int32 Cost = 300 + 200 * Owned;
	if (!Vault->SpendGold(Cost, 0))
	{
		Client_Say(FString::Printf(TEXT("Goldmine: zu wenig Gold (kostet %d)."), Cost));
		return;
	}
	Loadout->AddUpgrade(const_cast<ULAUpgradeDefinition*>(Upgrade));
	Client_Say(FString::Printf(TEXT("Goldmine %d von %d gekauft für %d Gold."), Owned + 1, Upgrade->MaxStacks, Cost));
}

void ALAPlayerCharacter::Server_SaveRun_Implementation()
{
	FString Summary;
	bool bOk = false;
	for (TActorIterator<ALARunDirector> It(GetWorld()); It; ++It)
	{
		bOk = It->SaveRun(Loadout, Summary);
		break;
	}
	Client_RunSaved(bOk, Summary);
}

void ALAPlayerCharacter::Client_RunSaved_Implementation(bool bOk, const FString& Summary)
{
	OnRunSaved.Broadcast(bOk, Summary);
}

void ALAPlayerCharacter::Server_ResumeRun_Implementation()
{
	const ULARunSave* Save = ULARunSave::LoadSaved();
	for (TActorIterator<ALARunDirector> It(GetWorld()); It; ++It)
	{
		if (Save)
		{
			It->ResumeRun(Save, Loadout);
		}
		return;
	}
}

void ALAPlayerCharacter::HandleLoadoutChanged()
{
	if (ULACharacterMovementComponent* Move = Cast<ULACharacterMovementComponent>(GetCharacterMovement()))
	{
		Move->SetSpeedUpgradeMultiplier(Loadout->ResolveGlobal(ELAStat::MoveSpeed, 1.f));
	}
	UpdateWeaponView();   // ein Slot kann neu belegt oder verkauft worden sein
}

void ALAPlayerCharacter::GiveArrow(const FString& Name)
{
	Server_GiveAsset(TEXT("Arrow"), Name);
}

void ALAPlayerCharacter::GiveUpgrade(const FString& Name)
{
	Server_GiveAsset(TEXT("Upgrade"), Name);
}

void ALAPlayerCharacter::Server_GiveAsset_Implementation(const FString& Kind, const FString& Name)
{
#if !UE_BUILD_SHIPPING
	if (Kind == TEXT("Arrow"))
	{
		const FString Asset = FString::Printf(TEXT("DA_Arrow_%s"), *Name);
		if (ULAArrowDefinition* Arrow = LoadObject<ULAArrowDefinition>(nullptr, *FString::Printf(TEXT("/Game/LastArrow/Data/Arrows/%s.%s"), *Asset, *Asset)))
		{
			const int32 Slot = Loadout->GiveArrow(Arrow);
			UE_LOG(LogLastArrow, Log, TEXT("Pfeil %s -> Slot %d"), *Asset, Slot);
		}
	}
	else if (ULAUpgradeDefinition* Upgrade = LoadObject<ULAUpgradeDefinition>(nullptr, *FString::Printf(TEXT("/Game/LastArrow/Data/Upgrades/DA_Upgrade_%s.DA_Upgrade_%s"), *Name, *Name)))
	{
		Loadout->AddUpgrade(Upgrade);
	}
#endif
}
