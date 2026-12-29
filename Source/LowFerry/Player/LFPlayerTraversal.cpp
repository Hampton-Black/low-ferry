#include "Player/LFPlayerCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Fight/LFFightDirector.h"
#include "Fight/LFShowdown.h"
#include "Game/LFGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Player/LFPlayerController.h"
#include "Rules/LFDeckLayout.h"
#include "Rules/LFTuning.h"
#include "World/LFTown.h"

namespace LFPlayerTraversalPrivate
{
	bool ScreenTaken(const ALFPlayerCharacter& Pawn)
	{
		const ALFPlayerController* PC = Cast<ALFPlayerController>(Pawn.GetController());
		return PC && PC->IsScreenTaken();
	}

	FVector Forward(const ALFPlayerCharacter& Pawn)
	{
		return FRotator(0, Pawn.GetControlRotation().Yaw, 0).Vector();
	}
}

bool ALFPlayerCharacter::InGunfight() const
{
	const ALFGameMode* Game = GetWorld()->GetAuthGameMode<ALFGameMode>();
	return Game && Game->GetFightDirector() && Game->GetFightDirector()->IsFightOn();
}

void ALFPlayerCharacter::OnGait()
{
	if (!LFPlayerTraversalPrivate::ScreenTaken(*this)) bJog = !bJog;
}

void ALFPlayerCharacter::OnDuck()
{
	if (!GetCharacterMovement()->IsMovingOnGround() || LFPlayerTraversalPrivate::ScreenTaken(*this)) return;
	// Tapping C while tucked in opts out until the player leaves the stack.
	bLeaveCover = bSheltering && !bLeaveCover;
	bDuck = bSheltering ? false : !bDuck;
}

void ALFPlayerCharacter::UpdateStance(float Seconds)
{
	// The showdown wants the same body: down behind a crate when he stops, up when the gun comes up.
	const ALFShowdown* Duel = GetShowdown();
	const bool bFighting = InGunfight() || (Duel && Duel->IsDrawn());
	const bool bGround = GetCharacterMovement()->IsMovingOnGround();
	const bool bStopped = !bMoveKeyDown && GetVelocity().Size2D() <= LFTuning::StillMaxSpeed;
	const FVector Ahead = LFPlayerTraversalPrivate::Forward(*this);
	const FLFLoadFace Nearby = LFTraversal::FindLoad(GetFeetLocation(), Ahead);
	bSheltering = bFighting && bGround && bStopped && Nearby.CanShelter();
	if (!Nearby.CanShelter() || !bFighting) bLeaveCover = false;
	PeekHold = FMath::Max(0.f, PeekHold - Seconds);
	const bool bStill = InGunfight() && GetWorld()->GetAuthGameMode<ALFGameMode>()->GetFightDirector()->GetSim().Player().bStill;
	const bool bPeek = bStill || PeekHold > 0 || (Duel && Duel->IsGunUp());
	bLowering = bGround && (bDuck || (bSheltering && !bLeaveCover)) && !bPeek;
	if (bLowering) Crouch();
	else UnCrouch();

	// The movement component can refuse to stand under a ceiling. Keep the camera,
	// chest and performance together in that case. No camera roll or solver offset.
	const bool bTargetLow = bLowering || (IsCrouched() && !GetCharacterMovement()->bWantsToCrouch && !bPeek);
	const float Time = bTargetLow ? LFTuning::CrouchSeconds : (bPeek ? LFTuning::PeekSeconds : LFTuning::RiseSeconds);
	Low = FMath::Clamp(Low + (bTargetLow ? Seconds : -Seconds) / Time, 0.f, 1.f);
	const float Side = bSheltering ? FMath::Clamp(0.7f + float(Ahead.Cross(Nearby.Through).Z) * 0.7f, 0.3f, 1.f) : 0.44f;
	Cant = FMath::FInterpTo(Cant, bPeek ? Side : 0.f, Seconds, 10.f);

	// Crouch shortens the physics capsule in one update. Counter that step at both
	// cameras. The shoulder keeps sight over the lid throughout the rise to aim.
	const double Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const double Down = LFTuning::StandEyeDrop * FMath::SmoothStep(0.f, 1.f, Low);
	CameraBoom->TargetOffset = FVector(0, 0, GetDefault<ALFPlayerCharacter>()->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()
		- Half - (bFighting ? 0.0 : Down * 0.72));
	FirstPersonCamera->SetRelativeLocation(FVector(10.0, 0.0, LFDeck::PlayerEye - Half - Down));
}

void ALFPlayerCharacter::Traverse()
{
	if (LFPlayerTraversalPrivate::ScreenTaken(*this) || !GetCharacterMovement()->IsMovingOnGround()) return;
	if (InGunfight() && GetWorld()->GetAuthGameMode<ALFGameMode>()->GetFightDirector()->GetSim().Player().bStill) return;
	const FLFLoadFace Face = LFTraversal::FindLoad(GetFeetLocation(), LFPlayerTraversalPrivate::Forward(*this));
	bDuck = false;
	UnCrouch();
	GetCharacterMovement()->UnCrouch();
	if (IsCrouched()) return;
	if (Face.CanCross() && TryVault(Face)) return;
	Jump();
}

bool ALFPlayerCharacter::TryVault(const FLFLoadFace& Face)
{
	const ALFGameMode* Game = GetWorld()->GetAuthGameMode<ALFGameMode>();
	UStaticMeshComponent* Cargo = Game && Game->GetTown() ? Game->GetTown()->CargoAt(Face.Index) : nullptr;
	if (!Cargo || !HasTraversal()) return false;
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	const FVector Start = GetActorLocation();
	// The running take uses the right palm. Use the two-handed take with its left
	// plant when armed, so his right wrist can keep the revolver clear of the lid.
	const bool bRun = !InGunfight() && !GetShowdown() && GetVelocity().Dot(Face.Through) > LFTuning::JogStartSpeed;
	const FCollisionShape Hull = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
	FCollisionQueryParams Query(SCENE_QUERY_STAT(LowFerryVault), false, this);
	Query.AddIgnoredComponent(Cargo);
	FVector Last = Start;
	for (int32 Sample = 1; Sample <= 24; ++Sample)
	{
		const FVector Next = Start + Face.Offset(Sample / 24.f, bRun);
		if (GetWorld()->SweepTestByChannel(Last, Next, FQuat::Identity, ECC_Pawn, Hull, Query)) return false;
		Last = Next;
	}
	// Cross only to another clear piece of the deck. No vaulting through a wall,
	// over a rail, into a second stack or onto a man the fight is moving there.
	const FVector Floor = Last - FVector::UpVector * Capsule->GetScaledCapsuleHalfHeight();
	FHitResult Support;
	if (!LFDeck::FloorBounds().IsInside(FVector2D(Floor))
		|| !GetWorld()->LineTraceSingleByChannel(Support, Last, Floor - FVector::UpVector * 8, ECC_Pawn, Query)
		|| FMath::Abs(Support.ImpactPoint.Z - LFDeck::FloorZ) > 2) return false;
	if (InGunfight())
	{
		const FLFFightSim& Fight = Game->GetFightDirector()->GetSim();
		for (int32 I = 0; I < LFManCount; ++I)
		{
			if (FVector::Dist2D(Floor, Fight.Man(I).Feet) < 65) return false;
		}
	}

	Load = Face;
	Takeoff = Start;
	bRunningVault = bRun;
	VaultTime = 0;
	VaultBase = Cargo;
	Capsule->IgnoreComponentWhenMoving(Cargo, true);
	GetCharacterMovement()->StopMovementImmediately();
	ConsumeMovementInputVector();
	GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	return true;
}

FVector ALFPlayerCharacter::VaultPlant() const
{
	// Both takes put the supporting palm on the left of the line of travel.
	// The running take turns away, bringing his right arm across that line.
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Load.Through);
	const FLFShape& Box = LFDeck::StaticShapes()[Load.Index];
	const double LeftRoom = (Takeoff - Box.Center).Dot(Right) < 0 ? Load.Room : FMath::Max(Box.HalfSize.X, Box.HalfSize.Y);
	const double Across = FMath::Min(LeftRoom - 7., bRunningVault ? 38. : 26.);
	FVector Point = Takeoff + Load.Through * (Load.Gap + (bRunningVault ? 10. : 22.)) - Right * Across;
	Point.Z = Box.Center.Z + Box.HalfSize.Z;
	return Point;
}

void ALFPlayerCharacter::StepVault(float Seconds)
{
	if (LFPlayerTraversalPrivate::ScreenTaken(*this)) return;
	VaultTime = FMath::Min(1.f, VaultTime + Seconds / (bRunningVault ? LFTuning::RunningVaultSeconds : LFTuning::VaultSeconds));
	FHitResult Hit;
	SetActorLocation(Takeoff + Load.Offset(VaultTime, bRunningVault), true, &Hit);
	if (Hit.bBlockingHit || VaultTime >= 1.f) EndVault(!Hit.bBlockingHit);
}

void ALFPlayerCharacter::EndVault(bool bLanded)
{
	if (VaultBase.IsValid()) GetCapsuleComponent()->IgnoreComponentWhenMoving(VaultBase.Get(), false);
	VaultBase.Reset();
	GetCharacterMovement()->SetMovementMode(bLanded ? MOVE_Walking : MOVE_Falling);
}
