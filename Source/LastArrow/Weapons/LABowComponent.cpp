#include "Weapons/LABowComponent.h"
#include "Arrows/LAArrowDefinition.h"
#include "Arrows/LALoadoutComponent.h"
#include "Core/LASfx.h"
#include "Weapons/LAArrowProjectile.h"
#include "Weapons/LAProjectilePool.h"
#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

namespace
{
	TAutoConsoleVariable<int32> CVarAmmo(TEXT("dd.Ammo"), 1, TEXT("1 = Pfeile werden aus dem Köcher verbraucht (füllen sich nach), 0 = unbegrenzt."));
}

ULABowComponent::ULABowComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;   // läuft nur, solange gespannt wird (Spannungsstufen)
	SetIsReplicatedByDefault(true);   // für die RPCs und den Köcher
	ArrowClass = ALAArrowProjectile::StaticClass();
}

void ULABowComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ULABowComponent, ArrowsLeft);
}

void ULABowComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetOwner()->HasAuthority())
	{
		QuiverFloat = Stats.MaxArrows;
		RefreshArrowsLeft();
		GetWorld()->GetTimerManager().SetTimer(RegenTimer, this, &ULABowComponent::RegenQuiver, 0.1f, true);
	}
}

APawn* ULABowComponent::GetPawn() const
{
	return Cast<APawn>(GetOwner());
}

bool ULABowComponent::IsLocallyControlled() const
{
	const APawn* Pawn = GetPawn();
	return Pawn && Pawn->IsLocallyControlled();
}

void ULABowComponent::SetMuzzle(USceneComponent* InMuzzleComponent, FName InSocketName)
{
	MuzzleComponent = InMuzzleComponent;
	MuzzleSocket = InSocketName;
}

FVector ULABowComponent::GetMuzzleWorldLocation() const
{
	const USceneComponent* Muzzle = MuzzleComponent.Get();
	return Muzzle ? Muzzle->GetSocketLocation(MuzzleSocket) : FVector::ZeroVector;
}

// ---------------------------------------------------------------------------------------------
// Köcher
// ---------------------------------------------------------------------------------------------

bool ULABowComponent::IsAmmoEnabled() const
{
	return CVarAmmo.GetValueOnAnyThread() > 0;
}

bool ULABowComponent::CanAffordSelected() const
{
	if (UsesMagazine(SelectedKind))
	{
		return !IsReloading();   // das Magazin ersetzt den Köcher
	}
	return !IsAmmoEnabled() || LABowFeel::CanAfford(float(ArrowsLeft), GetKindCost(SelectedKind));
}

bool ULABowComponent::UsesMagazine(int32 Kind) const
{
	const ULAArrowDefinition* Weapon = GetDefinition(Kind);
	return Weapon && Weapon->MagazineSize > 0;
}

int32 ULABowComponent::GetMagSize(int32 Kind) const
{
	const ULAArrowDefinition* Weapon = GetDefinition(Kind);
	return Weapon ? Weapon->MagazineSize : 0;
}

int32 ULABowComponent::GetMagRounds(int32 Kind) const
{
	const int32 Size = GetMagSize(Kind);
	return MagRounds.IsValidIndex(Kind) && MagRounds[Kind] >= 0 ? FMath::Min(MagRounds[Kind], Size) : Size;
}

bool ULABowComponent::IsReloading() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < ReloadEndTime;
}

bool ULABowComponent::IsAutomatic(int32 Kind) const
{
	const ULAArrowDefinition* Weapon = GetDefinition(Kind);
	return Weapon && Weapon->bAutomatic;
}

void ULABowComponent::FireAutomatic()
{
	if (!CanAffordSelected())
	{
		return;   // lädt gerade nach
	}
	Fire(1.f);
}

void ULABowComponent::RefreshArrowsLeft()
{
	ArrowsLeft = FMath::FloorToInt(QuiverFloat + 0.001f);
}

void ULABowComponent::RegenQuiver()
{
	const float Before = QuiverFloat;
	QuiverFloat = LABowFeel::QuiverStep(QuiverFloat, Stats.MaxArrows, Stats.ArrowRegenPerSecond, 0.1f);
	if (QuiverFloat != Before)
	{
		RefreshArrowsLeft();
	}
}

bool ULABowComponent::TryConsume(int32 Cost)
{
	if (!IsAmmoEnabled())
	{
		return true;
	}
	if (!LABowFeel::CanAfford(QuiverFloat, Cost))
	{
		return false;
	}
	QuiverFloat -= float(Cost);
	RefreshArrowsLeft();
	return true;
}

void ULABowComponent::SetLoadout(ULALoadoutComponent* InLoadout)
{
	Loadout = InLoadout;
	if (InLoadout)
	{
		InLoadout->OnChanged.AddUniqueDynamic(this, &ULABowComponent::HandleLoadoutChanged);
		HandleLoadoutChanged();
	}
}

void ULABowComponent::HandleLoadoutChanged()
{
	// Wurde ein Slot neu belegt, startet das Magazin wieder voll
	MagRounds.Init(-1, ULALoadoutComponent::MaxSlots);
	// Wurde der gewählte Slot geleert oder ersetzt, auf einen belegten springen und die Anzeige informieren
	if (!IsKindAvailable(SelectedKind))
	{
		SelectedKind = LALoadout::NextOccupied(Loadout->GetOccupied(), SelectedKind, 1);
	}
	OnArrowKindChanged.Broadcast(SelectedKind);
}

int32 ULABowComponent::GetKindCount() const
{
	return Loadout.IsValid() ? ULALoadoutComponent::MaxSlots : int32(LABowFeel::EArrowKind::Count);
}

bool ULABowComponent::IsKindAvailable(int32 Kind) const
{
	if (Kind < 0 || Kind >= GetKindCount())
	{
		return false;
	}
	return !Loadout.IsValid() || Loadout->GetSlot(Kind) != nullptr;
}

void ULABowComponent::SelectKind(int32 Kind)
{
	if (!IsKindAvailable(Kind) || Kind == SelectedKind)
	{
		return;
	}
	SelectedKind = Kind;
	if (IsLocallyControlled())
	{
		ULASfxSubsystem::Play2D(this, ELASfx::Switch, 0.7f, 0.9f + 0.1f * float(Kind));
	}
	OnArrowKindChanged.Broadcast(SelectedKind);
}

void ULABowComponent::CycleKind(int32 Direction)
{
	TArray<bool> Available;
	for (int32 Kind = 0; Kind < GetKindCount(); ++Kind)
	{
		Available.Add(IsKindAvailable(Kind));
	}
	SelectKind(LALoadout::NextOccupied(Available, SelectedKind, Direction));
}

// ---------------------------------------------------------------------------------------------
// Eingabe (nur beim lokal steuernden Spieler)
// ---------------------------------------------------------------------------------------------

void ULABowComponent::PressFire()
{
	bTriggerHeld = true;
	if (GetWorld()->GetTimeSeconds() >= NextReadyTime)
	{
		if (IsAutomatic(SelectedKind))
		{
			FireAutomatic();
		}
		else
		{
			BeginCharge();
		}
	}
	// sonst lädt der Bogen noch nach: OnReady() startet das Spannen, solange die Taste gehalten wird
}

void ULABowComponent::ReleaseFire()
{
	bTriggerHeld = false;
	if (IsAutomatic(SelectedKind))
	{
		return;   // Dauerfeuer endet einfach mit dem Loslassen
	}
	if (bCharging)
	{
		Fire(GetCharge());
	}
	else if (NextReadyTime - GetWorld()->GetTimeSeconds() <= BufferWindow)
	{
		bBufferedTap = true;   // Tipp kurz vor Ende des Nachladens: Schnellschuss nachholen
	}
}

void ULABowComponent::BeginCharge()
{
	if (!CanAffordSelected())
	{
		// Köcher leer: nur Klick, kein Spannen (nicht öfter als dreimal pro Sekunde)
		const double Now = GetWorld()->GetTimeSeconds();
		if (Now - LastEmptyClickTime > 0.3 && IsLocallyControlled())
		{
			LastEmptyClickTime = Now;
			ULASfxSubsystem::Play2D(this, ELASfx::Empty, 0.8f);
		}
		return;
	}
	bCharging = true;
	LastStage = 0;
	ChargeStartTime = GetWorld()->GetTimeSeconds();
	SetComponentTickEnabled(true);
	if (IsLocallyControlled())
	{
		StopDrawSound();
		DrawSound = ULASfxSubsystem::Play2DHandle(this, ELASfx::Draw, 0.8f);
	}
	OnChargeStarted.Broadcast();   // Sehnen-Animation, Knarren, Lauftempo
}

void ULABowComponent::StopDrawSound()
{
	if (DrawSound)
	{
		DrawSound->FadeOut(0.06f, 0.f);
		DrawSound = nullptr;
	}
}

void ULABowComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bCharging)
	{
		SetComponentTickEnabled(false);
		return;
	}
	const int32 Stage = LABowFeel::StageOf(GetCharge());
	while (LastStage < Stage)
	{
		++LastStage;
		OnChargeStage.Broadcast(LastStage);
		if (IsLocallyControlled())
		{
			// Rast-Klick je Stufe, bei voller Spannung ein heller Ton
			ULASfxSubsystem::Play2D(this, LastStage >= LABowFeel::StageCount - 1 ? ELASfx::StageFull : ELASfx::StageTick, 0.8f, LABowFeel::StagePitch(LastStage));
		}
	}
}

float ULABowComponent::GetCharge() const
{
	if (!bCharging || GetChargeTime() <= 0.f)
	{
		return bCharging ? 1.f : 0.f;
	}
	const float Linear = FMath::Clamp(float(GetWorld()->GetTimeSeconds() - ChargeStartTime) / GetChargeTime(), 0.f, 1.f);
	return 1.f - FMath::Square(1.f - Linear);   // ease-out: die erste Hälfte kommt schnell
}

void ULABowComponent::OnReady()
{
	if (bBufferedTap)
	{
		bBufferedTap = false;
		Fire(0.f);
	}
	else if (bTriggerHeld)
	{
		if (IsAutomatic(SelectedKind))
		{
			FireAutomatic();
		}
		else
		{
			BeginCharge();
		}
	}
}

void ULABowComponent::PlayNock()
{
	if (IsLocallyControlled())
	{
		ULASfxSubsystem::Play2D(this, ELASfx::Nock, 0.6f, FMath::RandRange(0.95f, 1.05f));
	}
}

void ULABowComponent::Fire(float Charge)
{
	bCharging = false;
	SetComponentTickEnabled(false);
	StopDrawSound();

	// Köcher: Der Server (auch der Host) zieht die Pfeile ab, ein Client rechnet für die Anzeige mit
	const int32 Cost = GetKindCost(SelectedKind);
	const bool bAuthority = GetOwner()->HasAuthority();
	const bool bMagazine = UsesMagazine(SelectedKind);
	if (IsAmmoEnabled() && !bMagazine)
	{
		const bool bOk = bAuthority ? TryConsume(Cost) : LABowFeel::CanAfford(float(ArrowsLeft), Cost);
		if (!bOk)
		{
			if (IsLocallyControlled())
			{
				ULASfxSubsystem::Play2D(this, ELASfx::Empty, 0.8f);
			}
			return;
		}
		if (!bAuthority)
		{
			ArrowsLeft = FMath::Max(0, ArrowsLeft - Cost);
		}
	}

	const FLAShot Shot = BuildShot(Charge);

	// Der Schütze sieht seinen Pfeil sofort. Auf dem Server (Host) ist es gleich der echte Pfeil.
	SpawnArrows(Shot, /*bCosmetic*/ !bAuthority);
	if (bAuthority)
	{
		LastServerShotTime = GetWorld()->GetTimeSeconds();
		Multicast_FireCosmetic(Shot);
	}
	else
	{
		Server_Fire(Shot);
	}

	PlayFireSfx(Shot, /*bLocalShooter*/ true);
	NextReadyTime = GetWorld()->GetTimeSeconds() + GetFireInterval();
	GetWorld()->GetTimerManager().SetTimer(ReadyTimer, this, &ULABowComponent::OnReady, GetFireInterval());
	if (!bMagazine)
	{
		GetWorld()->GetTimerManager().SetTimer(NockTimer, this, &ULABowComponent::PlayNock, GetFireInterval() * 0.55f);
	}
	OnFired.Broadcast(Charge, Charge >= FullChargeThreshold);   // Animation, Sound, Kamera-Kick

	// Magazin: nach dem letzten Schuss nachladen (Magazin raus, neues rein), danach geht es weiter
	if (bMagazine)
	{
		if (!MagRounds.IsValidIndex(SelectedKind))
		{
			MagRounds.Init(-1, ULALoadoutComponent::MaxSlots);
		}
		MagRounds[SelectedKind] = GetMagRounds(SelectedKind) - 1;
		if (MagRounds[SelectedKind] <= 0)
		{
			MagRounds[SelectedKind] = -1;   // das neue Magazin ist voll
			const ULAArrowDefinition* Weapon = GetDefinition(SelectedKind);
			const float ReloadSeconds = Weapon ? FMath::Max(0.2f, Weapon->ReloadTime) : 2.f;
			NextReadyTime = GetWorld()->GetTimeSeconds() + ReloadSeconds;
			ReloadEndTime = NextReadyTime;
			GetWorld()->GetTimerManager().SetTimer(ReadyTimer, this, &ULABowComponent::OnReady, ReloadSeconds);
			OnReloadStarted.Broadcast(ReloadSeconds);
		}
	}
}

void ULABowComponent::PlayFireSfx(const FLAShot& Shot, bool bLocalShooter)
{
	const bool bFull = Shot.Charge >= FullChargeThreshold;
	const ULAArrowDefinition* Weapon = GetDefinition(int32(Shot.Kind));
	const bool bMusket = Weapon && Weapon->ProjectileKind == ELAProjectileKind::MusketBall;
	const bool bGun = bMusket || (Weapon && Weapon->ProjectileKind == ELAProjectileKind::Bullet);
	const ELASfx Sound = bGun ? ELASfx::GunShot : (bFull ? ELASfx::ReleaseFull : ELASfx::ReleaseLight);
	if (bLocalShooter)
	{
		ULASfxSubsystem::Play2D(this, Sound, bGun ? 0.8f : 0.9f, FMath::RandRange(0.96f, 1.04f) * (bMusket ? 0.55f : 1.f));   // die Muskete knallt tiefer
	}
	else
	{
		ULASfxSubsystem::PlayAt(this, Sound, Shot.Muzzle, 0.9f, FMath::RandRange(0.96f, 1.04f));
	}
}

// ---------------------------------------------------------------------------------------------
// Schuss bauen und Pfeile erzeugen
// ---------------------------------------------------------------------------------------------

FLAShot ULABowComponent::BuildShot(float Charge) const
{
	FLAShot Shot;
	Shot.Charge = FMath::Clamp(Charge, 0.f, 1.f);
	Shot.bAiming = bAiming;
	Shot.Kind = uint8(SelectedKind);

	const APawn* Pawn = GetPawn();
	const AController* Controller = Pawn ? Pawn->GetController() : nullptr;
	if (!Controller)
	{
		return Shot;
	}

	FVector CamLoc;
	FRotator CamRot;
	Controller->GetPlayerViewPoint(CamLoc, CamRot);

	// 1. Zielpunkt unter dem Fadenkreuz bestimmen
	FHitResult AimHit;
	const FVector TraceEnd = CamLoc + CamRot.Vector() * 20000.f;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BowAim), false, GetOwner());
	const FVector AimPoint = GetWorld()->LineTraceSingleByChannel(AimHit, CamLoc, TraceEnd, ECC_Visibility, Params)
		? AimHit.ImpactPoint : TraceEnd;

	// 2. Vom Bogen aus auf diesen Punkt schießen: kein Versatz zwischen Fadenkreuz und Pfeil
	Shot.Muzzle = GetMuzzleLocation(CamLoc, CamRot);
	Shot.AimDir = (AimPoint - Shot.Muzzle).GetSafeNormal();
	// Streuung der Waffe (Gewehr): zufällig im Kegel um die Zielrichtung; der Schuss trägt die fertige Richtung zu Server und Mitspielern
	if (const ULAArrowDefinition* Weapon = GetDefinition(SelectedKind))
	{
		if (Weapon->SpreadDeg > 0.f)
		{
			const float Spread = bAiming ? Weapon->SpreadDeg * 0.5f : Weapon->SpreadDeg;
			Shot.AimDir = FMath::VRandCone(Shot.AimDir, FMath::DegreesToRadians(Spread));
		}
	}
	Shot.Up = FRotationMatrix(CamRot).GetUnitAxis(EAxis::Z);
	return Shot;
}

FVector ULABowComponent::GetMuzzleLocation(const FVector& ViewLoc, const FRotator& ViewRot) const
{
	if (const USceneComponent* Muzzle = MuzzleComponent.Get())
	{
		return Muzzle->GetSocketLocation(MuzzleSocket);
	}
	const FRotationMatrix M(ViewRot);
	return ViewLoc + M.GetUnitAxis(EAxis::X) * 40.f + M.GetUnitAxis(EAxis::Y) * 12.f - M.GetUnitAxis(EAxis::Z) * 10.f;
}

FLAArrowPayload ULABowComponent::BuildPayload(float Charge, int32 KindIndex) const
{
	const bool bFull = Charge >= FullChargeThreshold;
	// Mit Loadout bestimmt allein die Definition die Wirkung; die eingebauten Pfeilarten gelten nur ohne Loadout
	const LABowFeel::EArrowKind Kind = Loadout.IsValid() ? LABowFeel::EArrowKind::Normal
		: LABowFeel::EArrowKind(FMath::Clamp(KindIndex, 0, int32(LABowFeel::EArrowKind::Count) - 1));
	const LABowFeel::FKindEffect Effect = LABowFeel::EffectOf(Kind);

	FLAArrowPayload Payload;
	Payload.Damage = Stats.BaseDamage * FMath::Lerp(1.f, Stats.FullChargeDamageMul, Charge) * (bFull ? Stats.FullChargeBonus : 1.f);
	Payload.GravityScale = FMath::Lerp(Stats.MinGravity, Stats.MaxGravity, Charge);
	Payload.RicochetsLeft = Stats.Ricochets;
	Payload.RicochetRadius = Stats.RicochetRadius;
	Payload.BurnDps = FMath::Max(Stats.BurnDps, Effect.BurnDps);
	Payload.BurnDuration = FMath::Max(Stats.BurnDuration, Effect.BurnDuration);
	Payload.ChainJumps = Stats.ChainJumps;
	Payload.ChainDamage = Stats.ChainDamage;
	Payload.ArrowKind = uint8(Kind);
	Payload.Element = Kind == LABowFeel::EArrowKind::Fire ? ELAElement::Fire : ELAElement::None;
	Payload.SlowFactor = Effect.SlowFactor;
	Payload.SlowDuration = Effect.SlowDuration;
	Payload.ExplosionRadius = Effect.ExplosionRadius;
	Payload.ExplosionDamage = Effect.ExplosionDamage;
	Payload.DirectDamageFactor = LABowFeel::DirectDamageFactor(Kind);

	// Pfeilart als Data Asset überschreibt die eingebauten Werte (Architektur 8)
	Payload.bChainReaction = Loadout.IsValid() && Loadout->HasFlag(TEXT("ChainReaction"));
	const ULAArrowDefinition* Definition = GetDefinition(KindIndex);
	TArray<FLAStatModifier> Mods;
	GatherModifiers(Definition, Mods);
	if (Definition)
	{
		Definition->ApplyTo(Payload, Mods);
		if (Definition->ProjectileKind == ELAProjectileKind::Bullet || Definition->ProjectileKind == ELAProjectileKind::MusketBall)
		{
			Payload.GravityScale = Definition->ProjectileKind == ELAProjectileKind::MusketBall ? 0.25f : 0.1f;   // Kugeln fliegen fast gerade, Musketenkugeln fallen etwas
		}
	}
	else
	{
		ULAArrowDefinition::ResolveModifiers(Payload, Mods);
	}

	const APawn* Pawn = GetPawn();
	Payload.InstigatorController = Pawn ? Pawn->GetController() : nullptr;
	Payload.SourceBow = const_cast<ULABowComponent*>(this);
	return Payload;
}

void ULABowComponent::SpawnArrows(const FLAShot& Shot, bool bCosmetic)
{
	ULAProjectilePool* Pool = GetWorld()->GetSubsystem<ULAProjectilePool>();
	if (!Pool)
	{
		return;
	}

	const FLAArrowPayload Payload = BuildPayload(Shot.Charge, int32(Shot.Kind));
	const ULAArrowDefinition* Definition = GetDefinition(int32(Shot.Kind));
	const float Speed = (Definition && Definition->FixedProjectileSpeed > 0.f ? Definition->FixedProjectileSpeed : FMath::Lerp(Stats.MinSpeed, Stats.MaxSpeed, Shot.Charge)) * LAStats::Resolve(1.f, BowWideModifiers(), ELAStat::ProjectileSpeed);
	const int32 Extra = (Definition ? Definition->ExtraProjectiles : 0) + LAStats::ResolveCount(0.f, BowWideModifiers(), ELAStat::ProjectileCount);
	// Mehrere Pfeile fliegen als Salve: kurz hintereinander, alle mit derselben Kraft und Richtung wie der erste, so trifft jeder das anvisierte Ziel
	const int32 N = FMath::Max(1, Stats.ArrowCount + Extra);
	constexpr float SalvoGap = 0.09f;
	auto Loose = [this, Payload, Shot, Speed, bCosmetic]()
	{
		if (ULAProjectilePool* LoosePool = GetWorld() ? GetWorld()->GetSubsystem<ULAProjectilePool>() : nullptr)
		{
			if (ALAArrowProjectile* Arrow = LoosePool->Acquire(ArrowClass, GetOwner()))
			{
				Arrow->Launch(Shot.Muzzle, Shot.AimDir, Speed, Payload, bCosmetic);
			}
		}
	};
	Loose();
	for (int32 i = 1; i < N; ++i)
	{
		FTimerHandle Handle;
		GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, Loose), SalvoGap * float(i), false);
	}
}

// ---------------------------------------------------------------------------------------------
// Netzwerk
// ---------------------------------------------------------------------------------------------

bool ULABowComponent::ValidateShot(const FLAShot& Shot)
{
	const APawn* Pawn = GetPawn();
	if (!Pawn || !FMath::IsFinite(Shot.Charge))
	{
		return false;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - LastServerShotTime < GetFireIntervalFor(int32(Shot.Kind)) * FireIntervalTolerance)
	{
		return false;   // schneller als der Bogen nachladen kann
	}
	if (FVector::DistSquared(Shot.Muzzle, Pawn->GetActorLocation()) > FMath::Square(MaxMuzzleDistance))
	{
		return false;
	}
	LastServerShotTime = Now;
	return true;
}

void ULABowComponent::Server_Fire_Implementation(const FLAShot& InShot)
{
	FLAShot Shot = InShot;
	Shot.Charge = FMath::Clamp(Shot.Charge, 0.f, 1.f);
	Shot.Kind = uint8(IsKindAvailable(int32(Shot.Kind)) ? int32(Shot.Kind) : 0);   // unbekannte oder leere Slots zählen als Slot 0
	if (!ValidateShot(Shot))
	{
		return;
	}
	if (!UsesMagazine(int32(Shot.Kind)) && !TryConsume(GetKindCost(int32(Shot.Kind))))
	{
		return;   // Köcher des Servers ist leer: der Pfeil des Clients bleibt eine Attrappe
	}

	SpawnArrows(Shot, /*bCosmetic*/ false);   // echte Pfeile, machen Schaden
	Multicast_FireCosmetic(Shot);
}

void ULABowComponent::Multicast_FireCosmetic_Implementation(const FLAShot& Shot)
{
	// Server und Schütze haben ihre Pfeile schon
	if (GetOwner()->HasAuthority() || IsLocallyControlled())
	{
		return;
	}
	SpawnArrows(Shot, /*bCosmetic*/ true);
	PlayFireSfx(Shot, /*bLocalShooter*/ false);
	OnFired.Broadcast(Shot.Charge, Shot.Charge >= FullChargeThreshold);   // Animation und Sound für Mitspieler
}

void ULABowComponent::NotifyHitConfirmed(const FLAHitInfo& HitInfo)
{
	if (HitInfo.Damage <= 0.f)
	{
		return;
	}
	// Abschuss: ein Pfeil kommt zurück in den Köcher
	if (HitInfo.bKilled && GetOwner()->HasAuthority() && IsAmmoEnabled())
	{
		QuiverFloat = FMath::Min(Stats.MaxArrows, QuiverFloat + Stats.KillRefund);
		RefreshArrowsLeft();
	}
	if (IsLocallyControlled())
	{
		OnHitConfirmed.Broadcast(HitInfo);   // Host schießt selbst
	}
	else
	{
		Client_HitConfirmed(HitInfo);
	}
}

void ULABowComponent::Client_HitConfirmed_Implementation(const FLAHitInfo& HitInfo)
{
	OnHitConfirmed.Broadcast(HitInfo);
}

const ULAArrowDefinition* ULABowComponent::GetDefinition(int32 Kind) const
{
	if (Loadout.IsValid())
	{
		return Loadout->GetSlot(Kind);
	}
	return ArrowDefinitions.IsValidIndex(Kind) ? ArrowDefinitions[Kind].Get() : nullptr;
}

void ULABowComponent::GatherModifiers(const ULAArrowDefinition* Definition, TArray<FLAStatModifier>& Out) const
{
	Out = RunModifiers;
	if (Loadout.IsValid())
	{
		Loadout->GatherModifiers(Definition, Out);
	}
}

int32 ULABowComponent::GetKindCost(int32 Kind) const
{
	if (const ULAArrowDefinition* Definition = GetDefinition(Kind))
	{
		return FMath::Max(1, Definition->QuiverCost);
	}
	return LABowFeel::ArrowCost(LABowFeel::EArrowKind(FMath::Clamp(Kind, 0, int32(LABowFeel::EArrowKind::Count) - 1)));
}

float ULABowComponent::GetFireInterval() const
{
	return GetFireIntervalFor(SelectedKind);
}

float ULABowComponent::GetFireIntervalFor(int32 Kind) const
{
	// Jede Waffe hat ihren eigenen Takt (Armbrust: lange Nachladezeit)
	const ULAArrowDefinition* Weapon = GetDefinition(Kind);
	const float WeaponFactor = Weapon ? Weapon->FireIntervalFactor : 1.f;
	return Stats.FireInterval * WeaponFactor / FMath::Max(0.1f, LAStats::Resolve(1.f, BowWideModifiers(), ELAStat::AttackSpeed));
}

float ULABowComponent::GetChargeTime() const
{
	const ULAArrowDefinition* Weapon = GetDefinition(SelectedKind);
	const float WeaponFactor = Weapon ? Weapon->ChargeTimeFactor : 1.f;
	return Stats.ChargeTime * WeaponFactor / FMath::Max(0.1f, LAStats::Resolve(1.f, BowWideModifiers(), ELAStat::AttackSpeed));
}

TArray<FLAStatModifier> ULABowComponent::BowWideModifiers() const
{
	TArray<FLAStatModifier> Mods;
	GatherModifiers(nullptr, Mods);
	return Mods;
}
