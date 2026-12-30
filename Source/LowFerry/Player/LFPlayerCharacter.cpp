#include "Player/LFPlayerCharacter.h"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/GameInstance.h"
#include "Fight/LFFightDirector.h"
#include "Game/LFGameMode.h"
#include "Game/LFSessionSubsystem.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Player/LFPlayerController.h"
#include "Player/LFHaldane.h"
#include "Misc/CommandLine.h"
#include "Rules/LFDeckLayout.h"
#include "Rules/LFTuning.h"
#include "Story/LFStory.h"
#include "World/LFShapeKit.h"
#include "World/LFTown.h"

namespace LFPlayerCharacterPrivate
{
	// The order the input actions are made in, so a second set-up (after a re-possess) finds them again.
	inline constexpr int32 ActMove = 0;
	inline constexpr int32 ActLook = 1;
	inline constexpr int32 ActCamera = 2;
	inline constexpr int32 ActInteract = 3;
	inline constexpr int32 ActStill = 4;
	inline constexpr int32 ActShift = 5;
	inline constexpr int32 ActFire = 6;
	inline constexpr int32 ActCall = 7;
	inline constexpr int32 ActGait = 8;
	inline constexpr int32 ActDuck = 9;
	inline constexpr int32 ActTraverse = 10;
	inline constexpr int32 ActCount = 11;

	/** How far ahead of the body a round leaves the gun, in cm. */
	inline constexpr double MuzzleReach = 30.0;

	/** How long the line about the holstered gun stays up, in real seconds. */
	inline constexpr float HolsteredBannerSeconds = 4.0f;

	/** The third-person camera: how far behind him, and how far to his right and above. */
	inline constexpr float BoomLength = 320.0f;
	inline constexpr double ShoulderOffset = 95.0;
	inline constexpr double BoomRise = 70.0;
	/**
	 * When a wall pushes the camera nearer to him than CameraCloseWithin (cm from the middle of
	 * his body) his figure would fill the view, so it is hidden. It comes back once the camera
	 * is beyond CameraClearBeyond. With nothing in the way the camera is about 340 away.
	 */
	inline constexpr double CameraCloseWithin = 205.0;
	inline constexpr double CameraClearBeyond = 240.0;

	/** True while speech, a card, the call or a fade has the screen: the keys then belong to it. */
	bool IsScreenTaken(const ALFPlayerCharacter& Player)
	{
		const ALFPlayerController* PlayerController = Cast<ALFPlayerController>(Player.GetController());
		return PlayerController && PlayerController->IsScreenTaken();
	}

	/** The gun works only on the deck. Anywhere else, reaching for it gets one plain line saying so. */
	void SayGunStaysHolstered(const ALFPlayerCharacter& Player)
	{
		ALFPlayerController* PlayerController = Cast<ALFPlayerController>(Player.GetController());
		const UWorld* World = Player.GetWorld();
		const ALFGameMode* GameMode = World ? World->GetAuthGameMode<ALFGameMode>() : nullptr;
		if (!PlayerController || !GameMode || PlayerController->IsScreenTaken())
		{
			return;
		}
		// The gun is still in his hand for a beat after the last man is dealt with.
		const ALFFightDirector* Director = GameMode->GetFightDirector();
		if (Director && Director->IsFightOn())
		{
			return;
		}
		// A line still on screen is not thrown away for this one: it may be the only pointer to what is next.
		if (PlayerController->IsBannerUp())
		{
			return;
		}
		if (GameMode->GetRecord().Phase != ELFPhase::Fight)
		{
			PlayerController->Announce(LFStory::ScreenLine(ELFScreenLine::GunHolstered), HolsteredBannerSeconds);
		}
	}

	/** The way he faces along the ground: the camera's yaw while he is controlled, his own otherwise. */
	FVector FlatForward(const ALFPlayerCharacter& Player)
	{
		const double Yaw = Player.GetController() ? Player.GetControlRotation().Yaw : Player.GetActorRotation().Yaw;
		return FRotator(0.0, Yaw, 0.0).Vector();
	}
}

ALFPlayerCharacter::ALFPlayerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	OverrideInputComponentClass = UEnhancedInputComponent::StaticClass();

	GetCapsuleComponent()->InitCapsuleSize(38.0f, 92.0f);

	// The body turns with the camera, so the gun always points where the player looks.
	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;
	GetCharacterMovement()->bOrientRotationToMovement = false;
	GetCharacterMovement()->MaxWalkSpeed = LFTuning::PlayerSpeed;
	GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;
	GetCharacterMovement()->SetCrouchedHalfHeight(LFTuning::CrouchHalfHeight);
	GetCharacterMovement()->MaxWalkSpeedCrouched = LFTuning::CrouchSpeed;
	GetCharacterMovement()->JumpZVelocity = LFTuning::JumpImpulse;
	GetCharacterMovement()->AirControl = LFTuning::JumpControl;
	GetCharacterMovement()->MaxStepHeight = 36;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.0f;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = LFPlayerCharacterPrivate::BoomLength;
	CameraBoom->SocketOffset = FVector(0.0, LFPlayerCharacterPrivate::ShoulderOffset, LFPlayerCharacterPrivate::BoomRise);
	CameraBoom->bUsePawnControlRotation = true;

	ThirdPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ThirdPersonCamera"));
	ThirdPersonCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	ThirdPersonCamera->bUsePawnControlRotation = false;

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(RootComponent);
	FirstPersonCamera->SetRelativeLocation(FVector(10.0, 0.0, 68.0));
	FirstPersonCamera->bUsePawnControlRotation = true;
	FirstPersonCamera->SetAutoActivate(false);
}

void ALFPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (!FParse::Param(FCommandLine::Get(), TEXT("LFGrey")))
	{
		Haldane = NewObject<ULFHaldane>(this);
		if (!Haldane->Build(*this))
		{
			UE_LOG(LogTemp, Warning, TEXT("Haldane asset set missing or incompatible. Using the grey figure."));
			Haldane = nullptr;
		}
	}
	if (!Haldane) BuildFigure();
	// The camera chosen with V on an earlier night carries over.
	const UGameInstance* GameInstance = GetGameInstance();
	if (const ULFSessionSubsystem* Session = GameInstance ? GameInstance->GetSubsystem<ULFSessionSubsystem>() : nullptr)
	{
		bFirstPerson = Session->PrefersFirstPerson();
		SelectAnimation(Session->bAnimationB);
		// Overlay the opening only. A deck or cast rehearsal must keep its own camera.
		bHeroPortrait = Haldane && Session->GetNight() == 1 && !bFirstPerson
			&& FParse::Param(FCommandLine::Get(), TEXT("LFPortrait"))
			&& !FParse::Param(FCommandLine::Get(), TEXT("LFDeck"))
			&& !FParse::Param(FCommandLine::Get(), TEXT("LFCast"));
		if (bHeroPortrait)
		{
			PortraitSettleFrames = LFTuning::HeroPortraitSettleFrames;
			PortraitFov = LFTuning::HeroPortraitStart;
			PrestreamTextures(LFTuning::FaceDetailSeconds, true);
		}
	}
	SetFirstPerson(bFirstPerson);
	// Holstered everywhere but the deck: the fight draws it.
	SetGunDrawn(false);
}

void ALFPlayerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(0.1f, GetWorld()->DeltaRealTimeSeconds);
	if (bHeroPortrait)
	{
		if (PortraitSettleFrames > 0) --PortraitSettleFrames;
		if (bMoveKeyDown || bFirstPerson || bDuck || bPressedJump || IsVaulting()) LeaveHeroPortrait();
	}
	if (bRehearsalView && (bMoveKeyDown || bDuck || bPressedJump || IsVaulting())) FrameSubject(nullptr);
	if (SubjectFov > 0) SubjectTime += Dt;
	if (IsVaulting()) StepVault(Dt);
	UpdateStance(Dt);
	if (Haldane) Haldane->Advance(GetWorld()->DeltaRealTimeSeconds);

	namespace Local = LFPlayerCharacterPrivate;

	// Fit the shoulder camera through the shop entrance. The normal collision test
	// still runs when Haldane backs up to the files or the closet door.
	const ALFGameMode* Game = GetWorld()->GetAuthGameMode<ALFGameMode>();
	UpdateBellLens(Dt, Game);
	const ALFTown* Room = Game ? Game->GetTown() : nullptr;
	double Inside = Room ? Room->GetOffice().InteriorWeight(GetActorLocation()) : 0.;
	if (Room && Room->GetPikeHouse().IsBuilt())
	{
		const FVector Offset = GetActorLocation() - FLFPikeHouse::Centre;
		const double Approach = FMath::Max(FMath::Abs(Offset.X)-350, FMath::Abs(Offset.Y)-300);
		Inside = FMath::Max(Inside, 1. - FMath::SmoothStep(-20., 115., Approach));
	}
	CameraBoom->TargetArmLength = FMath::Lerp(Local::BoomLength, LFTuning::OfficeCameraLength, float(Inside));
	CameraBoom->SocketOffset.Y = FMath::Lerp(Local::ShoulderOffset, double(LFTuning::OfficeCameraShoulder), Inside);

	// With a wall at his back the boom is cut short and his own coat would fill the view.
	// Two distances, so the figure does not flicker at the edge.
	bool bClose = false;
	if (!bFirstPerson)
	{
		const double Reach = FVector::Dist(ThirdPersonCamera->GetComponentLocation(), GetActorLocation());
		const double Limit = bCameraClose ? FMath::Lerp(Local::CameraClearBeyond, LFTuning::OfficeCameraClear, Inside)
			: FMath::Lerp(Local::CameraCloseWithin, LFTuning::OfficeCameraHide, Inside);
		bClose = Reach < Limit;
	}
	if (bClose != bCameraClose)
	{
		bCameraClose = bClose;
		ApplyFigureSeen();
	}
}

double ALFPlayerCharacter::GetShoulderOffset() const
{
	return CameraBoom->SocketOffset.Y;
}

void ALFPlayerCharacter::BuildFigure()
{
	if (FigureParts.Num() > 0)
	{
		return;
	}

	const FLinearColor Coat(0.16f, 0.13f, 0.11f);
	const FLinearColor Skin(0.62f, 0.46f, 0.36f);

	auto AddPart = [this](ELFShape Shape, const FVector& Center, const FVector& Size, const FLinearColor& Color) -> UStaticMeshComponent*
	{
		FLFShapeParams Params;
		Params.Shape = Shape;
		Params.Center = Center;
		Params.Size = Size;
		Params.Color = Color;
		Params.bCollide = false;
		Params.bRelative = true;
		return LFShapeKit::AddShape(this, Params, GetCapsuleComponent());
	};
	auto AddBodyPart = [this, &AddPart](ELFShape Shape, const FVector& Center, const FVector& Size, const FLinearColor& Color)
	{
		if (UStaticMeshComponent* Part = AddPart(Shape, Center, Size, Color))
		{
			FigureParts.Add(Part);
		}
	};

	AddBodyPart(ELFShape::Box, FVector(0.0, 0.0, -45.0), FVector(26.0, 40.0, 90.0), Coat);      // legs
	AddBodyPart(ELFShape::Box, FVector(0.0, 0.0, 28.0), FVector(30.0, 52.0, 60.0), Coat);       // coat
	AddBodyPart(ELFShape::Sphere, FVector(0.0, 0.0, 74.0), FVector(26.0, 26.0, 28.0), Skin);    // head
	AddBodyPart(ELFShape::Cylinder, FVector(0.0, 0.0, 88.0), FVector(58.0, 58.0, 4.0), Coat);   // hat brim
	AddBodyPart(ELFShape::Cylinder, FVector(0.0, 0.0, 96.0), FVector(28.0, 28.0, 16.0), Coat);  // hat crown

	// The revolver, held out at his right side. Kept apart from the body because it comes and goes.
	GunPart = AddPart(ELFShape::Box, FVector(34.0, 26.0, 30.0), FVector(34.0, 6.0, 9.0), FLinearColor(0.05f, 0.05f, 0.06f));
}

void ALFPlayerCharacter::SetFirstPerson(bool bInFirstPerson)
{
	bFirstPerson = bInFirstPerson;
	FirstPersonCamera->SetActive(bFirstPerson);
	ThirdPersonCamera->SetActive(!bFirstPerson);
	if (bFirstPerson)
	{
		bCameraClose = false;
	}
	ApplyFigureSeen();
}

void ALFPlayerCharacter::ApplyFigureSeen()
{
	const bool bHideFromSelf = bFirstPerson || bCameraClose || SubjectFov > 0;
	if (Haldane) Haldane->Show(!bHideFromSelf);
	for (UStaticMeshComponent* Part : FigureParts)
	{
		if (Part)
		{
			Part->SetOwnerNoSee(bHideFromSelf);
		}
	}
	// The gun sits at his hip, below the first-person view: it is hidden from his own eyes like the rest of him.
	if (GunPart)
	{
		GunPart->SetOwnerNoSee(bHideFromSelf);
	}
}

void ALFPlayerCharacter::GetAim(FVector& OutOrigin, FVector& OutDirection) const
{
	const UCameraComponent* Camera = bFirstPerson ? FirstPersonCamera.Get() : ThirdPersonCamera.Get();
	OutOrigin = Camera->GetComponentLocation();
	// Both cameras look along the control rotation. Reading it directly is never a frame behind the mouse.
	OutDirection = GetController() ? GetControlRotation().Vector() : Camera->GetForwardVector();
}

FVector ALFPlayerCharacter::GetFeetLocation() const
{
	return GetActorLocation() - FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

FVector ALFPlayerCharacter::GetChestLocation() const
{
	return GetFeetLocation() + FVector(0.0, 0.0, FMath::Lerp(LFDeck::PlayerChest, LFDeck::ChestCrouched, double(Low)));
}

FVector ALFPlayerCharacter::GetMuzzleLocation() const
{
	return GetFeetLocation()
		+ FVector(0.0, 0.0, LFDeck::PlayerEye)
		+ LFPlayerCharacterPrivate::FlatForward(*this) * LFPlayerCharacterPrivate::MuzzleReach;
}

FLFFightKeys ALFPlayerCharacter::ReadFightKeys()
{
	FLFFightKeys Out;
	Out.bMoving = bMoveKeyDown || IsVaulting() || GetCharacterMovement()->IsFalling()
		|| GetVelocity().Size2D() > LFTuning::StillMaxSpeed;

	// While something else has the screen the fight hears nothing, and a press made then is not saved up.
	if (!LFPlayerCharacterPrivate::IsScreenTaken(*this))
	{
		Out.bStillHeld = Keys.bStillHeld;
		Out.bBendHeld = bShiftHeld && !bRanWithShift;
		Out.bFirePressed = Keys.bFirePressed;
		Out.bCallPressed = Keys.bCallPressed;
	}

	Keys.bFirePressed = false;
	Keys.bCallPressed = false;
	return Out;
}

bool ALFPlayerCharacter::IsAnimationB() const { return Haldane && Haldane->IsTakeB(); }
bool ALFPlayerCharacter::HasTraversal() const { return Haldane && Haldane->HasTraversal(); }
bool ALFPlayerCharacter::CanCompareAnimations() const { return Haldane && Haldane->HasTakeB(); }
bool ALFPlayerCharacter::UsesQuickDrawClip() const { return Haldane && Haldane->HasDrawClip(); }

void ALFPlayerCharacter::SelectAnimation(bool bTakeB)
{
	if (Haldane) Haldane->SelectTake(bTakeB);
}

int32 ALFPlayerCharacter::FootContact() const { return Haldane ? Haldane->FootContact() : INDEX_NONE; }
bool ALFPlayerCharacter::IsHeroVisible() const { return Haldane && Haldane->IsSeen(); }
bool ALFPlayerCharacter::IsWeaponInHand() const { return Haldane && Haldane->InHand(); }
FVector ALFPlayerCharacter::HeroBone(FName Name) const { return Haldane ? Haldane->Bone(Name) : GetActorLocation(); }
FVector ALFPlayerCharacter::WeaponTip() const { return Haldane ? Haldane->Tip() : GetMuzzleLocation(); }

void ALFPlayerCharacter::PlayShot(const TArray<FVector>& Path, int32 Chamber)
{
	PeekHold = LFTuning::PeekHoldSeconds;
	Low = 0;
	if (Haldane) Haldane->Fire(Path, Chamber);
}

void ALFPlayerCharacter::PlayCall()
{
	if (Haldane) Haldane->Speak();
}

void ALFPlayerCharacter::PlayEmpty()
{
	if (Haldane) Haldane->Empty();
}

void ALFPlayerCharacter::SetGunPose(float Recoil, float Lower)
{
	if (GunPart)
	{
		// Rotate about the grip so the muzzle lifts as his wrist takes the kick.
		const FRotator Pivot(32.0 * Recoil - 45.0 * Lower, 0.0, 0.0);
		const FVector Grip(17.0 - 6.0 * Recoil, 26.0, 30.0 + 5.0 * Recoil - 8.0 * Lower);
		GunPart->SetRelativeLocationAndRotation(Grip + Pivot.Vector() * 17.0, Pivot);
	}
}

void ALFPlayerCharacter::SetGunDrawn(bool bDrawn)
{
	if (Haldane) Haldane->Draw(bDrawn);
	SetGunPose(0.0f, 0.0f);
	if (GunPart)
	{
		GunPart->SetVisibility(bDrawn);
	}
}

void ALFPlayerCharacter::FrameRehearsal(bool bWindow)
{
	PlaceAt(bWindow ? FVector(-722,-207,0) : FVector(-618,586,0), bWindow ? -90. : 90.);
	FrameSubject(nullptr);
	SubjectFrom = bWindow ? FVector(-752,-258,154) : FVector(-473,560,153);
	SubjectAt = bWindow ? FVector(-738,-552,133) : FVector(-575,816,136);
	SubjectFov = bWindow ? LFTuning::RehearsalWindowFov : LFTuning::RehearsalOfficeFov;
	bRehearsalView = true;
	ApplyFigureSeen();
	const auto* PC = Cast<APlayerController>(GetController());
	if (PC && PC->PlayerCameraManager) PC->PlayerCameraManager->SetGameCameraCutThisFrame();
}

void ALFPlayerCharacter::FrameSubject(const FLFInteractPoint* Point)
{
	bRehearsalLine = bRehearsalView && Point;
	bRehearsalView = false;
	const bool bWasFramed = SubjectFov > 0;
	SubjectFov = SubjectTime = 0;
	bWindowSeat = false;
	const ALFGameMode* Game = GetWorld()->GetAuthGameMode<ALFGameMode>();
	ALFTown* Room = Game ? Game->GetTown() : nullptr;
	const bool bOffice = Room && Room->GetOffice().IsBuilt();
	const bool bWell = Room && Room->GetWell().IsBuilt();
	const bool bCloset = bOffice && Point && Point->Kind == ELFInteractKind::Readable && Point->Id == int32(ELFReadable::ClosetDoor);
	const bool bHome = Room && Room->GetPikeHouse().IsBuilt();
	const bool bStreet = Room && Room->GetStreet().IsBuilt();
	if (bOffice || bWell || bHome || bStreet) Room->FrameInspection(Point);
	if (Point && Room && Room->GetFerry().IsBuilt())
	{
		const bool bBray = Point->Kind == ELFInteractKind::Townsperson && Point->Id == int32(ELFTownsperson::Bray);
		const bool bNat = Point->Kind == ELFInteractKind::Townsperson && Point->Id == int32(ELFTownsperson::Nat);
		const bool bTeague = Point->Kind == ELFInteractKind::Man && Point->Id == LFIndex(ELFMan::Teague);
		const bool bInes = bOffice && Point->Kind == ELFInteractKind::Townsperson && Point->Id == int32(ELFTownsperson::Ines);
		const bool bWick = bOffice && Point->Kind == ELFInteractKind::Man && Point->Id == LFIndex(ELFMan::Marrow);
		const bool bTobiah = bWell && Point->Kind == ELFInteractKind::Townsperson && Point->Id == int32(ELFTownsperson::Tobiah);
		const bool bJubal = bWell && Point->Kind == ELFInteractKind::Man && Point->Id == LFIndex(ELFMan::Reese);
		const bool bHester = bHome && Point->Kind == ELFInteractKind::Townsperson && Point->Id == int32(ELFTownsperson::Hester);
		const bool bOdell = bHome && Point->Kind == ELFInteractKind::Man && Point->Id == LFIndex(ELFMan::Pike);
		if (bHester || bOdell)
		{
			// Stay on the road side of the same open sash. Follow his weight into the seat.
			SubjectFrom = bHester ? FLFPikeHouse::Hester + FVector(23,179,150) : FLFPikeHouse::Odell + FVector(-34,185,159);
			SubjectAt = bHester ? FLFPikeHouse::Hester + FVector(-4,12,129) : FLFPikeHouse::Odell + FVector(3,22,144);
			SubjectFov = bHester ? 51 : 54;
			bWindowSeat = bOdell && Game->GetRecord().IsReturned(ELFMan::Pike);
		}
		else if (bHome && Point->Kind == ELFInteractKind::Readable && Point->Id == int32(ELFReadable::PikeLamp))
		{
			SubjectFrom = FLFPikeHouse::Lamp + FVector(28,111,43);
			SubjectAt = FLFPikeHouse::Lamp + FVector(1,0,20);
			SubjectFov = 57;
		}
		else if (bTobiah || bJubal)
		{
			const FVector Feet(Point->Location.X, Point->Location.Y, 0);
			SubjectFrom = Feet + (bTobiah ? FVector(44,-164,155) : FVector(60,-187,169));
			SubjectAt = Feet + (bTobiah ? FVector(-6,-8,131) : FVector(-11,-13,143));
			SubjectFov = bTobiah ? 49 : 54;
		}
		else if (bWell && Point->Kind == ELFInteractKind::Readable && Point->Id == int32(ELFReadable::Well))
		{
			// Follow the lock to the ground. Keep it above the narration panel on both visits.
			const bool bLoose = Game->GetRecord().FightOver();
			SubjectFrom = FLFWellSet::Centre + (bLoose ? FVector(137,-300,141) : FVector(82,-316,169));
			SubjectAt = FLFWellSet::Centre + (bLoose ? FVector(60,-133,13) : FVector(12,-83,57));
			SubjectFov = bLoose ? 53 : 62;
		}
		else if (bWell && Point->Kind == ELFInteractKind::Readable && Point->Id == int32(ELFReadable::WellBuckets))
		{
			SubjectFrom = FLFWellSet::Centre + FVector(-132,-192,131);
			SubjectAt = FLFWellSet::Centre + FVector(-192,-64,14);
			SubjectFov = 55;
		}
		else if (bInes || bWick)
		{
			const FVector Feet(Point->Location.X, Point->Location.Y, 0);
			SubjectFrom = Feet + FVector(bInes ? 27 : -35, -173, bInes ? 153 : 159);
			SubjectAt = Feet + FVector(0, -10, bInes ? 133 : 140);
			SubjectFov = 52;
		}
		else if (bCloset)
		{
			SubjectAt = Point->Location + FVector(0, 128, -2);
			SubjectFrom = Point->Location + FVector(4, -41, 25);
			SubjectFov = 54;
		}
		else if (bOffice && Point->Kind == ELFInteractKind::Readable && Point->Id == int32(ELFReadable::WireBoard))
		{
			// Leave room under the signature for the inspection caption.
			SubjectAt = Point->Location + FVector(0, 250, 21);
			SubjectFrom = SubjectAt + FVector(0, -161, 4);
			SubjectFov = 49;
		}
		else if (bStreet && Point->Kind == ELFInteractKind::Readable && Point->Id == int32(ELFReadable::PopulationSign))
		{
			SubjectAt = Point->Location + FVector(0,0,90);
			SubjectFrom = SubjectAt + FVector(-415,-57,-51);
			SubjectFov = 57;
		}
		else if (bStreet && Point->Kind == ELFInteractKind::Readable && Point->Id == int32(ELFReadable::TicketHutDoor))
		{
			SubjectFrom = Point->Location + FVector(-64,-172,16);
			SubjectAt = Point->Location + FVector(1,0,-25);
			SubjectFov = 54;
		}
		else if (bStreet && Point->Kind == ELFInteractKind::Readable && Point->Id == int32(ELFReadable::LaidTable))
		{
			// Keep the empty and occupied views on the same side of the sash.
			SubjectFrom = Point->Location + FVector(32,64,15);
			SubjectAt = Point->Location + FVector(0,-168,-35);
			SubjectFov = 65;
		}
		else if (Point->Kind == ELFInteractKind::Readable && ((bStreet && Point->Id == int32(ELFReadable::MachineTeague))
			|| (bOffice && Point->Id == int32(ELFReadable::MachineMarrow))
			|| (bWell && Point->Id == int32(ELFReadable::MachineReese))
			|| (bHome && Point->Id == int32(ELFReadable::MachinePike))))
		{
			SubjectAt = Point->Location + FVector(-4, 0, -50);
			SubjectFrom = SubjectAt + FVector(-103, 8, 8);
			SubjectFov = 61;
		}
		else if (bBray || bNat || bTeague)
		{
			const FVector Feet(Point->Location.X, Point->Location.Y, LFDeck::FloorZ);
			const FVector TowardGuest = (Point->StandFeet - Feet).GetSafeNormal2D();
			const FVector Side(-TowardGuest.Y, TowardGuest.X, 0);
			SubjectFrom = Feet + TowardGuest * (bNat ? 154 : 186) + Side * (bNat ? -18 : bTeague ? -32 : 25)
				+ FVector::UpVector * (bNat ? 124 : 156);
			SubjectAt = Feet + TowardGuest * 9 + FVector::UpVector * (bNat ? 95 : bTeague ? 141 : 135);
			SubjectFov = bNat ? 53 : 52;
		}
		else if (Point->Kind == ELFInteractKind::Readable && Point->Id == int32(ELFReadable::Logbook))
		{
			SubjectAt = Point->Location + FVector(-2, 0, -3);
			SubjectFrom = SubjectAt + FVector(-17, 0, 59);
			SubjectFov = 46;
		}
		if (bRehearsalLine && (bWick || bInes || bOdell || bHester))
		{
			SubjectAt.Z += LFTuning::RehearsalPortraitRise;
			// Give the brims room. Stay on the dark side of the frame so the
			// open supplies closet does not flare behind the caller's face.
			if (bOdell || bWick) SubjectAt.Z += LFTuning::RehearsalHatRoom;
			if (bWick)
			{
				SubjectFrom = FVector(Point->Location.X - 6, Point->Location.Y - 294, 160);
				SubjectFov = LFTuning::RehearsalWickFov;
			}
			else if (bOdell) SubjectFov = LFTuning::RehearsalOdellFov;
			else SubjectFov = bInes ? LFTuning::RehearsalClerkFov : LFTuning::RehearsalHesterFov;
		}
	}
	// Discard history across a cut, but keep it throughout the gentle push in.
	if (bWasFramed || SubjectFov > 0)
	{
		const APlayerController* PC = Cast<APlayerController>(GetController());
		if (PC && PC->PlayerCameraManager) PC->PlayerCameraManager->SetGameCameraCutThisFrame();
	}
	ApplyFigureSeen();
}

void ALFPlayerCharacter::UpdateBellLens(float Seconds, const ALFGameMode* Game)
{
	const auto* Fight = Game ? Game->GetFightDirector() : nullptr;
	if (!Fight || !Fight->IsFightOn() || Fight->GetSim().IsRestartPending() || !Fight->GetSim().Settings().bAssist)
	{
		BellHold = BellLens = 0;
		return;
	}
	const auto& Sim = Fight->GetSim();
	// No tracking or re-framing during a breath, even if he starts drawing as it begins.
	if (Sim.Player().bStill || Keys.bStillHeld)
	{
		BellHold = LFTuning::TrickTravelSeconds + LFTuning::BellRingExtraSeconds;
		return;
	}
	BellHold = FMath::Max(0.f, BellHold - Seconds);
	if (BellHold > 0) return;
	const auto& Man = Sim.Man(ELFMan::Pike);
	const bool bWaiting = Man.State == ELFManState::Hiding && Man.TimeLeft <= LFTuning::BellLeadSeconds;
	const bool bDrawing = Man.State == ELFManState::Telegraphing && Man.Intent == ELFManIntent::Shoot;
	const bool bOpen = (bWaiting || bDrawing) && Man.bArmed && Man.ShotsFromCover == 0
		&& Man.Cover == LFTuning::CoversPerLane - 1 && !Game->GetRecord().bLampOut && Game->GetRecord().LiveRounds() > 0
		&& FVector::DotProduct(GetControlRotation().Vector(), (LFDeck::PropCentre(ELFProp::Bell) - GetActorLocation()).GetSafeNormal()) > LFTuning::BellSightDot;
	BellLens = FMath::FInterpConstantTo(BellLens, bOpen ? 1.f : 0.f, Seconds, 1.f / LFTuning::BellEaseSeconds);
}

void ALFPlayerCharacter::LeaveHeroPortrait()
{
	bHeroPortrait = false;
	const auto* PC = Cast<APlayerController>(GetController());
	if (PC && PC->PlayerCameraManager) PC->PlayerCameraManager->SetGameCameraCutThisFrame();
}

void ALFPlayerCharacter::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	Super::CalcCamera(DeltaTime, OutResult);
	if (bHeroPortrait)
	{
		// Anchor the camera to the ground so head movement does not shake the street.
		const FVector At = GetFeetLocation() + GetActorForwardVector() * LFTuning::HeroPortraitForward
			+ FVector::UpVector * LFTuning::HeroPortraitHeight;
		const FVector Radial = FRotator(0., PortraitYaw, 0.).RotateVector(GetActorForwardVector());
		OutResult.Location = At + Radial * LFTuning::HeroPortraitReach - FVector::UpVector * LFTuning::HeroPortraitDrop;
		OutResult.Rotation = (At - OutResult.Location).Rotation();
		OutResult.FOV = PortraitFov;
		return;
	}
	// Only the projection changes. GetAim, the control rotation and the gun never move with it.
	OutResult.FOV += LFTuning::BellExtraFov * FMath::SmoothStep(0.f, 1.f, BellLens);
	if (SubjectFov > 0)
	{
		const float Push = FMath::SmoothStep(0.f, 2.6f, SubjectTime) * .04f;
		FVector From = SubjectFrom, At = SubjectAt;
		if (bWindowSeat)
		{
			const ALFGameMode* Game = GetWorld()->GetAuthGameMode<ALFGameMode>();
			if (Game && Game->GetTown())
			{
				const float Sit = Game->GetTown()->GetPikeHouse().Motion().Sit;
				From.Z -= 42 * Sit;
				At -= FVector(0,30,40) * Sit;
			}
		}
		OutResult.Location = FMath::Lerp(From, At, Push);
		OutResult.Rotation = (At - From).Rotation();
		OutResult.FOV = SubjectFov;
	}
}

void ALFPlayerCharacter::PlaceAt(const FVector& Feet, double YawDegrees)
{
	if (IsVaulting()) EndVault(false);
	StopJumping();
	bDuck = bSheltering = bLowering = bLeaveCover = false;
	PeekHold = Cant = Low = 0;
	UnCrouch();
	GetCharacterMovement()->UnCrouch();
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	CameraBoom->TargetOffset = FVector::ZeroVector;
	FirstPersonCamera->SetRelativeLocation(FVector(10.0, 0.0, 68.0));
	const FRotator Facing(0.0, YawDegrees, 0.0);
	const FVector Centre = Feet + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	SetActorLocationAndRotation(Centre, Facing, false, nullptr, ETeleportType::TeleportPhysics);

	GetCharacterMovement()->StopMovementImmediately();
	ConsumeMovementInputVector();

	if (AController* MyController = GetController())
	{
		MyController->SetControlRotation(Facing);
	}
	if (Haldane) Haldane->Restart();
}

UInputAction* ALFPlayerCharacter::MakeAction(const TCHAR* Name, bool bAxis2D, bool bAxisBool)
{
	UInputAction* Action = NewObject<UInputAction>(this, Name);
	if (bAxis2D)
	{
		Action->ValueType = EInputActionValueType::Axis2D;
	}
	else
	{
		Action->ValueType = bAxisBool ? EInputActionValueType::Boolean : EInputActionValueType::Axis1D;
	}
	Actions.Add(Action);
	return Action;
}

void ALFPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	// A scripted run drives the game itself. Whoever is at the keyboard must not be able to nudge it.
	// A run that presses real keys (-AutoPlayRealInput) gets every binding a person has.
	if (!ALFPlayerController::IsRealInputLive())
	{
		return;
	}

	namespace Local = LFPlayerCharacterPrivate;

	if (!MappingContext)
	{
		Actions.Reset();
		MakeAction(TEXT("IA_Move"), true);
		MakeAction(TEXT("IA_Look"), true);
		MakeAction(TEXT("IA_Camera"), false);
		MakeAction(TEXT("IA_Interact"), false);
		MakeAction(TEXT("IA_Still"), false);
		MakeAction(TEXT("IA_Shift"), false);
		MakeAction(TEXT("IA_Fire"), false);
		MakeAction(TEXT("IA_Call"), false);
		MakeAction(TEXT("IA_Gait"), false);
		MakeAction(TEXT("IA_Duck"), false);
		MakeAction(TEXT("IA_Traverse"), false);

		MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_LowFerry"));
		UInputAction* Move = Actions[Local::ActMove];
		UInputAction* Look = Actions[Local::ActLook];

		// MapKey returns a reference into an array: use it at once, never keep it across another MapKey.
		MappingContext->MapKey(Move, EKeys::D);
		MappingContext->MapKey(Move, EKeys::A).Modifiers.Add(NewObject<UInputModifierNegate>(MappingContext));
		MappingContext->MapKey(Move, EKeys::W).Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(MappingContext));
		{
			FEnhancedActionKeyMapping& Back = MappingContext->MapKey(Move, EKeys::S);
			Back.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(MappingContext));
			Back.Modifiers.Add(NewObject<UInputModifierNegate>(MappingContext));
		}
		{
			// The legacy pitch scale is negative, so mouse-up has to be flipped to look up.
			UInputModifierNegate* FlipY = NewObject<UInputModifierNegate>(MappingContext);
			FlipY->bX = false;
			FlipY->bY = true;
			FlipY->bZ = false;
			MappingContext->MapKey(Look, EKeys::Mouse2D).Modifiers.Add(FlipY);
		}
		MappingContext->MapKey(Actions[Local::ActCamera], EKeys::V);
		MappingContext->MapKey(Actions[Local::ActInteract], EKeys::E);
		MappingContext->MapKey(Actions[Local::ActStill], EKeys::RightMouseButton);
		// A trackpad cannot hold one button and click the other, so stillness has a key as well.
		MappingContext->MapKey(Actions[Local::ActStill], EKeys::Q);
		MappingContext->MapKey(Actions[Local::ActShift], EKeys::LeftShift);
		MappingContext->MapKey(Actions[Local::ActShift], EKeys::RightShift);
		// Space fires too, in the fight: the controller owns that key (it also moves speech on) and calls PressFire.
		MappingContext->MapKey(Actions[Local::ActFire], EKeys::LeftMouseButton);
		MappingContext->MapKey(Actions[Local::ActCall], EKeys::F);
		MappingContext->MapKey(Actions[Local::ActGait], EKeys::LeftControl);
		MappingContext->MapKey(Actions[Local::ActGait], EKeys::RightControl);
		MappingContext->MapKey(Actions[Local::ActDuck], EKeys::C);
		MappingContext->MapKey(Actions[Local::ActTraverse], EKeys::X);
	}

	if (const APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		if (const ULocalPlayer* LocalPlayer = PlayerController->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer))
			{
				Subsystem->AddMappingContext(MappingContext, 0);
			}
		}
	}

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!ensureMsgf(Input, TEXT("Enhanced Input is not active: check Config/DefaultInput.ini")))
	{
		return;
	}
	if (!ensure(Actions.Num() == Local::ActCount))
	{
		return;
	}

	const UInputAction* Move = Actions[Local::ActMove];
	const UInputAction* Still = Actions[Local::ActStill];
	const UInputAction* Shift = Actions[Local::ActShift];

	Input->BindAction(Move, ETriggerEvent::Triggered, this, &ALFPlayerCharacter::OnMove);
	Input->BindAction(Move, ETriggerEvent::Completed, this, &ALFPlayerCharacter::OnMoveStopped);
	Input->BindAction(Move, ETriggerEvent::Canceled, this, &ALFPlayerCharacter::OnMoveStopped);
	Input->BindAction(Actions[Local::ActLook], ETriggerEvent::Triggered, this, &ALFPlayerCharacter::OnLook);
	Input->BindAction(Actions[Local::ActCamera], ETriggerEvent::Started, this, &ALFPlayerCharacter::OnToggleCamera);
	Input->BindAction(Actions[Local::ActInteract], ETriggerEvent::Started, this, &ALFPlayerCharacter::OnInteract);

	// Held keys: the value is true when the key goes down and false when it comes up.
	Input->BindAction(Still, ETriggerEvent::Started, this, &ALFPlayerCharacter::OnStill);
	Input->BindAction(Still, ETriggerEvent::Completed, this, &ALFPlayerCharacter::OnStill);
	Input->BindAction(Still, ETriggerEvent::Canceled, this, &ALFPlayerCharacter::OnStill);
	Input->BindAction(Shift, ETriggerEvent::Started, this, &ALFPlayerCharacter::OnShift);
	Input->BindAction(Shift, ETriggerEvent::Completed, this, &ALFPlayerCharacter::OnShift);
	Input->BindAction(Shift, ETriggerEvent::Canceled, this, &ALFPlayerCharacter::OnShift);

	Input->BindAction(Actions[Local::ActFire], ETriggerEvent::Started, this, &ALFPlayerCharacter::OnFire);
	Input->BindAction(Actions[Local::ActCall], ETriggerEvent::Started, this, &ALFPlayerCharacter::OnCall);
	Input->BindAction(Actions[Local::ActGait], ETriggerEvent::Started, this, &ALFPlayerCharacter::OnGait);
	Input->BindAction(Actions[Local::ActDuck], ETriggerEvent::Started, this, &ALFPlayerCharacter::OnDuck);
	Input->BindAction(Actions[Local::ActTraverse], ETriggerEvent::Started, this, &ALFPlayerCharacter::Traverse);
}

void ALFPlayerCharacter::OnMove(const FInputActionValue& Value)
{
	bMoveKeyDown = true;
	if (LFPlayerCharacterPrivate::IsScreenTaken(*this))
	{
		return;
	}

	// A sprint that ends in Stillness must not silently select a lethal bend.
	if (bShiftHeld) bRanWithShift = true;
	if (IsVaulting()) return;
	if (bShiftHeld) bDuck = false;
	const float Speed = bShiftHeld ? LFTuning::PlayerSpeed : (bJog ? LFTuning::JogSpeed : LFTuning::WalkSpeed);
	const FVector2D Axis = Value.Get<FVector2D>().GetSafeNormal() * (IsCrouched() ? 1.0f : Speed / LFTuning::PlayerSpeed);
	const FRotator Yaw(0.0, GetControlRotation().Yaw, 0.0);
	AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), Axis.X);
	AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::X), Axis.Y);
}

void ALFPlayerCharacter::OnMoveStopped(const FInputActionValue& Value)
{
	bMoveKeyDown = false;
}

void ALFPlayerCharacter::OnLook(const FInputActionValue& Value)
{
	if (LFPlayerCharacterPrivate::IsScreenTaken(*this))
	{
		return;
	}

	if (bRehearsalView) return;
	const FVector2D Axis = Value.Get<FVector2D>();
	if (bHeroPortrait)
	{
		if (PortraitSettleFrames > 0) return;
		PortraitYaw = FMath::Clamp(PortraitYaw + Axis.X * LFTuning::HeroPortraitTurn,
			-LFTuning::HeroPortraitYaw, LFTuning::HeroPortraitYaw);
		PortraitFov = FMath::Clamp(float(PortraitFov + Axis.Y * LFTuning::HeroPortraitZoom),
			LFTuning::HeroPortraitTight, LFTuning::HeroPortraitWide);
		return;
	}
	AddControllerYawInput(Axis.X * LookSensitivity);
	AddControllerPitchInput(Axis.Y * LookSensitivity);
}

void ALFPlayerCharacter::OnToggleCamera()
{
	if (bRehearsalView) FrameSubject(nullptr);
	SetFirstPerson(!bFirstPerson);

	// Remembered for the nights after this one. Only this key writes it: a script that
	// switches the camera for its own fight does not change what the player chose.
	const UGameInstance* GameInstance = GetGameInstance();
	if (ULFSessionSubsystem* Session = GameInstance ? GameInstance->GetSubsystem<ULFSessionSubsystem>() : nullptr)
	{
		Session->SetPrefersFirstPerson(bFirstPerson);
	}
}

void ALFPlayerCharacter::OnInteract()
{
	if (bRehearsalView && !LFPlayerCharacterPrivate::IsScreenTaken(*this))
	{
		auto* Game = GetWorld()->GetAuthGameMode<ALFGameMode>();
		if (!Game || !Game->SpeakAtRehearsal()) FrameSubject(nullptr);
		return;
	}
	if (bHeroPortrait && !LFPlayerCharacterPrivate::IsScreenTaken(*this))
	{
		LeaveHeroPortrait();
		return;
	}
	if (IsVaulting()) return;
	if (ALFPlayerController* PlayerController = Cast<ALFPlayerController>(GetController()))
	{
		PlayerController->PressInteract();
	}
}

void ALFPlayerCharacter::OnStill(const FInputActionValue& Value)
{
	Keys.bStillHeld = Value.Get<bool>();
	if (Keys.bStillHeld)
	{
		LFPlayerCharacterPrivate::SayGunStaysHolstered(*this);
	}
}

void ALFPlayerCharacter::OnShift(const FInputActionValue& Value)
{
	bShiftHeld = Value.Get<bool>();
	bRanWithShift = bShiftHeld && bMoveKeyDown;
}

void ALFPlayerCharacter::PressFire()
{
	if (!LFPlayerCharacterPrivate::IsScreenTaken(*this))
	{
		Keys.bFirePressed = true;
	}
}

void ALFPlayerCharacter::OnFire()
{
	if (!LFPlayerCharacterPrivate::IsScreenTaken(*this))
	{
		PressFire();
		LFPlayerCharacterPrivate::SayGunStaysHolstered(*this);
	}
}

void ALFPlayerCharacter::OnCall()
{
	if (!LFPlayerCharacterPrivate::IsScreenTaken(*this))
	{
		Keys.bCallPressed = true;
	}
}
