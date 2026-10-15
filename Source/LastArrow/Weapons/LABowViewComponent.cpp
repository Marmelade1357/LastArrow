#include "Weapons/LABowViewComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Core/LASfx.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Weapons/LAImpactFx.h"
#include "World/LADebris.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

const FName ULABowViewComponent::BowMeshName(TEXT("BowMesh"));
const FName ULABowViewComponent::StringUpperName(TEXT("BowStringUpper"));
const FName ULABowViewComponent::StringLowerName(TEXT("BowStringLower"));
const FName ULABowViewComponent::ArrowMeshName(TEXT("BowArrow"));
const FName ULABowViewComponent::LimbUpperName(TEXT("BowLimbUpper"));
const FName ULABowViewComponent::LimbLowerName(TEXT("BowLimbLower"));
const FName ULABowViewComponent::MagMeshName(TEXT("BowMag"));

void ULABowViewComponent::SetupPart(UStaticMeshComponent* Part)
{
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetGenerateOverlapEvents(false);
	Part->SetCastShadow(false);
	Part->SetOnlyOwnerSee(true);
	Part->SetVisibility(false);   // sichtbar erst, wenn das Mesh geladen ist
}

ULABowViewComponent::ULABowViewComponent()
{
	PrimaryComponentTick.bCanEverTick = false;   // der Charakter ruft UpdateView

	BowMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/LastArrow/Art/Bow/SM_LABow.SM_LABow")));
	StringMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/LastArrow/Art/Bow/SM_LABowString.SM_LABowString")));
	ArrowMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/LastArrow/Art/Bow/SM_LAArrowNocked.SM_LAArrowNocked")));
}

void ULABowViewComponent::BeginPlay()
{
	Super::BeginPlay();
	AActor* Owner = GetOwner();
	BowMesh = Cast<UStaticMeshComponent>(Owner->GetDefaultSubobjectByName(BowMeshName));
	StringUpper = Cast<UStaticMeshComponent>(Owner->GetDefaultSubobjectByName(StringUpperName));
	StringLower = Cast<UStaticMeshComponent>(Owner->GetDefaultSubobjectByName(StringLowerName));
	ArrowMesh = Cast<UStaticMeshComponent>(Owner->GetDefaultSubobjectByName(ArrowMeshName));
	LimbUpper = Cast<UStaticMeshComponent>(Owner->GetDefaultSubobjectByName(LimbUpperName));
	LimbLower = Cast<UStaticMeshComponent>(Owner->GetDefaultSubobjectByName(LimbLowerName));
	MagMesh = Cast<UStaticMeshComponent>(Owner->GetDefaultSubobjectByName(MagMeshName));
	if (BowMesh && StringUpper && StringLower && ArrowMesh)
	{
		ApplyMeshes();
	}
	else
	{
		BowMesh = nullptr;   // Teile fehlen: Anzeige bleibt aus
	}
}

void ULABowViewComponent::ApplyMeshes()
{
	// Fehlende Assets sind kein Fehler: der Bogen bleibt dann unsichtbar (vor dem ersten LABuildBow)
	auto Apply = [](UStaticMeshComponent* Component, const TSoftObjectPtr<UStaticMesh>& Asset)
	{
		UStaticMesh* Mesh = Asset.LoadSynchronous();
		if (Mesh)
		{
			Component->SetStaticMesh(Mesh);
			Component->SetVisibility(true);
		}
	};
	Apply(BowMesh, BowMeshAsset);
	Apply(StringUpper, StringMeshAsset);
	Apply(StringLower, StringMeshAsset);
	Apply(ArrowMesh, ArrowMeshAsset);
	// Optionale Teile: Wurfarme (biegen sich beim Spannen); ohne sie bleibt der Bogen wie bisher
	auto ApplyPath = [](UStaticMeshComponent* Component, const TCHAR* Path)
	{
		if (Component)
		{
			if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_Quiet | LOAD_NoWarn))
			{
				Component->SetStaticMesh(Mesh);
				Component->SetVisibility(true);
			}
		}
	};
	ApplyPath(LimbUpper, TEXT("/Game/LastArrow/Art/Bow/SM_LABowLimb.SM_LABowLimb"));
	ApplyPath(LimbLower, TEXT("/Game/LastArrow/Art/Bow/SM_LABowLimb.SM_LABowLimb"));
	ApplyBowLook();
	ArrowMesh->SetVisibility(false);   // nur beim Spannen
}

void ULABowViewComponent::ApplyBowLook()
{
	UStaticMesh* Body = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Tripo/Bow/Bow.Bow"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	UStaticMesh* Upper = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Tripo/Bow/BowLimbUpper.BowLimbUpper"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	UStaticMesh* Lower = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Tripo/Bow/BowLimbLower.BowLimbLower"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	bTripoBow = Body && Upper && Lower && LimbUpper && LimbLower;
	if (bTripoBow)
	{
		// Maße aus dem Blender-Schnitt (Art/Tripo/Bow/bow_info.json): Gelenke bei +-13,5, Spitzen an den Enden der Wurfarme
		Shape = FLABowShape();
		Shape.bCustomTips = true;
		Shape.PivotUpper = FVector(0.f, 0.f, 13.5f);
		Shape.PivotLower = FVector(0.f, 0.f, -13.5f);
		Shape.TipUpperPos = FVector(-13.8f, 0.f, 45.f);
		Shape.TipLowerPos = FVector(-8.3f, 0.f, -45.f);
		Shape.Sag = 11.f;
		BowMesh->SetStaticMesh(Body);
		LimbUpper->SetStaticMesh(Upper);
		LimbLower->SetStaticMesh(Lower);
		LimbUpper->SetRelativeLocation(Shape.PivotUpper);
		LimbLower->SetRelativeLocation(Shape.PivotLower);
		LimbUpper->SetVisibility(true);
		LimbLower->SetVisibility(true);
	}
	else
	{
		Shape = FLABowShape();
		if (UStaticMesh* Old = BowMeshAsset.LoadSynchronous())
		{
			BowMesh->SetStaticMesh(Old);
		}
		for (UStaticMeshComponent* Limb : { LimbUpper.Get(), LimbLower.Get() })
		{
			if (Limb)
			{
				Limb->SetRelativeLocation(FVector::ZeroVector);
			}
		}
	}
}

namespace
{
	/** Lage der Armbrust-Teile im Netz-Raum (cm): Bügelgelenke, Bügelspitzen und Ruhelage des Sehnenmittelpunkts. */
	const FVector CrossbowPivotPlusY(43.98, 3.0, 6.18);    // Bügel auf der +Y-Seite (SM_LACrossbowLimbL)
	const FVector CrossbowPivotMinusY(45.79, -3.0, 6.50);  // Bügel auf der -Y-Seite (SM_LACrossbowLimbR)
	const FVector CrossbowTipPlusY(26.44, 27.51, 6.90);
	const FVector CrossbowTipMinusY(25.86, -27.77, 8.10);
	const FVector CrossbowNockRest(10.9, 0.0, 9.0);
	constexpr float CrossbowDrawBack = 15.f;      // so weit wandert der Sehnenmittelpunkt beim Spannen nach hinten
	constexpr float CrossbowMaxBendDeg = 13.f;    // so weit biegen sich die Bügel
	constexpr float CrossbowStringScale = 1.0f;   // Sehnendicke relativ zur Bogensehne

	/** Haltungen der Armbrust: freischwebend, Mündung nach vorn, kein Griff durch Hände. */
	FLABowPoseSettings MakeCrossbowPose()
	{
		FLABowPoseSettings P;
		P.Scale = 0.36f;
		P.IdleLocation = FVector(42.f, 13.f, -18.f);
		P.IdleRotation = FRotator(10.f, -14.f, 4.f);
		P.DrawLocation = FVector(38.f, 6.f, -11.f);
		P.DrawRotation = FRotator(0.f, 0.f, 0.f);
		P.AimLocation = FVector(36.f, 4.f, -10.f);
		P.AimRotation = FRotator(0.f, 0.f, 0.f);
		P.SprintLocation = FVector(30.f, 24.f, -34.f);
		P.SprintRotation = FRotator(-18.f, 28.f, 14.f);
		P.RecoilBack = 9.f;
		P.RecoilLift = 2.f;
		P.RecoilPitch = 12.f;
		P.RecoilRoll = 0.f;
		P.RaiseHoldAfterShot = 1.4f;   // oben bleiben, bis die Nachlade-Rolle durch ist
		return P;
	}
}

void ULABowViewComponent::SetCrossbow(bool bOn)
{
	if (!BowMesh || bOn == bCrossbow)
	{
		return;
	}
	if (bOn && bRifle)
	{
		SetRifle(false);
	}
	if (bOn && bMusket)
	{
		SetMusket(false);
	}
	UStaticMesh* Mesh = bOn ? LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Armbrust/SM_LACrossbow.SM_LACrossbow"), nullptr, LOAD_Quiet | LOAD_NoWarn) : BowMeshAsset.LoadSynchronous();
	if (!Mesh)
	{
		return;
	}
	bCrossbow = bOn;
	BowMesh->SetStaticMesh(Mesh);
	PoseSettings = bOn ? MakeCrossbowPose() : FLABowPoseSettings();
	// Bogenteile aus: die Armbrust hat Bügel und Sehne selbst; der Bolzen liegt in der Rinne
	ArrowMesh->SetRelativeScale3D(FVector(bOn ? 0.8f : 1.f));
	FireAge = 100.f;
	Pull = 0.f;
	// Bügel und Sehne der Armbrust: eigene Teile, die sich beim Spannen bewegen (Gelenk = Nullpunkt des Bügels)
	UStaticMesh* LimbPlus = bOn ? LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Armbrust/SM_LACrossbowLimbL.SM_LACrossbowLimbL"), nullptr, LOAD_Quiet | LOAD_NoWarn) : nullptr;
	UStaticMesh* LimbMinus = bOn ? LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Armbrust/SM_LACrossbowLimbR.SM_LACrossbowLimbR"), nullptr, LOAD_Quiet | LOAD_NoWarn) : nullptr;
	if (bOn && LimbPlus && LimbMinus && LimbUpper && LimbLower)
	{
		LimbUpper->SetStaticMesh(LimbPlus);
		LimbLower->SetStaticMesh(LimbMinus);
		LimbUpper->SetRelativeLocation(CrossbowPivotPlusY);
		LimbLower->SetRelativeLocation(CrossbowPivotMinusY);
		LimbUpper->SetRelativeRotation(FRotator::ZeroRotator);
		LimbLower->SetRelativeRotation(FRotator::ZeroRotator);
		LimbUpper->SetVisibility(true);
		LimbLower->SetVisibility(true);
		StringUpper->SetVisibility(true);
		StringLower->SetVisibility(true);
	}
	else if (!bOn)
	{
		// zurück zum Bogen: Wurfarme und Sehne wie vorher
		for (UStaticMeshComponent* Limb : { LimbUpper.Get(), LimbLower.Get() })
		{
			if (Limb)
			{
				Limb->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Bow/SM_LABowLimb.SM_LABowLimb"), nullptr, LOAD_Quiet | LOAD_NoWarn));
				Limb->SetRelativeLocation(FVector::ZeroVector);
				Limb->SetVisibility(Limb->GetStaticMesh() != nullptr);
			}
		}
		StringUpper->SetVisibility(true);
		StringLower->SetVisibility(true);
		ApplyBowLook();
	}
}

namespace
{
	/** Haltungen des Gewehrs: frei schwebend, Mündung nach vorn, tief rechts in der Ruhe, beim Zielen in der Mitte. */
	FLABowPoseSettings MakeRiflePose()
	{
		FLABowPoseSettings P;
		P.Scale = 0.34f;
		P.IdleLocation = FVector(44.f, 16.f, -23.f);
		P.IdleRotation = FRotator(8.f, -14.f, 6.f);
		P.DrawLocation = FVector(36.f, 10.f, -12.f);
		P.DrawRotation = FRotator(0.f, -3.f, 0.f);
		P.AimLocation = FVector(30.f, 0.f, -8.5f);
		P.AimRotation = FRotator(0.f, 0.f, 0.f);
		P.SprintLocation = FVector(30.f, 22.f, -32.f);
		P.SprintRotation = FRotator(-14.f, 24.f, 12.f);
		P.RecoilBack = 3.f;
		P.RecoilLift = 0.6f;
		P.RecoilPitch = 3.f;
		P.RecoilRoll = 1.2f;
		P.RaiseHoldAfterShot = 0.7f;
		P.RecoilStiffness = 520.f;
		P.RecoilDamping = 18.f;
		return P;
	}

	/** Lage des Magazinschachts im Netz-Raum des Gewehrs (cm, aus dem Blender-Schnitt, rifle_info.json). */
	const FVector RifleMagWell(5.25f, 0.f, -4.83f);
}

void ULABowViewComponent::UseBowStyle()
{
	PoseSettings = FLABowPoseSettings();
	ArrowMesh->SetRelativeScale3D(FVector::OneVector);
	FireAge = 100.f;
	Pull = 0.f;
	for (UStaticMeshComponent* Part : { StringUpper.Get(), StringLower.Get(), LimbUpper.Get(), LimbLower.Get() })
	{
		if (Part)
		{
			Part->SetVisibility(Part->GetStaticMesh() != nullptr);
		}
	}
	if (MagMesh)
	{
		MagMesh->SetVisibility(false);
	}
	ApplyBowLook();
}

void ULABowViewComponent::SetRifle(bool bOn)
{
	if (!BowMesh || bOn == bRifle)
	{
		return;
	}
	if (!bOn)
	{
		bRifle = false;
		UseBowStyle();
		return;
	}
	UStaticMesh* Body = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Tripo/Rifle/Rifle.Rifle"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	UStaticMesh* Mag = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Tripo/Rifle/RifleMag.RifleMag"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	if (!Body || !Mag || !MagMesh)
	{
		return;
	}
	if (bCrossbow)
	{
		SetCrossbow(false);
	}
	bMusket = false;
	bRifle = true;
	BowMesh->SetStaticMesh(Body);
	MagMesh->SetStaticMesh(Mag);
	MagMesh->SetRelativeLocation(RifleMagWell);
	MagMesh->SetRelativeRotation(FRotator::ZeroRotator);
	MagMesh->SetRelativeScale3D(FVector::OneVector);
	MagMesh->SetVisibility(true);
	PoseSettings = MakeRiflePose();
	for (UStaticMeshComponent* Part : { StringUpper.Get(), StringLower.Get(), LimbUpper.Get(), LimbLower.Get(), ArrowMesh.Get() })
	{
		if (Part)
		{
			Part->SetVisibility(false);
		}
	}
	ReloadAge = 100.f;
	FireAge = 100.f;
}

void ULABowViewComponent::NotifyReload(float Seconds)
{
	ReloadTime = FMath::Max(0.3f, Seconds);
	ReloadAge = 0.f;
	bRamSoundOut = bRamSoundJab = bRamSoundSeat = false;
	bMagDropped = false;
	bMagInSound = false;
	bBoltSound = false;
}

void ULABowViewComponent::EjectShell()
{
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	if (!Cylinder || !BowMesh || !BowMesh->DoesSocketExist(TEXT("Eject")))
	{
		return;
	}
	static TWeakObjectPtr<UMaterialInstanceDynamic> Brass;
	if (!Brass.IsValid())
	{
		if (UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"), nullptr, LOAD_Quiet | LOAD_NoWarn))
		{
			Brass = UMaterialInstanceDynamic::Create(Plain, GetWorld());
			Brass->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.85f, 0.55f, 0.12f));
		}
	}
	const FTransform Port = BowMesh->GetSocketTransform(TEXT("Eject"));
	const FVector Right = BowMesh->GetRightVector();
	const FVector Up = BowMesh->GetUpVector();
	const FVector Forward = BowMesh->GetForwardVector();
	const FVector Velocity = Right * FMath::RandRange(260.f, 380.f) + Up * FMath::RandRange(220.f, 340.f) - Forward * FMath::RandRange(20.f, 90.f);
	const FVector Spin(FMath::RandRange(-900.f, 900.f), FMath::RandRange(-900.f, 900.f), FMath::RandRange(-900.f, 900.f));
	ALADebris::Spawn(GetWorld(), Cylinder, Brass.Get(), FTransform(Port.Rotator(), Port.GetLocation(), FVector::OneVector), Velocity, Spin, 1.6f, ELASfx::Shell, 0.35f, 1.f, FVector(0.011f, 0.011f, 0.04f));
}

void ULABowViewComponent::DropMagazine()
{
	if (!MagMesh || !MagMesh->GetStaticMesh())
	{
		return;
	}
	const FTransform Where = MagMesh->GetComponentTransform();
	// Das leere Magazin fliegt nach rechts und unten aus dem Bild; nach 1,1 s ist es weg
	const FVector Velocity = -BowMesh->GetUpVector() * 250.f + BowMesh->GetRightVector() * FMath::RandRange(650.f, 850.f) + BowMesh->GetForwardVector() * FMath::RandRange(-40.f, 40.f);
	ALADebris::Spawn(GetWorld(), MagMesh->GetStaticMesh(), MagMesh->GetMaterial(0), Where, Velocity, FVector(FMath::RandRange(-200.f, 200.f), FMath::RandRange(-400.f, 400.f), FMath::RandRange(-300.f, 300.f)), 1.1f, ELASfx::Count);
	ULASfxSubsystem::Play2D(this, ELASfx::MagOut, 0.8f, FMath::RandRange(0.95f, 1.05f));
	MagMesh->SetVisibility(false);
}

void ULABowViewComponent::UpdateRifle(float Dt, const FLABowViewInput& Input)
{
	Time += Dt;
	RaiseHold = FMath::Max(0.f, RaiseHold - Dt);
	const bool bWantsRaised = Input.bCharging || Input.bAiming || RaiseHold > 0.f || ReloadAge < ReloadTime;
	LABowView::StepSpring(Raise, RaiseVelocity, bWantsRaised ? 1.f : 0.f,
		bWantsRaised ? PoseSettings.RaiseStiffness : PoseSettings.LowerStiffness,
		bWantsRaised ? PoseSettings.RaiseDamping : PoseSettings.LowerDamping, Dt);
	LABowView::StepSpring(Recoil, RecoilVelocity, 0.f, PoseSettings.RecoilStiffness, PoseSettings.RecoilDamping, Dt);
	AimAlpha = FMath::FInterpTo(AimAlpha, Input.bAiming ? 1.f : 0.f, Dt, 12.f);
	SprintAlpha = FMath::FInterpTo(SprintAlpha, Input.bSprinting ? 1.f : 0.f, Dt, 8.f);
	LandKick = FMath::FInterpTo(LandKick, 0.f, Dt, 10.f);
	BobPhase += Dt * (5.f + 4.f * Input.Speed01);
	FireAge += Dt;

	FLABowPoseState Pose;
	Pose.Raise = Raise;
	Pose.RaiseVelocity = RaiseVelocity;
	Pose.Aim = AimAlpha;
	Pose.Sprint = SprintAlpha;
	Pose.Time = Time;
	Pose.BobPhase = BobPhase;
	Pose.Speed01 = Input.Speed01;
	Pose.LandKick = LandKick;
	Pose.Charge = 0.f;
	Pose.Recoil = Recoil;
	FTransform Transform = LABowView::ComputePose(PoseSettings, Pose);

	// Nachladen: Gewehr kippt zur Seite, das Magazin fällt heraus, ein neues rutscht von unten hinein, der Verschluss rastet
	FVector MagOffset = FVector::ZeroVector;
	if (ReloadAge < ReloadTime)
	{
		ReloadAge += Dt;
		const float T = FMath::Clamp(ReloadAge / ReloadTime, 0.f, 1.f);
		// Ruck nach rechts (das leere Magazin fliegt heraus), dann Drehung nach links, in der das neue Magazin eingesteckt wird, dann zurück
		const float FlickIn = FMath::SmoothStep(0.f, 0.1f, T);
		const float SwingLeft = FMath::SmoothStep(0.16f, 0.34f, T);
		const float Back = FMath::SmoothStep(0.8f, 0.97f, T);
		const float Side = (FlickIn - SwingLeft * 1.9) * (1.f - Back);   // +1 Ruck rechts, -0,9 links
		Transform.SetRotation(Transform.GetRotation() * FQuat(FRotator(5.f * FMath::Abs(Side), 14.f * Side, 38.f * Side)));
		Transform.AddToTranslation(FVector(-2.f * FMath::Abs(Side), 6.f * Side, 2.f * FMath::Abs(Side)));
		if (!bMagDropped && T >= 0.1f)
		{
			bMagDropped = true;
			DropMagazine();
		}
		if (bMagDropped)
		{
			const float Slide = FMath::SmoothStep(0.46f, 0.7f, T);
			if (Slide > 0.f && MagMesh)
			{
				MagMesh->SetVisibility(true);
			}
			MagOffset = FVector(0.f, 0.f, -46.f * (1.f - Slide));
			if (!bMagInSound && T >= 0.7f)
			{
				bMagInSound = true;
				ULASfxSubsystem::Play2D(this, ELASfx::MagIn, 0.8f, FMath::RandRange(0.97f, 1.03f));
				Recoil = FMath::Max(Recoil, 0.35f);   // das Einrasten ruckt am Gewehr
			}
		}
		if (!bBoltSound && T >= 0.86f)
		{
			bBoltSound = true;
			ULASfxSubsystem::Play2D(this, ELASfx::Bolt, 0.7f, FMath::RandRange(0.97f, 1.03f));
		}
		if (T >= 1.f && MagMesh)
		{
			MagMesh->SetVisibility(true);
		}
	}
	BowMesh->SetRelativeTransform(Transform);
	if (MagMesh)
	{
		MagMesh->SetRelativeLocation(RifleMagWell + MagOffset);
	}
}

namespace
{
	/** Haltungen der Muskete: frei schwebend, groß, mit mächtigem Rückstoß. */
	FLABowPoseSettings MakeMusketPose()
	{
		FLABowPoseSettings P;
		P.Scale = 0.33f;
		P.IdleLocation = FVector(44.f, 16.f, -23.f);
		P.IdleRotation = FRotator(8.f, -14.f, 6.f);
		P.DrawLocation = FVector(38.f, 10.f, -13.f);
		P.DrawRotation = FRotator(0.f, -3.f, 0.f);
		P.AimLocation = FVector(30.f, 0.f, -9.5f);
		P.AimRotation = FRotator(0.f, 0.f, 0.f);
		P.SprintLocation = FVector(30.f, 22.f, -32.f);
		P.SprintRotation = FRotator(-14.f, 24.f, 12.f);
		P.RecoilBack = 12.f;
		P.RecoilLift = 2.5f;
		P.RecoilPitch = 18.f;
		P.RecoilRoll = 3.f;
		P.RaiseHoldAfterShot = 3.6f;
		P.RecoilStiffness = 240.f;
		P.RecoilDamping = 10.f;
		return P;
	}

	/** Ladestock in der Rille unter dem Lauf (Netz-Raum der Muskete, cm): die Spitze schließt mit der Mündung ab. */
	const FVector RamrodRest(7.5f, 0.f, -4.5f);
	constexpr float RamrodHalfLength = 52.5f;
	constexpr float MuzzleX = 60.f;
}

void ULABowViewComponent::SetMusket(bool bOn)
{
	if (!BowMesh || bOn == bMusket)
	{
		return;
	}
	if (!bOn)
	{
		bMusket = false;
		UseBowStyle();
		return;
	}
	UStaticMesh* Body = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Tripo/Musket/Musket.Musket"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	UStaticMesh* Rod = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Tripo/Ramrod/Ramrod.Ramrod"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	if (!Body || !Rod || !MagMesh)
	{
		return;
	}
	if (bCrossbow)
	{
		SetCrossbow(false);
	}
	bRifle = false;
	bMusket = true;
	BowMesh->SetStaticMesh(Body);
	MagMesh->SetStaticMesh(Rod);
	MagMesh->SetRelativeLocation(RamrodRest);
	MagMesh->SetRelativeRotation(FRotator::ZeroRotator);
	MagMesh->SetRelativeScale3D(FVector(1.f, 0.5f, 0.5f));   // der Ladestock ist im Modell dick: hier schlanker
	MagMesh->SetVisibility(true);
	PoseSettings = MakeMusketPose();
	for (UStaticMeshComponent* Part : { StringUpper.Get(), StringLower.Get(), LimbUpper.Get(), LimbLower.Get(), ArrowMesh.Get() })
	{
		if (Part)
		{
			Part->SetVisibility(false);
		}
	}
	ReloadAge = 100.f;
	FireAge = 100.f;
}

void ULABowViewComponent::SpawnSmoke()
{
	if (!BowMesh || !BowMesh->DoesSocketExist(TEXT("Muzzle")))
	{
		return;
	}
	const FVector At = BowMesh->GetSocketLocation(TEXT("Muzzle"));
	const FVector Forward = BowMesh->GetForwardVector();
	// Pulverrauch: mehrere graue Wölkchen vor der Mündung, dazu ein heller Funke
	for (int32 Index = 0; Index < 7; ++Index)
	{
		const FVector Dir = (Forward + FVector(FMath::RandRange(-0.3f, 0.3f), FMath::RandRange(-0.3f, 0.3f), FMath::RandRange(0.0f, 0.5f))).GetSafeNormal();
		ALAImpactFx::Spawn(GetWorld(), At + Forward * (4.f + 6.f * Index), Dir, LAFx::EKind::Dust, FLinearColor(0.66f, 0.66f, 0.68f), 0.035f);
	}
	ALAImpactFx::Spawn(GetWorld(), At + Forward * 3.f, Forward, LAFx::EKind::Spark, FLinearColor(1.f, 0.8f, 0.35f), 0.02f);
}

void ULABowViewComponent::UpdateMusket(float Dt, const FLABowViewInput& Input)
{
	Time += Dt;
	RaiseHold = FMath::Max(0.f, RaiseHold - Dt);
	const bool bWantsRaised = Input.bCharging || Input.bAiming || RaiseHold > 0.f || ReloadAge < ReloadTime;
	LABowView::StepSpring(Raise, RaiseVelocity, bWantsRaised ? 1.f : 0.f,
		bWantsRaised ? PoseSettings.RaiseStiffness : PoseSettings.LowerStiffness,
		bWantsRaised ? PoseSettings.RaiseDamping : PoseSettings.LowerDamping, Dt);
	LABowView::StepSpring(Recoil, RecoilVelocity, 0.f, PoseSettings.RecoilStiffness, PoseSettings.RecoilDamping, Dt);
	AimAlpha = FMath::FInterpTo(AimAlpha, Input.bAiming ? 1.f : 0.f, Dt, 12.f);
	SprintAlpha = FMath::FInterpTo(SprintAlpha, Input.bSprinting ? 1.f : 0.f, Dt, 8.f);
	LandKick = FMath::FInterpTo(LandKick, 0.f, Dt, 10.f);
	BobPhase += Dt * (5.f + 4.f * Input.Speed01);
	FireAge += Dt;

	FLABowPoseState Pose;
	Pose.Raise = Raise;
	Pose.RaiseVelocity = RaiseVelocity;
	Pose.Aim = AimAlpha;
	Pose.Sprint = SprintAlpha;
	Pose.Time = Time;
	Pose.BobPhase = BobPhase;
	Pose.Speed01 = Input.Speed01;
	Pose.LandKick = LandKick;
	Pose.Charge = 0.f;
	Pose.Recoil = Recoil;
	FTransform Transform = LABowView::ComputePose(PoseSettings, Pose);

	FVector Rod = RamrodRest;
	if (ReloadAge < ReloadTime)
	{
		ReloadAge += Dt;
		const float T = FMath::Clamp(ReloadAge / ReloadTime, 0.f, 1.f);
		// Die Mündung geht nach oben, damit der Ladestock von oben hineingestoßen werden kann
		const float Tilt = FMath::SmoothStep(0.04f, 0.2f, T) * (1.f - FMath::SmoothStep(0.86f, 0.97f, T));
		Transform.SetRotation(Transform.GetRotation() * FQuat(FRotator(52.f * Tilt, 0.f, -8.f * Tilt)));
		Transform.AddToTranslation(FVector(-4.f * Tilt, -3.f * Tilt, 6.f * Tilt));
		// Ladestock: aus der Rille ziehen, vor die Mündung heben, dreimal hineinstoßen, zurückschieben
		const float OutX = MuzzleX + RamrodHalfLength + 4.f;                      // hinteres Ende gerade vor der Mündung
		const float Slide = FMath::SmoothStep(0.14f, 0.32f, T);
		const float Lift = FMath::SmoothStep(0.32f, 0.40f, T);
		float Jab = 0.f;
		for (const float Start : { 0.40f, 0.51f, 0.62f })
		{
			Jab = FMath::Max(Jab, FMath::Sin(UE_PI * FMath::Clamp((T - Start) / 0.09f, 0.f, 1.f)));
		}
		const float Drop = FMath::SmoothStep(0.74f, 0.80f, T);
		const float Back = FMath::SmoothStep(0.80f, 0.92f, T);
		Rod.X = FMath::Lerp(RamrodRest.X, OutX, Slide) - 30.f * Jab;
		Rod.X = FMath::Lerp(Rod.X, RamrodRest.X, Back);
		Rod.Z = FMath::Lerp(RamrodRest.Z, 0.f, Lift * (1.f - Drop));
		if (!bRamSoundOut && T >= 0.15f)
		{
			bRamSoundOut = true;
			ULASfxSubsystem::Play2D(this, ELASfx::MagOut, 0.6f, 0.8f);
		}
		if (!bRamSoundJab && T >= 0.42f)
		{
			bRamSoundJab = true;
			ULASfxSubsystem::Play2D(this, ELASfx::Bolt, 0.7f, 0.85f);
		}
		if (!bRamSoundSeat && T >= 0.92f)
		{
			bRamSoundSeat = true;
			ULASfxSubsystem::Play2D(this, ELASfx::MagIn, 0.8f, 0.8f);
			Recoil = FMath::Max(Recoil, 0.25f);
		}
	}
	BowMesh->SetRelativeTransform(Transform);
	if (MagMesh)
	{
		MagMesh->SetRelativeLocation(Rod);
	}
}

void ULABowViewComponent::UpdateCrossbow(float Dt, const FLABowViewInput& InInput)
{
	FLABowViewInput Input = InInput;
#if !UE_BUILD_SHIPPING
	// Entwicklung (-LACrossbowDemo): 6-Sekunden-Takt aus 2,5 s Spannen, Schuss und Nachladen, damit sich alles fotografieren lässt
	static const bool bDemo = FParse::Param(FCommandLine::Get(), TEXT("LACrossbowDemo"));
	static float FixedPull = -1.f;
	static bool bPullRead = false;
	if (!bPullRead)
	{
		bPullRead = true;
		FParse::Value(FCommandLine::Get(), TEXT("LACrossbowPull="), FixedPull);   // -LACrossbowPull=0..1: Spannung festhalten (für Bilder)
	}
	if (FixedPull >= 0.f)
	{
		Input.bCharging = true;
		Input.Charge = FixedPull;
	}
	if (bDemo)
	{
		static float PrevCycle = 0.f;
		const float Cycle = FMath::Fmod(Time, 6.f);
		if (Cycle < 2.5f)
		{
			Input.bCharging = true;
			Input.Charge = Cycle / 2.5f;
		}
		if (PrevCycle < 2.5f && Cycle >= 2.5f)
		{
			NotifyFired(1.f);
			RaiseHold = 3.7f;   // oben bleiben: so sieht man Haltung und Bolzen
		}
		PrevCycle = Cycle;
	}
#endif
	// Gleiche Federn und Haltungen wie beim Bogen; dazu die Nachlade-Rolle
	Time += Dt;
	RaiseHold = FMath::Max(0.f, RaiseHold - Dt);
	const bool bWantsRaised = Input.bCharging || Input.bAiming || RaiseHold > 0.f;
	LABowView::StepSpring(Raise, RaiseVelocity, bWantsRaised ? 1.f : 0.f,
		bWantsRaised ? PoseSettings.RaiseStiffness : PoseSettings.LowerStiffness,
		bWantsRaised ? PoseSettings.RaiseDamping : PoseSettings.LowerDamping, Dt);
	LABowView::StepSpring(Recoil, RecoilVelocity, 0.f, PoseSettings.RecoilStiffness, PoseSettings.RecoilDamping, Dt);
	AimAlpha = FMath::FInterpTo(AimAlpha, Input.bAiming ? 1.f : 0.f, Dt, 12.f);
	SprintAlpha = FMath::FInterpTo(SprintAlpha, Input.bSprinting ? 1.f : 0.f, Dt, 8.f);
	LandKick = FMath::FInterpTo(LandKick, 0.f, Dt, 10.f);
	BobPhase += Dt * (5.f + 4.f * Input.Speed01);
	FireAge += Dt;

	FLABowPoseState Pose;
	Pose.Raise = Raise;
	Pose.RaiseVelocity = RaiseVelocity;
	Pose.Aim = AimAlpha;
	Pose.Sprint = SprintAlpha;
	Pose.Time = Time;
	Pose.BobPhase = BobPhase;
	Pose.Speed01 = Input.Speed01;
	Pose.LandKick = LandKick;
	Pose.Charge = Input.bCharging ? Input.Charge : 0.f;
	Pose.Recoil = Recoil;
	FTransform Transform = LABowView::ComputePose(PoseSettings, Pose);

	// Spannen: Sehne nach hinten, Bügel biegen sich nach hinten, der Bolzen rutscht mit
	Pull = LABowView::NextPull(Pull, Input.Charge, Input.bCharging, Dt, StringReleaseTime);
	const float PullGated = LABowView::GatedPull(Pull, Raise);
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("LACrossbowLog")) && FMath::Fmod(Time, 1.f) < Dt)
	{
		UE_LOG(LogTemp, Display, TEXT("Armbrust: Charge=%.2f Pull=%.2f Raise=%.2f Gated=%.2f Limb=%d"), Input.Charge, Pull, Raise, PullGated, LimbUpper && LimbUpper->GetStaticMesh() ? 1 : 0);
	}
#endif
	const float Wobble = FMath::Exp(-FireAge * 14.f) * FMath::Sin(FireAge * 95.f);
	const float Bend = FMath::DegreesToRadians(CrossbowMaxBendDeg) * PullGated + FMath::DegreesToRadians(2.f) * Wobble;
	FVector Nock = CrossbowNockRest - FVector(CrossbowDrawBack * PullGated, 0.f, 0.f);
	Nock.Y += Wobble * 0.9f * (1.f - PullGated);
	if (LimbUpper && LimbLower && LimbUpper->GetStaticMesh())
	{
		LimbUpper->SetRelativeRotation(FRotator(0.f, FMath::RadiansToDegrees(Bend), 0.f));
		LimbLower->SetRelativeRotation(FRotator(0.f, -FMath::RadiansToDegrees(Bend), 0.f));
		const FVector TipPlus = CrossbowPivotPlusY + FQuat(FVector::ZAxisVector, Bend).RotateVector(CrossbowTipPlusY - CrossbowPivotPlusY);
		const FVector TipMinus = CrossbowPivotMinusY + FQuat(FVector::ZAxisVector, -Bend).RotateVector(CrossbowTipMinusY - CrossbowPivotMinusY);
		PlaceString(StringUpper, TipPlus, Nock);
		PlaceString(StringLower, TipMinus, Nock);
		StringUpper->SetRelativeScale3D(FVector(CrossbowStringScale, CrossbowStringScale, StringUpper->GetRelativeScale3D().Z));
		StringLower->SetRelativeScale3D(FVector(CrossbowStringScale, CrossbowStringScale, StringLower->GetRelativeScale3D().Z));
	}

	// Nachladen: die Armbrust wirft sich hoch, macht eine volle Rolle um die Schussachse, der neue Bolzen gleitet in die Rinne
	const float T = FMath::Clamp(FireAge / CrossbowReloadTime, 0.f, 1.f);
	if (T < 1.f)
	{
		const float Spin = FMath::SmoothStep(0.f, 1.f, FMath::Clamp((T - 0.08f) / 0.72f, 0.f, 1.f));
		const float Toss = FMath::Sin(UE_PI * FMath::Clamp((T - 0.05f) / 0.8f, 0.f, 1.f));
		Transform.SetRotation(Transform.GetRotation() * FQuat(FVector::XAxisVector, FMath::DegreesToRadians(360.f) * Spin));
		Transform.AddToTranslation(FVector(2.f * Toss, 0.f, 6.f * Toss));
	}
#if !UE_BUILD_SHIPPING
	// Entwicklung (-LACrossbowSide): schräg von oben auf die Armbrust schauen, um Sehne und Bügel zu prüfen
	static const bool bSide = FParse::Param(FCommandLine::Get(), TEXT("LACrossbowSide"));
	if (bSide)
	{
		Transform.SetRotation(FQuat(FRotator(90.f, 0.f, 0.f)));
		Transform.SetLocation(FVector(34.f, 0.f, -14.f));
		Transform.SetScale3D(FVector(0.3f));
	}
#endif
	BowMesh->SetRelativeTransform(Transform);

	// Bolzen in der Rinne: während der Rolle weg, danach gleitet er von hinten an seinen Platz
	const float Slide = FMath::Clamp((T - 0.75f) / 0.25f, 0.f, 1.f);
	ArrowMesh->SetVisibility(T >= 0.75f);
	ArrowMesh->SetRelativeLocation(FVector(Nock.X + 1.f - 14.f * (1.f - FMath::SmoothStep(0.f, 1.f, Slide)), Nock.Y, 12.5f));
}

void ULABowViewComponent::PlaceString(UStaticMeshComponent* Component, const FVector& TipLocal, const FVector& NockLocal) const
{
	const LABowView::FSegment Segment = LABowView::MakeSegment(TipLocal, NockLocal);
	Component->SetRelativeLocationAndRotation(Segment.Mid, Segment.Rotation);
	Component->SetRelativeScale3D(FVector(1.f, 1.f, Segment.Length / StringMeshHeight));
}

void ULABowViewComponent::NotifyFired(float Charge)
{
	if (bMusket)
	{
		Recoil = 1.f;
		RecoilVelocity = 0.f;
		RaiseHold = PoseSettings.RaiseHoldAfterShot;
		FireAge = 0.f;
		SpawnSmoke();
		return;
	}
	if (bRifle)
	{
		Recoil = 1.f;
		RecoilVelocity = 0.f;
		RaiseHold = PoseSettings.RaiseHoldAfterShot;
		FireAge = 0.f;
		if (!FParse::Param(FCommandLine::Get(), TEXT("LANoShell")))
		{
			EjectShell();
		}
		if (!FParse::Param(FCommandLine::Get(), TEXT("LANoFlash")) && BowMesh && BowMesh->DoesSocketExist(TEXT("Muzzle")))
		{
			ALAImpactFx::Spawn(GetWorld(), BowMesh->GetSocketLocation(TEXT("Muzzle")), BowMesh->GetForwardVector(), LAFx::EKind::Spark, FLinearColor(1.f, 0.75f, 0.3f), 0.035f);
		}
		return;
	}
	Recoil = 0.5f + 0.5f * FMath::Clamp(Charge, 0.f, 1.f);
	RecoilVelocity = 0.f;
	RaiseHold = PoseSettings.RaiseHoldAfterShot;
	FireAge = 0.f;
}

void ULABowViewComponent::UpdateView(float DeltaSeconds, const FLABowViewInput& InInput)
{
	FLABowViewInput Input = InInput;
#if !UE_BUILD_SHIPPING
	// Entwicklung: -LABowPull=0..1 hält den Bogen gespannt (für Bilder von Sehne und Wurfarmen)
	static float FixedBowPull = -1.f;
	static bool bBowPullRead = false;
	if (!bBowPullRead)
	{
		bBowPullRead = true;
		FParse::Value(FCommandLine::Get(), TEXT("LABowPull="), FixedBowPull);
	}
	if (FixedBowPull >= 0.f)
	{
		Input.bCharging = true;
		Input.Charge = FixedBowPull;
	}
#endif
	if (!BowMesh || !BowMesh->GetStaticMesh())
	{
		return;
	}

	// Lange Frames würden die Federn instabil machen
	const float Dt = FMath::Min(DeltaSeconds, 1.f / 30.f);
	if (bMusket)
	{
		UpdateMusket(Dt, Input);
		return;
	}
	if (bRifle)
	{
		UpdateRifle(Dt, Input);
		return;
	}
	if (bCrossbow)
	{
		UpdateCrossbow(Dt, Input);
		return;
	}
	Time += Dt;
	RaiseHold = FMath::Max(0.f, RaiseHold - Dt);

	// Oben, solange gespannt, gezielt oder kurz nach dem Schuss; sonst sinkt der Bogen in die Ruhe
	const bool bWantsRaised = Input.bCharging || Input.bAiming || RaiseHold > 0.f;
	LABowView::StepSpring(Raise, RaiseVelocity, bWantsRaised ? 1.f : 0.f,
		bWantsRaised ? PoseSettings.RaiseStiffness : PoseSettings.LowerStiffness,
		bWantsRaised ? PoseSettings.RaiseDamping : PoseSettings.LowerDamping, Dt);
	LABowView::StepSpring(Recoil, RecoilVelocity, 0.f, PoseSettings.RecoilStiffness, PoseSettings.RecoilDamping, Dt);

	AimAlpha = FMath::FInterpTo(AimAlpha, Input.bAiming ? 1.f : 0.f, Dt, 12.f);
	SprintAlpha = FMath::FInterpTo(SprintAlpha, Input.bSprinting ? 1.f : 0.f, Dt, 8.f);
	LandKick = FMath::FInterpTo(LandKick, 0.f, Dt, 10.f);
	BobPhase += Dt * (5.f + 4.f * Input.Speed01);
	Pull = LABowView::NextPull(Pull, Input.Charge, Input.bCharging, Dt, StringReleaseTime);

	FLABowPoseState Pose;
	Pose.Raise = Raise;
	Pose.RaiseVelocity = RaiseVelocity;
	Pose.Aim = AimAlpha;
	Pose.Sprint = SprintAlpha;
	Pose.Time = Time;
	Pose.BobPhase = BobPhase;
	Pose.Speed01 = Input.Speed01;
	Pose.LandKick = LandKick;
	Pose.Charge = Input.bCharging ? Input.Charge : 0.f;
	Pose.Recoil = Recoil;
	BowMesh->SetRelativeTransform(LABowView::ComputePose(PoseSettings, Pose));

	// Wurfarme biegen sich mit der Spannung nach hinten (zum Schuetzen), die Sehnenenden wandern mit
	FireAge += Dt;
	const float PullGated = LABowView::GatedPull(Pull, Raise);
	const float Bend = FMath::DegreesToRadians(11.f) * PullGated;
	const FQuat BendUpper(FVector::YAxisVector, -Bend);
	const FQuat BendLower(FVector::YAxisVector, Bend);
	if (LimbUpper && LimbLower && LimbUpper->GetStaticMesh())
	{
		LimbUpper->SetRelativeRotation(BendUpper);
		// Der selbstgebaute Bogen hat einen gespiegelten oberen Arm als unteren; der Tripo-Bogen hat zwei eigene Arme
		LimbLower->SetRelativeRotation(bTripoBow ? BendLower : BendLower * FQuat(FVector::XAxisVector, UE_PI));
	}
	// Die Spitzen schwingen mit ihrem Arm um das Gelenk (beim selbstgebauten Bogen liegt es im Ursprung)
	const FVector TipUpper = Shape.PivotUpper + BendUpper.RotateVector(LABowView::TipLocal(Shape, true) - Shape.PivotUpper);
	const FVector TipLower = Shape.PivotLower + BendLower.RotateVector(LABowView::TipLocal(Shape, false) - Shape.PivotLower);

	// Erst wenn der Bogen oben ist, wird die Sehne gezogen; nach dem Loslassen schwingt sie kurz nach
	FVector Nock = LABowView::NockLocal(Shape, PullGated);
	const float Wobble = FMath::Exp(-FireAge * 15.f) * FMath::Sin(FireAge * 105.f) * 3.2f * (Raise > 0.4f ? 1.f : 0.f);
	Nock.Y += Wobble * (1.f - PullGated);
	PlaceString(StringUpper, TipUpper, Nock);
	PlaceString(StringLower, TipLower, Nock);

	// Pfeil: beim Spannen gleitet er kurz von unten an die Sehne (ohne Hand nur ein kleiner Weg)
	NockAlpha = FMath::FInterpConstantTo(NockAlpha, Input.bCharging ? 1.f : 0.f, Dt, Input.bCharging ? 6.f : 40.f);
	const FVector Reach = FVector(-3.f, 0.f, -9.f) * (1.f - NockAlpha);
	if (ArrowMesh->GetStaticMesh())
	{
		ArrowMesh->SetVisibility(NockAlpha > 0.02f && Raise > 0.3f);
		ArrowMesh->SetRelativeLocation(Nock + Reach);
	}
}
