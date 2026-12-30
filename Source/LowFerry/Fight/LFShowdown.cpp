#include "Fight/LFShowdown.h"

#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/LineBatchComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Fight/LFKaAnchorComponent.h"
#include "Fight/LFKaRound.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/LFGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "LowFerry.h"
#include "Player/LFPlayerCharacter.h"
#include "Player/LFPlayerController.h"
#include "Rules/LFDeckLayout.h"
#include "Rules/LFFightSim.h"
#include "Rules/LFNightRecord.h"
#include "Story/LFStory.h"
#include "UI/LFHudModel.h"
#include "UI/SLFShowdownHud.h"
#include "World/LFShapeKit.h"
#include "World/LFTown.h"

namespace LFShowdownPrivate
{
	namespace T = LFShowdownTuning;

	const FLinearColor Orange(2.4f, 0.95f, 0.22f);
	const FLinearColor PaleGold(2.2f, 1.45f, 0.85f);
	const FLinearColor Rose(2.0f, 0.95f, 0.65f);
	const FLinearColor Crimson(1.7f, 0.05f, 0.10f);

	/** Where the player waits for the draw, clear of the crate behind him so it never cuts the camera short, and the four men facing him. */
	FVector StandoffFeet() { return FVector(4830.0, 0.0, LFDeck::FloorZ); }
	FVector ManStandoffFeet(int32 Index)
	{
		const double X[LFManCount] = { 3800.0, 3850.0, 3810.0, 3860.0 };
		const double Y[LFManCount] = { -160.0, -385.0, 165.0, 385.0 };
		return FVector(X[Index], Y[Index], LFDeck::FloorZ);
	}

	/** The longest step the world is given in one frame. */
	constexpr float MostWorldStep = 0.05f;
	constexpr float MostRealStep = 0.1f;
	constexpr double ScrapReach = 8000.0;
	constexpr double BehindGlassSlack = 12.0;

	float Toward(float From, bool bOn, float Real, float Seconds)
	{
		return FMath::FInterpConstantTo(From, bOn ? 1.0f : 0.0f, Real, 1.0f / Seconds);
	}

	float Smooth(float Alpha) { return FMath::SmoothStep(0.0f, 1.0f, Alpha); }
}

ALFShowdown::ALFShowdown()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ALFGameMode* ALFShowdown::Mode() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetAuthGameMode<ALFGameMode>() : nullptr;
}

ALFPlayerCharacter* ALFShowdown::Player() const { return Mode() ? Mode()->GetLFPlayer() : nullptr; }
ALFPlayerController* ALFShowdown::Controller() const { return Mode() ? Mode()->GetLFController() : nullptr; }

// =========================================================================================
// Setting up
// =========================================================================================

void ALFShowdown::Begin()
{
	if (bBegun || !Player() || !Controller()) return;
	bBegun = true;
	Random.GenerateNewSeed();

	Deck.Shapes = LFDeck::StaticShapes();
	LampShape = LFDeck::FindProp(ELFProp::Lamp);

	for (int32 I = 0; I < LFManCount; ++I) Men[I].Build(this, I);
	BuildAnchors();
	BuildLook();
	AddScreen();
	if (ALFPlayerController::IsRealInputLive()) BindKeys();
	Restart();
}

void ALFShowdown::BuildAnchors()
{
	auto Prepare = [this](ELFMan Man, TArray<ELFProp> Hops, bool bRattlesAll, const TCHAR* Way)
	{
		ULFKaAnchorComponent* Anchor = NewObject<ULFKaAnchorComponent>(this);
		Anchor->SetupAttachment(RootComponent);
		Anchor->RegisterComponent();
		AddInstanceComponent(Anchor);
		Anchor->Man = LFIndex(Man);
		Anchor->Hops = MoveTemp(Hops);
		Anchor->bRattlesAll = bRattlesAll;
		Anchor->Label = FString::Printf(TEXT("%s, %s's gun   ·   1 Ka round"), Way, LFStory::ManFirstName(Man));
		for (const FLFShape& Shape : LFDeck::StaticShapes())
		{
			if (Shape.Prop != Anchor->Hops[0]) continue;
			if (Shape.bSphere)
			{
				Anchor->Faces.Add(Shape.Center);
				break;
			}
			// The middle of a stern fitting is often behind a crate. Try along its top edge.
			for (const double Along : { 0.0, 0.45, -0.45, 0.8, -0.8 })
			{
				Anchor->Faces.Add(Shape.Center + FVector(0.0, Along * Shape.HalfSize.Y, 0.7 * Shape.HalfSize.Z));
			}
			break;
		}
		Anchors.Add(Anchor);
	};
	Prepare(ELFMan::Pike, { ELFProp::Bell, ELFProp::Lamp }, false, TEXT("Bell, lamp"));
	Prepare(ELFMan::Teague, { ELFProp::Winch }, true, TEXT("Winch"));
	Prepare(ELFMan::Reese, { ELFProp::AnchorChain }, false, TEXT("Anchor chain"));
}

void ALFShowdown::BuildLook()
{
	namespace T = LFShowdownTuning;
	Look = NewObject<UPostProcessComponent>(this);
	Look->SetupAttachment(RootComponent);
	Look->bUnbound = true;
	Look->Priority = 20.0f;
	Look->BlendWeight = 0.0f;
	FPostProcessSettings& Grade = Look->Settings;
	// The design document's three numbers and nothing else: the whole picture loses most of its colour.
	// The glints are painted on the screen after this, so they stay rose-gold.
	Grade.bOverride_ColorSaturation = true;
	Grade.ColorSaturation = FVector4(1.0, 1.0, 1.0, T::FocusSaturation);
	Grade.bOverride_VignetteIntensity = true;
	Grade.VignetteIntensity = T::FocusVignette;
	Grade.bOverride_SceneFringeIntensity = true;
	Grade.SceneFringeIntensity = T::FocusFringe;
	AddInstanceComponent(Look);
	Look->RegisterComponent();

	FlashLight = LFShapeKit::AddPointLight(this, FVector::ZeroVector, 2600.0f, 900.0f, FLinearColor(1.0f, 0.6f, 0.25f));
	if (FlashLight)
	{
		FlashLight->SetCastShadows(false);
		FlashLight->SetVisibility(false);
	}
}

void ALFShowdown::AddScreen()
{
	View = MakeShared<FLFShowdownView>();
	Controller()->Hud().bShowdown = true;
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!Viewport || !FSlateApplication::IsInitialized()) return;
	SAssignNew(Screen, SLFShowdownHud).View(View).Visibility(EVisibility::HitTestInvisible);
	// Under the game's own screen, so banners, cards and fades still cover it.
	Viewport->AddViewportWidgetContent(Screen.ToSharedRef(), 5);
}

void ALFShowdown::BindKeys()
{
	ALFPlayerController* PC = Controller();
	const ULocalPlayer* Local = PC->GetLocalPlayer();
	UEnhancedInputLocalPlayerSubsystem* Subsystem = Local ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Local) : nullptr;
	if (!Subsystem) return;

	UEnhancedInputComponent* Input = NewObject<UEnhancedInputComponent>(this, TEXT("ShowdownInput"));
	Input->RegisterComponent();
	InputComponent = Input;
	Keys = NewObject<UInputMappingContext>(this, TEXT("IMC_Showdown"));

	// These sit above the character's own keys and swallow them, so the old fight's meaning of
	// a key never fires alongside this one.
	auto Make = [this](const TCHAR* Name, std::initializer_list<FKey> On) -> UInputAction*
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = EInputActionValueType::Boolean;
		Action->bConsumeInput = true;
		for (const FKey& Key : On) Keys->MapKey(Action, Key);
		Actions.Add(Action);
		return Action;
	};
	// Held keys: the value is true when the key goes down and false when it comes up.
	auto Hold = [this, Input](UInputAction* Action, void (ALFShowdown::*Do)(const FInputActionValue&))
	{
		Input->BindAction(Action, ETriggerEvent::Started, this, Do);
		Input->BindAction(Action, ETriggerEvent::Completed, this, Do);
		Input->BindAction(Action, ETriggerEvent::Canceled, this, Do);
	};
	auto Press = [this, Input](UInputAction* Action, void (ALFShowdown::*Do)())
	{
		Input->BindAction(Action, ETriggerEvent::Started, this, Do);
	};

	Hold(Make(TEXT("IA_ScrapAim"), { EKeys::RightMouseButton, EKeys::Gamepad_LeftTrigger }), &ALFShowdown::OnAim);
	Hold(Make(TEXT("IA_KaFocus"), { EKeys::Q, EKeys::Gamepad_LeftShoulder }), &ALFShowdown::OnFocus);
	Hold(Make(TEXT("IA_InspectKa"), { EKeys::Tab, EKeys::I, EKeys::Gamepad_DPad_Up }), &ALFShowdown::OnInspect);
	Press(Make(TEXT("IA_ShowdownFire"), { EKeys::LeftMouseButton, EKeys::Gamepad_RightTrigger }), &ALFShowdown::PressFire);
	Press(Make(TEXT("IA_Reload"), { EKeys::R, EKeys::Gamepad_FaceButton_Left }), &ALFShowdown::PressReload);
	Press(Make(TEXT("IA_SpeakTrue"), { EKeys::E, EKeys::Gamepad_FaceButton_Top }), &ALFShowdown::PressSpeak);
	Press(Make(TEXT("IA_Sidestep"), { EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Right }), &ALFShowdown::PressSidestep);
	Press(Make(TEXT("IA_Again"), { EKeys::T }), &ALFShowdown::PressAgain);
	Press(Make(TEXT("IA_Legend"), { EKeys::H }), &ALFShowdown::PressLegend);

	EnableInput(PC);
	Subsystem->AddMappingContext(Keys, 5);
}

void ALFShowdown::Restart()
{
	ALFGameMode* Game = Mode();
	ALFPlayerCharacter* Hero = Player();
	if (!Game || !Hero) return;

	if (Round) Round->Destroy();
	Round = nullptr;
	for (UStaticMeshComponent* Each : Litter) if (Each) Each->DestroyComponent();
	Litter.Reset();
	Hazes.Reset();
	Tracers.Reset();

	FLFNightRecord& Record = Game->GetRecord();
	Record.bLampOut = Record.bWinchTripped = false;
	Game->RefreshWorld();

	for (int32 I = 0; I < LFManCount; ++I) Men[I].Reset(LFShowdownPrivate::ManStandoffFeet(I));
	for (ULFKaAnchorComponent* Anchor : Anchors) Anchor->bUsed = false;
	Scrap = FLFScrapGun();
	Ka = FLFKaGun();
	Breath = FLFFocusBreath();
	Lock = Fired = FLFKaCandidate();

	bDrawn = bOver = bFlying = bFollow = bFalling = false;
	Focus = AimEase = FollowEase = SpeakEase = Hitstop = SpeakLeft = HoldLeft = 0.0f;
	QuickFlash = HitFlash = Kick = StepLeft = StepRest = 0.0f;
	StandoffEase = 1.0f;
	SinceScrap = SinceReload = 10.0f;
	HitsLeft = LFShowdownTuning::PlayerHits;
	SinceHurt = 100.0f;
	MenKilled = MenErased = MenSpared = 0;
	UGameplayStatics::SetGlobalTimeDilation(this, 1.0f);
	Hero->CustomTimeDilation = 1.0f;

	SwitchTo(ELFIron::Scrap);
	Hero->SetGunDrawn(false);
	Hero->SetJog(true);
	Hero->PlaceAt(LFShowdownPrivate::StandoffFeet(), LFDeck::PlayerStartYaw());
	Controller()->Announce(FString(), 0.0f);
	Controller()->SetHint(TEXT("Four men, five rounds that matter. Left mouse to draw, or Q to draw into Ka-Focus."));
	TickMen(0.0f, 0.0f);
}

void ALFShowdown::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UGameplayStatics::SetGlobalTimeDilation(this, 1.0f);
	if (Screen.IsValid())
	{
		if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
		{
			Viewport->RemoveViewportWidgetContent(Screen.ToSharedRef());
		}
		Screen.Reset();
	}
	for (FLFGunman& Man : Men) Man = FLFGunman();
	Super::EndPlay(EndPlayReason);
}

// =========================================================================================
// The frame
// =========================================================================================

void ALFShowdown::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	namespace Local = LFShowdownPrivate;
	if (!bBegun || !Player() || !Controller()) return;

	const bool bPaused = Controller()->IsCardOpen();
	const float Real = bPaused ? 0.0f : FMath::Clamp(GetWorld()->DeltaRealTimeSeconds, 0.0f, Local::MostRealStep);
	const float World = bPaused ? 0.0f : FMath::Clamp(DeltaSeconds, 0.0f, Local::MostWorldStep);

	if (!bPaused)
	{
		TickFocus(Real);
		TickPlayer(Real);
		TickLock();
		TickMen(World, Real);
		TickEffects(Real);
	}
	TickDilation(Real, bPaused);
	TickScreen(Real);
}

void ALFShowdown::TickFocus(float Real)
{
	namespace T = LFShowdownTuning;
	namespace Local = LFShowdownPrivate;

	if (bFlying && Round)
	{
		// Points are gathered first: what they set off may end the flight.
		TArray<int32> Passed;
		Round->Step(Real, [&Passed](int32 Index) { Passed.Add(Index); });
		for (const int32 Index : Passed) LandKa(Index);
		if (bFollow) Round->Follow(Real, FollowEye, FollowLook);
		if (Round->GetRoute().HasArrived())
		{
			HoldLeft -= Real;
			if (HoldLeft <= 0.0f) EndFlight();
		}
	}

	const bool bWas = Breath.bIn;
	const bool bIn = Breath.Tick(Real, bFocusHeld && bDrawn && !bFalling && SpeakLeft <= 0.0f, bFlying);
	if (bIn != bWas)
	{
		SwitchTo(bIn ? ELFIron::Ka : ELFIron::Scrap);
		if (bIn)
		{
			// The chamber turning over: a small bell.
			Cue(TEXT("Breath"), 0.40f);
			Cue(TEXT("Bell"), 0.16f, 1.9f);
			Cue(TEXT("Hammer"), 0.34f, 0.8f);
		}
	}
	Focus = Local::Toward(Focus, bIn, Real, T::FocusBlend);
	if (Look) Look->BlendWeight = Local::Smooth(Focus);
	FollowEase = Local::Toward(FollowEase, bFollow, Real, T::BulletCamBlend);
	AimEase = Local::Toward(AimEase, bDrawn && bAimHeld && !bIn && !Scrap.IsReloading(), Real, T::CameraBlend);
	StandoffEase = Local::Toward(StandoffEase, !bDrawn, Real, 0.22f);
	SpeakEase = Local::Toward(SpeakEase, SpeakLeft > 0.0f, Real, T::CameraBlend);
}

void ALFShowdown::TickPlayer(float Real)
{
	namespace T = LFShowdownTuning;
	ALFPlayerCharacter* Hero = Player();
	Hitstop = FMath::Max(0.0f, Hitstop - Real);
	SpeakLeft = FMath::Max(0.0f, SpeakLeft - Real);
	SinceScrap += Real;
	SinceReload += Real;
	SinceHurt += Real;
	StepRest = FMath::Max(0.0f, StepRest - Real);
	Kick = FMath::Max(0.0f, Kick - Real * 5.5f);

	// The reload waits while the other gun is out.
	if (!IsFocused() && Scrap.Tick(Real))
	{
		SinceReload = 0.0f;
		Cue(TEXT("Hammer"), 0.55f, 1.15f);
	}

	UCharacterMovementComponent* Legs = Hero->GetCharacterMovement();
	if (!bDrawn)
	{
		// Rooted until somebody draws.
		Legs->StopMovementImmediately();
		Hero->ConsumeMovementInputVector();
	}
	else if (StepLeft > 0.0f)
	{
		StepLeft -= Real;
		if (Legs->IsMovingOnGround()) Legs->Velocity = StepWay * T::SidestepSpeed;
	}

	if (HitsLeft < T::PlayerHits && !bFalling && SinceHurt > T::HealAfter)
	{
		++HitsLeft;
		SinceHurt = T::HealAfter - T::HealEvery;
	}

	// The gun he can see carries what is really in it.
	for (int32 I = 0; I < LFChamberCount; ++I)
	{
		if (Iron == ELFIron::Scrap) Shown[I] = I < T::ScrapChambers - Scrap.Loaded ? ELFChamber::Spent : ELFChamber::Live;
		else Shown[I] = I >= T::KaRounds ? ELFChamber::Empty : I < T::KaRounds - Ka.Rounds ? ELFChamber::Spent : ELFChamber::Live;
	}
}

void ALFShowdown::TickMen(float World, float Real)
{
	const FVector Chest = Player()->GetChestLocation();
	int32 Out = 0;
	bool bPushed = false;
	for (const FLFGunman& Man : Men)
	{
		Out += Man.IsOut() ? 1 : 0;
		// One man at a time comes round to the near crates.
		bPushed |= Man.IsInFight() && Man.Body.Feet.X > 4600.0;
	}
	for (FLFGunman& Man : Men)
	{
		const bool bWasOut = Man.IsOut();
		// The man a prepared shot is coming for straightens up into it, however slow the world is.
		const float His = Man.bMarked ? FMath::Max(World, 0.5f * Real) : World;
		if (Man.Tick(His, Chest, Out < LFShowdownTuning::MostMenOut && !bFalling, !bPushed, Random)) ManShoots(Man);
		if (Man.IsOut() && !bWasOut) ++Out;
	}
}

void ALFShowdown::TickDilation(float Real, bool bPaused)
{
	namespace T = LFShowdownTuning;
	const float Eased = LFShowdownPrivate::Smooth(Focus);
	float World = FMath::Lerp(1.0f, T::FocusDilation, Eased);
	if (SpeakLeft > 0.0f) World = FMath::Min(World, T::SpeakDilation);
	if (bFollow) World = T::BulletCamDilation;
	if (Hitstop > 0.0f) World = 0.02f;
	if (bPaused) World = 0.001f;
	if (!FMath::IsNearlyEqual(UGameplayStatics::GetGlobalTimeDilation(this), World)) UGameplayStatics::SetGlobalTimeDilation(this, World);
	Player()->CustomTimeDilation = FMath::Lerp(1.0f, T::FocusPlayerDilation, Eased);
}

// =========================================================================================
// Aiming
// =========================================================================================

void ALFShowdown::AimRay(FVector& Origin, FVector& Direction) const
{
	Player()->GetAim(Origin, Direction);
}

double ALFShowdown::AngleTo(const FVector& At) const
{
	FVector Eye, Way;
	AimRay(Eye, Way);
	return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Way, (At - Eye).GetSafeNormal()), -1.0, 1.0)));
}

bool ALFShowdown::IsClear(const FVector& Eye, const FVector& At, ELFProp On) const
{
	FLFSceneHit Hit;
	const int32 Skip[] = { LampShape };
	if (!Deck.Trace(Eye, At, Hit, MakeArrayView(Skip, LampShape == INDEX_NONE ? 0 : 1))) return true;
	return (On != ELFProp::None && Hit.Prop == On) || FVector::Dist(Hit.Point, At) < LFShowdownPrivate::BehindGlassSlack;
}

int32 ALFShowdown::ManBefore(const FVector& Eye, const FVector& At) const
{
	FLFShotScene Scene = Deck;
	for (const FLFGunman& Man : Men) Scene.Add(Man.Shape());
	const int32 Skip[] = { LampShape };
	FLFSceneHit Hit;
	if (!Scene.Trace(Eye, At, Hit, MakeArrayView(Skip, LampShape == INDEX_NONE ? 0 : 1))) return INDEX_NONE;
	return LFIsManIndex(Hit.Man) ? Hit.Man : INDEX_NONE;
}

void ALFShowdown::TickLock()
{
	if (bFlying) return;
	if (!IsFocused())
	{
		Lock = FLFKaCandidate();
		return;
	}

	const FLFNightRecord& Record = Mode()->GetRecord();
	FVector Eye, Way;
	AimRay(Eye, Way);
	TArray<FLFKaCandidate> Seen;
	const int32 Under = ManBefore(Eye, Eye + Way * LFShowdownPrivate::ScrapReach);

	for (int32 I = 0; I < Anchors.Num(); ++I)
	{
		ULFKaAnchorComponent& Anchor = *Anchors[I];
		// Dormant until its secret is known, and gone once it has been used or the man is out of it.
		const bool bKnown = Record.bSecretKnown[Anchor.Man] && !Anchor.bUsed && Men[Anchor.Man].IsInFight();
		Anchor.bInView = false;
		for (const FVector& Face : Anchor.Faces)
		{
			// A man standing in the way hides it too: the round never goes through anybody to reach it.
			if (!bKnown || !IsClear(Eye, Face, Anchor.Hops[0]) || ManBefore(Eye, Face) != INDEX_NONE) continue;
			Anchor.Glint = Face;
			Anchor.bInView = true;
			break;
		}
		FLFKaCandidate& Each = Seen.AddDefaulted_GetRef();
		Each.Shot = ELFKaShot::Trick;
		Each.Id = I;
		Each.bOpen = Anchor.bInView;
		Each.Angle = Anchor.bInView ? AngleTo(Anchor.Glint) : 180.0;
	}
	for (const FLFGunman& Man : Men)
	{
		if (!Man.IsInFight()) continue;
		FLFKaCandidate Hand;
		Hand.Shot = ELFKaShot::Disarm;
		Hand.Id = Man.Index;
		Hand.Angle = AngleTo(Man.GunAt());
		Hand.bOpen = IsClear(Eye, Man.GunAt());
		Seen.Add(Hand);

		// Head, chest or belly, whichever is nearest and in the open: it is meant to be easy.
		FLFKaCandidate Life;
		Life.Shot = ELFKaShot::Lethal;
		Life.Id = Man.Index;
		for (const FVector& At : { Man.Head(), Man.Chest(), Man.Chest() - FVector(0.0, 0.0, 35.0) })
		{
			if (!IsClear(Eye, At)) continue;
			Life.bOpen = true;
			Life.Angle = FMath::Min(Life.Angle, AngleTo(At));
		}
		if (Man.Index == Under)
		{
			Life.bOpen = Life.bOnHim = true;
			Life.Angle = 0.0;
		}
		Seen.Add(Life);
	}

	const FLFKaCandidate Before = Lock;
	Lock = LFKa::Choose(Seen, Before);
	if (Lock.Shot != ELFKaShot::None && !Lock.IsSame(Before))
	{
		// A kill hums low; anything else ticks.
		if (Lock.Shot == ELFKaShot::Lethal) Cue(TEXT("Bend"), 0.34f, 0.55f);
		else Cue(TEXT("Bell"), 0.10f, Lock.Shot == ELFKaShot::Trick ? 2.3f : 2.9f);
	}
}

TArray<FVector> ALFShowdown::RouteOf(const ULFKaAnchorComponent& Anchor) const
{
	TArray<FVector> Points;
	Points.Add(Player()->WeaponTip());
	for (int32 I = 0; I < Anchor.Hops.Num(); ++I)
	{
		// It strikes the near side of a thing. A round inside a bell cannot be seen.
		const FVector Middle = I == 0 ? Anchor.Glint : LFDeck::PropCentre(Anchor.Hops[I]);
		FLFSceneHit Hit;
		const bool bStruck = Deck.Trace(Points.Last(), Middle, Hit) && Hit.Prop == Anchor.Hops[I];
		Points.Add(bStruck ? Hit.Point : Middle);
	}
	Points.Add(Men[Anchor.Man].GunStanding());
	return Points;
}

const ULFKaAnchorComponent* ALFShowdown::GetAnchor(ELFProp First) const
{
	for (const ULFKaAnchorComponent* Anchor : Anchors) if (Anchor->Hops[0] == First) return Anchor;
	return nullptr;
}

// =========================================================================================
// The keys
// =========================================================================================

bool ALFShowdown::CanAct() const
{
	// A fade, a card or the end of him has the screen: the keys do nothing and nothing is saved up.
	return bBegun && !bFalling && Player() && Controller() && !Controller()->IsScreenTaken();
}

void ALFShowdown::OnAim(const FInputActionValue& Value) { SetAimHeld(Value.Get<bool>()); }
void ALFShowdown::OnFocus(const FInputActionValue& Value) { SetFocusHeld(Value.Get<bool>()); }
void ALFShowdown::OnInspect(const FInputActionValue& Value) { SetInspectHeld(Value.Get<bool>()); }
void ALFShowdown::PressAgain() { if (CanAct()) Restart(); }
void ALFShowdown::PressLegend() { bLegend = !bLegend; }

void ALFShowdown::SetFocusHeld(bool bHeld)
{
	bFocusHeld = bHeld;
	if (bHeld && !bDrawn && CanAct()) Draw();
}

void ALFShowdown::Draw()
{
	bDrawn = true;
	Hitstop = LFShowdownTuning::DrawHitstop;
	Player()->SetGunDrawn(true);
	Cue(TEXT("Draw"), 0.7f, 1.12f);
	Cue(TEXT("Hammer"), 0.6f);
	Controller()->SetHint(FString());
	for (FLFGunman& Man : Men) Man.Scatter(Random);
}

void ALFShowdown::PressFire()
{
	if (!CanAct() || bFlying || SpeakLeft > 0.0f) return;
	if (!bDrawn) Draw();
	else if (IsFocused()) FireKa();
	else FireScrap();
}

void ALFShowdown::PressReload()
{
	if (!CanAct() || !bDrawn || IsFocused()) return;
	switch (Scrap.PressReload())
	{
	case ELFReloadPress::Started: Cue(TEXT("Winch"), 0.34f, 1.7f); break;
	case ELFReloadPress::Quick:
		QuickFlash = 1.0f;
		Cue(TEXT("Hammer"), 0.7f, 1.4f);
		Cue(TEXT("Drop"), 0.35f, 1.6f);
		break;
	case ELFReloadPress::Missed: Cue(TEXT("Drop"), 0.28f, 0.8f); break;
	default: break;
	}
}

void ALFShowdown::PressSidestep()
{
	if (!CanAct() || !bDrawn || StepLeft > 0.0f || StepRest > 0.0f || !Player()->GetCharacterMovement()->IsMovingOnGround()) return;
	// The way he is already going, or to his right from a standstill.
	const FVector Going = Player()->GetVelocity().GetSafeNormal2D();
	StepWay = Going.IsNearlyZero() ? FRotationMatrix(FRotator(0.0, Player()->GetControlRotation().Yaw, 0.0)).GetUnitAxis(EAxis::Y) : Going;
	StepLeft = LFShowdownTuning::SidestepSeconds;
	StepRest = StepLeft + LFShowdownTuning::SidestepRest;
	Cue(TEXT("Boot1"), 0.5f, 0.9f);
}

void ALFShowdown::PressSpeak()
{
	if (!CanAct() || !bDrawn || bFlying || SpeakLeft > 0.0f) return;
	const FLFNightRecord& Record = Mode()->GetRecord();
	FLFGunman* Nearest = nullptr;
	double Best = LFShowdownTuning::SpeakCone;
	for (FLFGunman& Man : Men)
	{
		const double Angle = AngleTo(Man.Chest());
		if (Man.Phase == ELFGunmanPhase::Rattled && Record.bSecretKnown[Man.Index] && Angle < Best)
		{
			Best = Angle;
			Nearest = &Man;
		}
	}
	if (!Nearest || !Nearest->Nerve.SpeakTrue(true)) return;
	SpeakLeft = LFShowdownTuning::SpeakSeconds;
	Player()->PlayCall();
	Controller()->Announce(LFStory::CallOut(LFManAt(Nearest->Index)), 3.0f);
	Nearest->GiveUp();
	++MenSpared;
	Cue(TEXT("Drop"), 0.35f);
	ManLost(Nearest->Index, LFShowdownTuning::ShakeAllyLost);
	CheckOver();
}

// =========================================================================================
// Scrap
// =========================================================================================

void ALFShowdown::FireScrap()
{
	namespace T = LFShowdownTuning;
	namespace Local = LFShowdownPrivate;

	switch (Scrap.Pull())
	{
	case ELFTrigger::Empty:
		Cue(TEXT("Hammer"), 0.5f, 1.3f);
		PressReload();
		return;
	case ELFTrigger::Fired: break;
	default: return;
	}

	ALFPlayerCharacter* Hero = Player();
	FVector Eye, Way;
	AimRay(Eye, Way);
	const float Spread = FMath::Lerp(T::ScrapSpreadHip, T::ScrapSpreadAimed, AimEase) + Scrap.Bloom - T::ScrapBloomPerShot;
	Way = Random.VRandCone(Way, FMath::DegreesToRadians(FMath::Max(Spread, 0.0f)));

	// Start level with the gun, so a crate between the camera and his back never eats the shot.
	const FVector Start = Eye + Way * FMath::Max(0.0, FVector::DotProduct(Hero->GetMuzzleLocation() - Eye, Way));
	FLFShotScene Scene = Deck;
	for (const FLFGunman& Man : Men) Scene.Add(Man.Shape());
	const int32 Skip[] = { LampShape };
	FLFSceneHit Hit;
	const bool bHit = Scene.Trace(Start, Start + Way * Local::ScrapReach, Hit, MakeArrayView(Skip, LampShape == INDEX_NONE ? 0 : 1));
	const FVector End = bHit ? Hit.Point : Start + Way * Local::ScrapReach;

	TArray<FVector> Path;
	Path.Add(Start);
	Path.Add(End);
	Hero->PlayShot(Path, T::ScrapChambers - Scrap.Loaded - 1);
	SinceScrap = 0.0f;
	Kick = 1.0f;
	FRotator Lift = Controller()->GetControlRotation();
	Lift.Pitch += T::ScrapKickDegrees;
	Controller()->SetControlRotation(Lift);
	const FVector Tip = Hero->WeaponTip();
	Flash(Tip, FLinearColor(1.0f, 0.55f, 0.2f), 3400.0f);
	AddTracer(Tip, End, Local::Orange, 2.2f, 0.07f);
	AddSparks(Tip, Local::Orange, 16.0);
	Cue(TEXT("Shot"), 0.72f, 1.16f + 0.05f * Random.FRand());

	int32 Struck = INDEX_NONE;
	if (bHit && LFIsManIndex(Hit.Man))
	{
		FLFGunman& Man = Men[Hit.Man];
		Struck = Hit.Man;
		const double Top = Man.Body.IsCrouched() ? LFDeck::BodyCrouched.Z : LFDeck::BodyStanding.Z;
		const bool bHead = Hit.Point.Z > Man.Body.Feet.Z + Top - T::HeadHeight;
		HitFlash = 1.0f;
		bHitKilled = Man.TakeScrap(bHead);
		AddSparks(End, Local::Crimson, 13.0);
		if (bHitKilled)
		{
			++MenKilled;
			Cue(TEXT("Wood"), 0.5f, 0.7f);
			ManLost(Struck, T::ShakeAllyLost);
			CheckOver();
		}
		else ShakeMan(Man, T::ShakeNearMiss);
	}
	else if (bHit)
	{
		AddSparks(End, Local::Orange, 11.0);
		if (Hit.Surface == ELFSurface::Metal)
		{
			// Ringing metal beside a man is worth more than a near miss.
			if (Mode()->GetTown()) Mode()->GetTown()->PlayDeckContact(Hit.Prop);
			ShakeNear(End, T::MetalStrikeReach, T::ShakeMetalStrike, INDEX_NONE);
		}
		else Cue(TEXT("Wood"), 0.28f, 1.1f);
	}
	for (FLFGunman& Man : Men)
	{
		if (Man.Index != Struck && Man.IsInFight() && FMath::PointDistToSegment(Man.Chest(), Start, End) < T::NearMissReach)
		{
			ShakeMan(Man, T::ShakeNearMiss);
		}
	}
}

void ALFShowdown::ManShoots(FLFGunman& Man)
{
	namespace T = LFShowdownTuning;
	ALFPlayerCharacter* Hero = Player();
	const FVector From = Man.GunAt();
	const FVector Chest = Hero->GetChestLocation();
	const float Spread = T::ManSpread + (StepLeft > 0.0f ? T::ManSpreadSidestep
		: Hero->GetVelocity().Size2D() > 250.0 ? T::ManSpreadMoving : 0.0f);
	const FVector Way = Random.VRandCone(Chest - From, FMath::DegreesToRadians(Spread));
	const double Far = FVector::Dist(From, Chest);
	FLFSceneHit Hit;
	const int32 Skip[] = { LampShape };
	const FVector Beyond = From + Way * (Far + 900.0);
	const bool bStopped = Deck.Trace(From, Beyond, Hit, MakeArrayView(Skip, LampShape == INDEX_NONE ? 0 : 1));
	const FVector End = bStopped ? Hit.Point : Beyond;
	AddTracer(From, End, FLinearColor(1.5f, 0.75f, 0.35f), 1.8f, 0.10f);
	AddSparks(From, LFShowdownPrivate::Orange, 14.0);
	Cue(TEXT("Reply"), 0.42f, 0.92f + 0.05f * Man.Index);
	if (FMath::PointDistToSegment(Chest, From, End) < T::PlayerRadius) PlayerHurt();
	else if (bStopped) AddSparks(End, LFShowdownPrivate::Orange, 9.0);
}

void ALFShowdown::PlayerHurt()
{
	// Nobody is shot while his own round has the camera.
	if (bUnharmed || bFalling || bFlying || bOver) return;
	--HitsLeft;
	SinceHurt = 0.0f;
	Controller()->FlashHurt();
	if (HitsLeft > 0) return;
	bFalling = true;
	TWeakObjectPtr<ALFShowdown> Weak(this);
	Controller()->FadeThrough(FLinearColor::Black, 0.7f, [Weak]() { if (Weak.IsValid()) Weak->Restart(); });
}

// =========================================================================================
// Ka
// =========================================================================================

void ALFShowdown::FireKa()
{
	namespace T = LFShowdownTuning;
	// Nothing held means nothing spent: only a soft click.
	const int32 Chamber = T::KaRounds - Ka.Rounds;
	if (!Ka.Fire(Lock))
	{
		Cue(TEXT("Hammer"), 0.18f, 1.8f);
		return;
	}

	Fired = Lock;
	bFollow = Fired.Shot == ELFKaShot::Trick;
	TArray<FVector> Points;
	int32 Target = Fired.Id;
	float Seconds = T::LethalFlight;
	if (bFollow)
	{
		ULFKaAnchorComponent& Anchor = *Anchors[Fired.Id];
		Anchor.bUsed = true;
		Target = Anchor.Man;
		Points = RouteOf(Anchor);
		Seconds = T::TrickFlight;

		// The deck keeps its own account of glass and chain. The strike itself is played on arrival.
		FLFFightEvent Event;
		Event.Type = ELFFightEventType::Fired;
		Event.Shot.Chamber = Chamber;
		Event.Shot.bPutOutLamp = Anchor.Hops.Contains(ELFProp::Lamp);
		Event.Shot.bTrippedWinch = Anchor.Hops.Contains(ELFProp::Winch);
		if (Mode()->GetTown()) Mode()->GetTown()->PlayDeckEvent(Event, nullptr);
		Mode()->GetRecord().bLampOut |= Event.Shot.bPutOutLamp;
		Mode()->GetRecord().bWinchTripped |= Event.Shot.bTrippedWinch;
		Mode()->RefreshWorld();
	}
	else
	{
		Points.Add(Player()->WeaponTip());
		Points.Add(Fired.Shot == ELFKaShot::Disarm ? Men[Target].GunAt() : Men[Target].Chest());
		if (Fired.Shot == ELFKaShot::Disarm) Seconds = T::DisarmFlight;
		Cue(TEXT("Shot"), 0.6f, 0.84f);
	}
	Cue(TEXT("Bell"), 0.4f, 1.45f);
	Men[Target].Mark();

	Player()->PlayShot(Points, Chamber);
	Kick = 0.7f;
	Flash(Points[0], FLinearColor(1.0f, 0.75f, 0.6f), 2800.0f);
	AddSparks(Points[0], LFShowdownPrivate::PaleGold, 20.0);

	LastPoint = Points.Num() - 1;
	FActorSpawnParameters Spawn;
	Spawn.Owner = this;
	Round = GetWorld()->SpawnActor<ALFKaRound>(ALFKaRound::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
	if (!Round)
	{
		// The shot was decided at the trigger. Losing the picture of it must not lose the shot.
		for (int32 I = 1; I < Points.Num(); ++I) LandKa(I);
		bFollow = false;
		return;
	}
	Round->Launch(FLFKaRoute(Points, Seconds));
	HoldLeft = bFollow ? T::BulletCamHold : 0.05f;
	if (Fired.Shot == ELFKaShot::Lethal) HoldLeft = T::ErasureSilence;
	bFlying = true;
	if (bFollow) Round->Follow(0.0f, FollowEye, FollowLook);
}

void ALFShowdown::LandKa(int32 Point)
{
	namespace T = LFShowdownTuning;
	namespace Local = LFShowdownPrivate;
	const bool bTrick = Fired.Shot == ELFKaShot::Trick;
	ULFKaAnchorComponent* Anchor = bTrick ? Anchors[Fired.Id].Get() : nullptr;

	if (Point < LastPoint)
	{
		// A hop. Glass breaks, chain runs, the bell rings.
		const ELFProp Prop = Anchor->Hops[Point - 1];
		if (Mode()->GetTown()) Mode()->GetTown()->PlayDeckContact(Prop);
		AddSparks(Round ? Round->GetRoute().Points[Point] : LFDeck::PropCentre(Prop), Local::Rose, 30.0);
		return;
	}

	FLFGunman& Man = Men[Anchor ? Anchor->Man : Fired.Id];
	if (Fired.Shot == ELFKaShot::Lethal)
	{
		// Nothing left to bury. The whole deck holds its breath, then whoever is near loses his.
		if (Mode()->GetTown()) Mode()->GetTown()->HushDeck(T::ErasureSilence);
		const FVector Feet = Man.Body.Feet;
		Man.Erase();
		++MenErased;
		Dissolve(Feet);
		for (FLFGunman& Other : Men)
		{
			if (Other.IsInFight() && FVector::Dist2D(Other.Body.Feet, Feet) < T::VertigoReach) Other.Rattle(T::VertigoSeconds);
		}
	}
	else
	{
		AddSparks(Man.GunAt(), Local::PaleGold, 26.0);
		Man.GiveUp();
		++MenSpared;
		Cue(TEXT("Drop"), 0.45f, 1.05f);
		Controller()->Announce(LFStory::ManDisarmedLine(LFManAt(Man.Index), Mode()->GetRecord()), 2.5f);
		if (Anchor && Anchor->bRattlesAll)
		{
			for (FLFGunman& Other : Men) if (Other.IsInFight()) Other.Rattle(T::RattledSeconds);
		}
		else ManLost(Man.Index, bTrick ? T::ShakeTrickShot : T::ShakeAllyLost);
	}
	CheckOver();
}

void ALFShowdown::EndFlight()
{
	if (Round) Round->Destroy();
	Round = nullptr;
	bFlying = bFollow = false;
	Lock = FLFKaCandidate();
}

void ALFShowdown::SwitchTo(ELFIron To)
{
	Iron = To;
	Player()->SetIron(To == ELFIron::Ka, bDrawn);
}

void ALFShowdown::ManLost(int32 Except, float Shake)
{
	for (FLFGunman& Man : Men) if (Man.Index != Except) ShakeMan(Man, Shake);
}

void ALFShowdown::ShakeMan(FLFGunman& Man, float Amount)
{
	if (Man.IsInFight() && Man.Nerve.Shake(Amount)) Man.Rattle(LFShowdownTuning::RattledSeconds);
}

void ALFShowdown::ShakeNear(const FVector& At, double Reach, float Amount, int32 Except)
{
	for (FLFGunman& Man : Men)
	{
		if (Man.Index != Except && FVector::Dist(Man.Chest(), At) < Reach) ShakeMan(Man, Amount);
	}
}

void ALFShowdown::CheckOver()
{
	if (bOver) return;
	for (const FLFGunman& Man : Men) if (Man.IsInFight()) return;
	bOver = true;
	Controller()->SetHint(FString::Printf(TEXT("%d walked off, %d dead on the deck, %d nobody will remember. %d Ka rounds left. T to go again."),
		MenSpared, MenKilled, MenErased, Ka.Rounds));
}

// =========================================================================================
// What is drawn on the deck
// =========================================================================================

void ALFShowdown::Dissolve(const FVector& Feet)
{
	// Where he stood: motes coming off a man's outline, and a thin wrong seam left in the air.
	for (int32 I = 0; I < 34; ++I)
	{
		const double High = 170.0 * I / 34.0;
		const double Wide = High > 142.0 ? 11.0 : High > 80.0 ? 25.0 : 15.0;
		const double Angle = 2.39996 * I;
		FLFShapeParams Params;
		Params.Shape = ELFShape::Sphere;
		Params.Center = Feet + FVector(Wide * 0.6 * FMath::Cos(Angle), Wide * FMath::Sin(Angle), High + 6.0);
		Params.Size = FVector(10.0, 10.0, 15.0);
		Params.bCollide = false;
		Params.bCastShadow = false;
		UStaticMeshComponent* Mote = LFShapeKit::AddShape(this, Params);
		LFShapeKit::SetGlow(Mote, I % 3 == 0 ? FLinearColor(1.8f, 0.12f, 0.16f) : FLinearColor(1.1f, 0.95f, 1.35f));
		Litter.Add(Mote);
		FHaze& Haze = Hazes.AddDefaulted_GetRef();
		Haze.Mote = Mote;
		Haze.From = Params.Center;
		Haze.Drift = FVector(FMath::Cos(Angle) * 34.0, FMath::Sin(Angle) * 34.0, 46.0 + 70.0 * Random.FRand());
	}
	FLFShapeParams Seam;
	Seam.Shape = ELFShape::Sphere;
	Seam.Center = Feet + FVector(0.0, 0.0, 95.0);
	Seam.Size = FVector(2.5, 6.0, 165.0);
	Seam.Rotation = FRotator(0.0, 0.0, 7.0);
	Seam.bCollide = false;
	Seam.bCastShadow = false;
	UStaticMeshComponent* Scar = LFShapeKit::AddShape(this, Seam);
	LFShapeKit::SetGlow(Scar, FLinearColor(0.55f, 0.42f, 0.95f));
	Litter.Add(Scar);
}

void ALFShowdown::TickEffects(float Real)
{
	QuickFlash = FMath::Max(0.0f, QuickFlash - Real * 2.6f);
	HitFlash = FMath::Max(0.0f, HitFlash - Real * 5.0f);
	if (FlashLeft > 0.0f)
	{
		FlashLeft -= Real;
		if (FlashLeft <= 0.0f && FlashLight) FlashLight->SetVisibility(false);
	}

	for (int32 I = Hazes.Num() - 1; I >= 0; --I)
	{
		FHaze& Haze = Hazes[I];
		Haze.Age += Real / 1.5f;
		if (!Haze.Mote) continue;
		if (Haze.Age >= 1.0f)
		{
			Haze.Mote->SetVisibility(false);
			Hazes.RemoveAt(I);
			continue;
		}
		const double Out = FMath::Square(Haze.Age);
		Haze.Mote->SetWorldLocation(Haze.From + Haze.Drift * Out + FVector(0.0, 5.0 * FMath::Sin(9.0 * Haze.Age + I), 0.0));
		Haze.Mote->SetWorldScale3D(FVector(0.10, 0.10, 0.15) * (1.0 - Out));
	}

	const APlayerCameraManager* Camera = Controller()->PlayerCameraManager;
	ULineBatchComponent* Batch = GetWorld()->GetLineBatcher(UWorld::ELineBatcherType::World);
	if (!Camera || !Batch) return;
	const FVector Eye = Camera->GetCameraLocation();
	const double Unit = 2.0 * FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(double(Camera->GetFOVAngle()), 10.0, 170.0) * 0.5)) / 1280.0;
	// One width on screen however far off: thickness here is in the world's centimetres.
	auto Stroke = [&](const FVector& From, const FVector& To, const FLinearColor& Color, float Width)
	{
		const double Away = FMath::Max(FVector::Dist(Eye, FMath::ClosestPointOnSegment(Eye, From, To)), 60.0);
		const int32 Pieces = FMath::Clamp(FMath::CeilToInt32(FVector::Dist(From, To) / FMath::Max(Away * 0.5, 40.0)), 1, 24);
		for (int32 I = 0; I < Pieces; ++I)
		{
			const FVector A = FMath::Lerp(From, To, double(I) / Pieces);
			const FVector B = FMath::Lerp(From, To, double(I + 1) / Pieces);
			const double Off = FMath::Max(FVector::Dist(Eye, (A + B) * 0.5), 60.0);
			Batch->DrawLine(A, B, Color, SDPG_World, float(Width * Unit * Off), 0.0f);
		}
	};
	for (int32 I = Tracers.Num() - 1; I >= 0; --I)
	{
		FTracer& Each = Tracers[I];
		Stroke(Each.From, Each.To, Each.Color * (1.0f - Each.Age / Each.Life), Each.Width);
		Each.Age += Real;
		if (Each.Age >= Each.Life) Tracers.RemoveAt(I);
	}
	if (Round)
	{
		// The heat it leaves behind, still wavering.
		const TArray<FVector> Trail = Round->Trail();
		const double Now = GetWorld()->GetRealTimeSeconds();
		for (int32 I = 1; I < Trail.Num(); ++I)
		{
			const FVector Waver(0.0, 1.6 * FMath::Sin(Now * 21.0 + I), 1.6 * FMath::Cos(Now * 17.0 + I));
			Stroke(Trail[I - 1], Trail[I], LFShowdownPrivate::Rose * 0.8f, 2.4f);
			Stroke(Trail[I - 1] + Waver, Trail[I] + Waver, LFShowdownPrivate::Rose * 0.3f, 6.0f);
		}
	}
}

void ALFShowdown::Flash(const FVector& At, const FLinearColor& Color, float Strength)
{
	if (!FlashLight) return;
	FlashLight->SetWorldLocation(At);
	FlashLight->SetLightColor(Color);
	FlashLight->SetIntensity(Strength);
	FlashLight->SetVisibility(true);
	FlashLeft = 0.05f;
}

void ALFShowdown::AddTracer(const FVector& From, const FVector& To, const FLinearColor& Color, float Width, float Life)
{
	if (Tracers.Num() > 160) Tracers.RemoveAt(0);
	Tracers.Add({ From, To, Color, Width, 0.0f, Life });
}

void ALFShowdown::AddSparks(const FVector& At, const FLinearColor& Color, double Size)
{
	for (int32 I = 0; I < 7; ++I)
	{
		const FVector Way = Random.VRand();
		AddTracer(At + Way * Size * 0.2, At + Way * Size * (0.6 + 0.8 * Random.FRand()), Color, 1.8f, 0.12f);
	}
}

void ALFShowdown::Cue(const TCHAR* Key, float Gain, float Pitch) const
{
	if (Mode() && Mode()->GetTown()) Mode()->GetTown()->PlayDeckCue(FName(Key), Gain, Pitch);
}

// =========================================================================================
// The camera and the gun in his hand
// =========================================================================================

FVector ALFShowdown::Boom(const FVector& Usual) const
{
	namespace T = LFShowdownTuning;
	const FVector Aimed = FMath::Lerp(Usual, T::AimBoom, double(LFShowdownPrivate::Smooth(FMath::Max(AimEase, SpeakEase))));
	return FMath::Lerp(Aimed, T::FocusBoom, double(LFShowdownPrivate::Smooth(Focus)));
}

void ALFShowdown::ComposeView(FMinimalViewInfo& Out) const
{
	namespace T = LFShowdownTuning;
	namespace Local = LFShowdownPrivate;
	const ALFPlayerCharacter* Hero = Player();
	if (!bBegun || !Hero) return;

	float Fov = Out.FOV;
	Fov = FMath::Lerp(Fov, T::AimFov, Local::Smooth(AimEase));
	Fov = FMath::Lerp(Fov, T::SpeakFov, Local::Smooth(SpeakEase));
	Fov = FMath::Lerp(Fov, T::FocusFov, Local::Smooth(Focus));
	// The kick is only seen. Where the next round goes is the control rotation's business.
	Out.Rotation.Pitch += 0.9 * Kick * Kick;
	Out.Rotation.Roll += 0.5 * Kick * Kick;

	if (StandoffEase > 0.0f && !Hero->IsFirstPerson())
	{
		// Low behind the right holster, everybody across the deck in one frame.
		const double Alpha = Local::Smooth(StandoffEase);
		const FRotator Facing(0.0, Out.Rotation.Yaw, 0.0);
		Out.Location = FMath::Lerp(Out.Location, Hero->GetActorLocation() + Facing.RotateVector(T::StandoffEye), Alpha);
		Fov = FMath::Lerp(Fov, T::StandoffFov, float(Alpha));
	}
	if (FollowEase > 0.0f)
	{
		const float Alpha = Local::Smooth(FollowEase);
		Out.Location = FMath::Lerp(Out.Location, FollowEye, double(Alpha));
		Out.Rotation = FQuat::Slerp(Out.Rotation.Quaternion(), FollowLook.Quaternion(), Alpha).Rotator();
		Fov = FMath::Lerp(Fov, 70.0f, Alpha);
	}
	Out.FOV = Fov;
}

bool ALFShowdown::IsGunUp() const
{
	return bDrawn && (IsFocused() || bFlying || (!Scrap.IsReloading() && (bAimHeld || SinceScrap < LFShowdownTuning::GunUpSeconds)));
}

FVector ALFShowdown::GunSight() const
{
	const ALFPlayerCharacter* Hero = Player();
	const FVector From = Hero->GetMuzzleLocation();
	if (Lock.Shot == ELFKaShot::Trick) return (Anchors[Lock.Id]->Glint - From).GetSafeNormal();
	if (Lock.Shot == ELFKaShot::Disarm) return (Men[Lock.Id].GunAt() - From).GetSafeNormal();
	if (Lock.Shot == ELFKaShot::Lethal) return (Men[Lock.Id].Chest() - From).GetSafeNormal();
	return Hero->GetControlRotation().Vector();
}

float ALFShowdown::ReloadAlpha() const
{
	return Iron == ELFIron::Scrap ? Scrap.Progress() : 0.0f;
}

// =========================================================================================
// The screen
// =========================================================================================

bool ALFShowdown::Project(const FVector& At, FVector2D& Out) const
{
	return Controller()->ProjectWorldLocationToScreen(At, Out);
}

void ALFShowdown::TickScreen(float Real)
{
	namespace T = LFShowdownTuning;
	namespace Local = LFShowdownPrivate;
	if (!View.IsValid()) return;
	FLFShowdownView& V = *View;
	const ALFPlayerCharacter* Hero = Player();

	V.bHidden = Controller()->IsCardOpen();
	V.bLegend = bLegend;
	V.Focus = Local::Smooth(Focus);
	V.Breath01 = Breath.Left / T::FocusSeconds;
	V.Bars = Local::Smooth(FollowEase);
	V.StandoffBars = Local::Smooth(StandoffEase);
	V.Loaded = Scrap.Loaded;
	V.Reserve = Scrap.Reserve;
	V.bReloading = Scrap.IsReloading();
	V.bReloadTried = Scrap.HasTried();
	V.bReloadQuick = Scrap.IsQuick() && Scrap.IsReloading();
	V.Reload01 = Scrap.Progress();
	V.QuickFlash = QuickFlash;
	// The scrap row is there while it matters and goes when it does not.
	const bool bScrapMatters = bDrawn && !IsFocused() && (bAimHeld || Scrap.IsReloading() || SinceScrap < 2.5f || SinceReload < 1.5f || Scrap.Loaded == 0);
	V.ScrapShown = Local::Toward(V.ScrapShown, bScrapMatters, Real, bScrapMatters ? 0.1f : 0.5f);
	V.KaRounds = Ka.Rounds;
	V.KaShown = Local::Toward(V.KaShown, IsFocused() || bInspectHeld, Real, 0.15f);
	V.bCrosshair = bDrawn && !bFalling;
	V.Spread = 6.0f + 9.0f * (FMath::Lerp(T::ScrapSpreadHip, T::ScrapSpreadAimed, AimEase) + Scrap.Bloom);
	V.HitFlash = HitFlash;
	V.bHitKilled = bHitKilled;
	V.HitsLeft = HitsLeft;

	V.Glints.Reset();
	V.Arc.Reset();
	V.Rattled.Reset();
	V.SpeakTo.Reset();
	V.Lock = ELFKaShot::None;
	if (IsFocused() && !bFlying)
	{
		for (int32 I = 0; I < Anchors.Num(); ++I)
		{
			const ULFKaAnchorComponent& Anchor = *Anchors[I];
			FLFShowdownMark Mark;
			if (!Anchor.bInView || !Project(Anchor.Glint, Mark.Screen)) continue;
			Mark.bLocked = Lock.Shot == ELFKaShot::Trick && Lock.Id == I;
			Mark.Text = LFStory::ManFirstName(LFManAt(Anchor.Man));
			V.Glints.Add(Mark);
		}

		FVector At = FVector::ZeroVector;
		switch (Lock.Shot)
		{
		case ELFKaShot::Trick:
		{
			const ULFKaAnchorComponent& Anchor = *Anchors[Lock.Id];
			At = Anchor.Glint;
			V.LockLabel = Anchor.Label;
			// The whole way it will go, cut where it leaves the view.
			const TArray<FVector> Points = RouteOf(Anchor);
			TArray<FVector2D> Run;
			for (int32 Leg = 1; Leg < Points.Num(); ++Leg)
			{
				for (int32 Step = Leg == 1 ? 0 : 1; Step <= 12; ++Step)
				{
					FVector2D Pixel;
					if (Project(FMath::Lerp(Points[Leg - 1], Points[Leg], Step / 12.0), Pixel)) Run.Add(Pixel);
					else if (Run.Num() > 0)
					{
						V.Arc.Add(MoveTemp(Run));
						Run.Reset();
					}
				}
			}
			if (Run.Num() > 1) V.Arc.Add(MoveTemp(Run));
			break;
		}
		case ELFKaShot::Disarm:
			At = Men[Lock.Id].GunAt();
			V.LockLabel = FString::Printf(TEXT("%s's gun   ·   1 Ka round"), LFStory::ManFirstName(LFManAt(Lock.Id)));
			break;
		case ELFKaShot::Lethal:
			At = Men[Lock.Id].Chest();
			V.LockLabel = FString::Printf(TEXT("Erase %s   ·   1 Ka round"), LFStory::ManFirstName(LFManAt(Lock.Id)));
			break;
		default: break;
		}
		if (Lock.Shot != ELFKaShot::None && Project(At, V.LockScreen)) V.Lock = Lock.Shot;
	}

	const FLFNightRecord& Record = Mode()->GetRecord();
	double Best = T::SpeakCone;
	int32 Listening = INDEX_NONE;
	for (const FLFGunman& Man : Men)
	{
		if (Man.Phase != ELFGunmanPhase::Rattled) continue;
		FLFShowdownMark Mark;
		if (!Project(Man.Head() + FVector(0.0, 0.0, 42.0), Mark.Screen)) continue;
		Mark.Text = FString::Printf(TEXT("%s   rattled"), LFStory::ManFirstName(LFManAt(Man.Index)));
		Mark.Left01 = FMath::Clamp(Man.Nerve.RattledLeft / Man.Nerve.RattledFor, 0.0f, 1.0f);
		const double Angle = AngleTo(Man.Chest());
		if (Record.bSecretKnown[Man.Index] && Angle < Best)
		{
			Best = Angle;
			Listening = V.Rattled.Num();
			V.SpeakTo = LFStory::ManFirstName(LFManAt(Man.Index));
		}
		V.Rattled.Add(Mark);
	}
	if (V.Rattled.IsValidIndex(Listening)) V.Rattled[Listening].bLocked = true;
	if (!Hero || bFlying || SpeakLeft > 0.0f) V.SpeakTo.Reset();
}
