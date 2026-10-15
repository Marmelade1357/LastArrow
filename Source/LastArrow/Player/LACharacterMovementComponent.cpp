#include "Player/LACharacterMovementComponent.h"
#include "GameFramework/Character.h"
#include "Player/LAMovementMath.h"

// ---------- FLASavedMove ----------

void FLASavedMove::Clear()
{
	Super::Clear();
	bSavedWantsSprint = false;
	bSavedWantsSlow = false;
}

uint8 FLASavedMove::GetCompressedFlags() const
{
	uint8 Result = Super::GetCompressedFlags();
	if (bSavedWantsSprint)
	{
		Result |= FLAG_Custom_0;
	}
	if (bSavedWantsSlow)
	{
		Result |= FLAG_Custom_1;
	}
	return Result;
}

bool FLASavedMove::CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const
{
	const FLASavedMove* Other = static_cast<const FLASavedMove*>(NewMove.Get());
	if (bSavedWantsSprint != Other->bSavedWantsSprint || bSavedWantsSlow != Other->bSavedWantsSlow)
	{
		return false;
	}
	return Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
}

void FLASavedMove::SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData)
{
	Super::SetMoveFor(C, InDeltaTime, NewAccel, ClientData);
	if (const ULACharacterMovementComponent* Move = Cast<ULACharacterMovementComponent>(C->GetCharacterMovement()))
	{
		bSavedWantsSprint = Move->bWantsToSprint;
		bSavedWantsSlow = Move->bWantsToSlow;
	}
}

void FLASavedMove::PrepMoveFor(ACharacter* C)
{
	Super::PrepMoveFor(C);
	if (ULACharacterMovementComponent* Move = Cast<ULACharacterMovementComponent>(C->GetCharacterMovement()))
	{
		Move->bWantsToSprint = bSavedWantsSprint;
		Move->bWantsToSlow = bSavedWantsSlow;
	}
}

FSavedMovePtr FLANetworkPredictionData_Client::AllocateNewMove()
{
	return FSavedMovePtr(new FLASavedMove());
}

// ---------- ULACharacterMovementComponent ----------

ULACharacterMovementComponent::ULACharacterMovementComponent()
	: bWantsToSprint(false)
	, bWantsToSlow(false)
{
	MaxWalkSpeed = WalkSpeed;
	MaxAcceleration = 4096.f;
	BrakingDecelerationWalking = 4096.f;
	GroundFriction = 8.f;
	AirControl = 0.6f;
	JumpZVelocity = 560.f;
	GravityScale = 1.6f;
}

float ULACharacterMovementComponent::GetMaxSpeed() const
{
	switch (MovementMode)
	{
	case MOVE_Walking:
	case MOVE_NavWalking:
	case MOVE_Falling:
		return LAMove::ComputeMaxSpeed(WalkSpeed, SprintMultiplier, SlowMultiplier, bWantsToSprint, bWantsToSlow) * SpeedUpgradeMultiplier;
	default:
		return Super::GetMaxSpeed();
	}
}

FNetworkPredictionData_Client* ULACharacterMovementComponent::GetPredictionData_Client() const
{
	check(PawnOwner != nullptr);
	if (ClientPredictionData == nullptr)
	{
		ULACharacterMovementComponent* MutableThis = const_cast<ULACharacterMovementComponent*>(this);
		MutableThis->ClientPredictionData = new FLANetworkPredictionData_Client(*this);
		MutableThis->ClientPredictionData->MaxSmoothNetUpdateDist = 92.f;
		MutableThis->ClientPredictionData->NoSmoothNetUpdateDist = 140.f;
	}
	return ClientPredictionData;
}

void ULACharacterMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	// Vor Super lesen: Super kehrt ohne Charakter früh zurück
	bWantsToSprint = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
	bWantsToSlow = (Flags & FSavedMove_Character::FLAG_Custom_1) != 0;
	Super::UpdateFromCompressedFlags(Flags);
}

void ULACharacterMovementComponent::OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PreviousMovementMode, PreviousCustomMode);

	const bool bLeftGround = MovementMode == MOVE_Falling
		&& (PreviousMovementMode == MOVE_Walking || PreviousMovementMode == MOVE_NavWalking);
	if (bLeftGround)
	{
		TimeInAir = 0.f;
		bCoyoteAvailable = true;   // von der Kante gelaufen; ein echter Sprung nimmt es in DoJump wieder weg
	}
	else if (MovementMode == MOVE_Walking || MovementMode == MOVE_NavWalking)
	{
		TimeInAir = 0.f;
		bCoyoteAvailable = false;
	}
}

bool ULACharacterMovementComponent::DoJump(bool bReplayingMoves, float DeltaTime)
{
	bCoyoteAvailable = false;
	const bool bJumped = Super::DoJump(bReplayingMoves, DeltaTime);
	if (bJumped)
	{
		Velocity = LAMove::ClampHorizontalSpeed(Velocity, GetHopSpeedCap());
	}
	return bJumped;
}

void ULACharacterMovementComponent::PhysFalling(float DeltaTime, int32 Iterations)
{
	TimeInAir += DeltaTime;
	Super::PhysFalling(DeltaTime, Iterations);
}

bool ULACharacterMovementComponent::CanCoyoteJump() const
{
	return bCoyoteAvailable && IsFalling() && LAMove::IsWithinWindow(TimeInAir, CoyoteTime);
}
