#include "Fight/LFFightDirector.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/LineBatchComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "Game/LFGameMode.h"
#include "Game/LFSessionSubsystem.h"
#include "LowFerry.h"
#include "Player/LFPlayerCharacter.h"
#include "Player/LFPlayerController.h"
#include "Rules/LFDeckLayout.h"
#include "Rules/LFNightRecord.h"
#include "Rules/LFTuning.h"
#include "Story/LFStory.h"
#include "UI/LFHudModel.h"
#include "World/LFShapeKit.h"

namespace LFFightDirectorPrivate
{
	// The line while it is being planned.
	const FLinearColor LineStraight(1.0f, 0.86f, 0.50f);
	const FLinearColor LineBounced(1.0f, 0.55f, 0.16f);
	const FLinearColor LineKills(1.0f, 0.14f, 0.10f);
	const FLinearColor LineDisarms(0.78f, 0.90f, 1.0f);
	// Widths and sizes of drawn lines are in screen units: 1280 of them span the view, whatever its size.
	const float LineThickness = 3.5f;
	const float MarkerThickness = 2.5f;
	const float MarkerArm = 11.0f;
	/** Nothing is sized as if it were nearer the eye than this, so a line that starts at the muzzle is not a slab across the view. */
	const double NearestSized = 25.0;

	/** A bent line eases from the gun onto its true path over half its travel, and never over less than this. A short ease is seen as a hook by the gun. */
	const double GunEaseLength = 320.0;
	const double GunEaseShare = 0.5;

	/**
	 * Moves the start of one of the player's own lines to the gun in the hand, low and to the right of the eye.
	 * The round itself leaves from the muzzle at eye height, and a line drawn from there is seen end-on.
	 * A straight line only has its first point moved; a curve has points all along it, so the shift fades out
	 * over the first few metres. Where the line lands is never moved.
	 */
	void DrawFromTheGun(const UWorld* World, bool bBent, TArray<FVector>& Points)
	{
		const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		if (!Controller || Points.Num() < 2)
		{
			return;
		}
		const FRotator Facing(0.0, Controller->GetControlRotation().Yaw, 0.0);
		const FVector Shift = FRotationMatrix(Facing).GetUnitAxis(EAxis::Y) * 16.0 - FVector(0.0, 0.0, 24.0);
		if (!bBent)
		{
			Points[0] += Shift;
			return;
		}
		double Whole = 0.0;
		for (int32 Index = 0; Index + 1 < Points.Num(); ++Index)
		{
			Whole += FVector::Dist(Points[Index], Points[Index + 1]);
		}
		const double EaseOver = FMath::Max(GunEaseLength, Whole * GunEaseShare);
		double Travelled = 0.0;
		FVector Before = Points[0];
		for (int32 Index = 0; Index + 1 < Points.Num(); ++Index)
		{
			const FVector True = Points[Index];
			Travelled += FVector::Dist(Before, True);
			Before = True;
			const double Keep = 1.0 - FMath::SmoothStep(0.0, EaseOver, Travelled);
			if (Keep <= 0.0)
			{
				break;
			}
			Points[Index] = True + Shift * Keep;
		}
	}

	/** Where the view is looking from, and how many world units one screen unit covers at one unit of distance. */
	bool ReadEye(const UWorld* World, FVector& OutEye, double& OutUnit)
	{
		const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		const APlayerCameraManager* Camera = Controller ? Controller->PlayerCameraManager.Get() : nullptr;
		if (!Camera)
		{
			return false;
		}
		OutEye = Camera->GetCameraLocation();
		const double HalfFov = FMath::DegreesToRadians(FMath::Clamp(static_cast<double>(Camera->GetFOVAngle()), 10.0, 170.0) * 0.5);
		OutUnit = 2.0 * FMath::Tan(HalfFov) / 1280.0;
		return true;
	}

	// Rounds in the air.
	const FLinearColor TracerOurs(1.0f, 0.95f, 0.78f);
	const FLinearColor TracerTheirs(1.0f, 0.62f, 0.30f);
	const float TracerSeconds = 0.25f;
	const int32 MaxTracers = 16;

	const float FlashSeconds = 0.06f;
	const float WonBeatSeconds = 2.0f;
	/** After the beat, the win waits this much longer at most for the last line to be read and the last man to walk off. */
	const float WonWaitMaxSeconds = 4.0f;
	const float RestartFadeSeconds = 0.8f;
	/** The screen counts as dark for a restart from this much cover. */
	const float DarkEnough = 0.85f;
	/** A long hitch is fed to the rules as no more than this, so it cannot burn a whole breath. */
	const float MaxStepSeconds = 0.1f;
	const int32 MaxBannersWaiting = 4;

	/** The words over the men's heads are drawn by the screen, this far above the top of the man. */
	const double WordAboveHead = 30.0;

	/** Beside the call key when nobody is in the aim. The other reasons a call would do nothing are the story's lines. */
	const TCHAR* const CallHintNoMan = TEXT("no man in your aim");

	/** The ring round a gun hand that can be hit: sides, and its least size in screen units. */
	const int32 HandRingSides = 16;
	const float HandRingLeast = 16.0f;

	/**
	 * Where a man's shot that did not land is seen to stop: at the first solid or metal thing on its way,
	 * read from the same shapes the rules use. Glass, men and hands do not stop it. Nothing in the way: To.
	 */
	FVector WhereShotStops(const FLFShotScene& Scene, const FVector& From, const FVector& To)
	{
		TArray<int32> Passed;
		FLFSceneHit Hit;
		for (int32 Try = 0; Try < 8 && Scene.Trace(From, To, Hit, Passed); ++Try)
		{
			if (Hit.Surface == ELFSurface::Solid || Hit.Surface == ELFSurface::Metal)
			{
				return Hit.Point;
			}
			Passed.Add(Hit.ShapeIndex);
		}
		return To;
	}

	const TCHAR* StillEndWord(ELFStillEnd Why)
	{
		switch (Why)
		{
		case ELFStillEnd::Fired: return TEXT("fired");
		case ELFStillEnd::Called: return TEXT("called");
		case ELFStillEnd::LetGo: return TEXT("let_go");
		case ELFStillEnd::Moved: return TEXT("moved");
		case ELFStillEnd::OutOfBreath: return TEXT("out_of_breath");
		case ELFStillEnd::FightChanged: return TEXT("fight_changed");
		}
		return TEXT("");
	}

	const TCHAR* PropWord(ELFProp Prop)
	{
		switch (Prop)
		{
		case ELFProp::None: return TEXT("nothing");
		case ELFProp::Bell: return TEXT("bell");
		case ELFProp::Winch: return TEXT("winch");
		case ELFProp::AnchorChain: return TEXT("anchor chain");
		case ELFProp::Lamp: return TEXT("lamp");
		case ELFProp::Wheelhouse: return TEXT("wheelhouse");
		case ELFProp::Cover: return TEXT("cover");
		case ELFProp::Deck: return TEXT("deck");
		case ELFProp::Other: return TEXT("other");
		}
		return TEXT("");
	}

	const TCHAR* ShotEndWord(ELFShotEnd End)
	{
		switch (End)
		{
		case ELFShotEnd::Nothing: return TEXT("nothing");
		case ELFShotEnd::Killed: return TEXT("killed");
		case ELFShotEnd::Disarmed: return TEXT("disarmed");
		}
		return TEXT("");
	}

	const TCHAR* ManNameOrNone(int32 Man)
	{
		return LFIsManIndex(Man) ? LFStory::ManName(LFManAt(Man)) : TEXT("");
	}

	/** The fields every fight line of the play log starts from. */
	TSharedRef<FJsonObject> Fields(int32 Attempt)
	{
		TSharedRef<FJsonObject> Out = MakeShared<FJsonObject>();
		Out->SetNumberField(TEXT("attempt"), Attempt);
		return Out;
	}

	TSharedRef<FJsonObject> ManFields(int32 Attempt, int32 Man)
	{
		TSharedRef<FJsonObject> Out = Fields(Attempt);
		Out->SetStringField(TEXT("man"), ManNameOrNone(Man));
		return Out;
	}

	void LogFight(ULFSessionSubsystem* Session, const TCHAR* Event, const TSharedRef<FJsonObject>& EventFields)
	{
		if (Session)
		{
			const TSharedPtr<FJsonObject> AsPtr = EventFields;
			Session->LogEvent(FString(Event), AsPtr);
		}
	}
}

ALFFightDirector::ALFFightDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ALFFightDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// The record is the game mode's and goes with the level. Drop every way of reaching it,
	// the rules' own included.
	bFightOn = false;
	WonBeat = -1.0f;
	Record = nullptr;
	Sim = FLFFightSim();
	Tracers.Reset();
	BannerQueue.Reset();
	for (FLFFigure& Figure : Men)
	{
		Figure = FLFFigure();
	}

	Super::EndPlay(EndPlayReason);
}

void ALFFightDirector::BeginFight(FLFNightRecord& InRecord, int32 Seed)
{
	namespace Dir = LFFightDirectorPrivate;

	if (InRecord.Phase != ELFPhase::Fight)
	{
		UE_LOG(LogLowFerry, Warning, TEXT("BeginFight was called outside the Fight phase. No fight started."));
		return;
	}

	Record = &InRecord;
	Sim.Begin(InRecord, Seed);

	if (!Men[0].IsBuilt())
	{
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			// Where these men are is the rules' business: they stop no one.
			Men[Index] = LFFigureKit::Build(this, LFFigureKit::LookFor(LFManAt(Index)), false);
			ManYaw[Index] = 0.0;
		}
	}
	if (!MuzzleFlash)
	{
		MuzzleFlash = LFShapeKit::AddPointLight(this, GetActorLocation(), 2600.0f, 900.0f, FLinearColor(1.0f, 0.78f, 0.45f));
		if (MuzzleFlash)
		{
			MuzzleFlash->SetCastShadows(false);
			MuzzleFlash->SetVisibility(false);
		}
	}

	bFightOn = true;
	WonBeat = -1.0f;
	WonWaited = 0.0f;
	bBendHeld = false;
	bBreathKillLine = false;
	KillLineBreathsSeen = InRecord.BreathsHeldWithKillLine;
	LoggedAttempt = Sim.Attempt();
	RestartFadeIn = -1.0f;
	bRestartHeld = false;
	RestartHeldFor = 0.0f;
	FlashLeft = 0.0f;
	Tracers.Reset();
	BannerQueue.Reset();
	BannerHold = 0.0f;
	ShownBannerMan = -1;
	ShownBannerLeft = 0.0f;

	UWorld* World = GetWorld();
	ALFGameMode* GameMode = World ? World->GetAuthGameMode<ALFGameMode>() : nullptr;
	if (ALFPlayerCharacter* Player = GameMode ? GameMode->GetLFPlayer() : nullptr)
	{
		Player->PlaceAt(LFDeck::PlayerStartFeet(), LFDeck::PlayerStartYaw());
		Player->SetGunDrawn(true);
		// A click made back in town must not become the first round.
		Player->ReadFightKeys();
	}

	const TSharedRef<FJsonObject> Out = Dir::Fields(LoggedAttempt);
	Out->SetNumberField(TEXT("seed"), Seed);
	Out->SetBoolField(TEXT("restart"), false);
	Dir::LogFight(GameMode ? GameMode->GetSession() : nullptr, TEXT("fight_begin"), Out);

	UpdateMen();
	UpdateHud();
}

void ALFFightDirector::Tick(float DeltaSeconds)
{
	namespace Dir = LFFightDirectorPrivate;

	Super::Tick(DeltaSeconds);

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Real seconds throughout: the game's own clock is never slowed, the men's clocks are.
	const float RealSeconds = FMath::Clamp(World->DeltaRealTimeSeconds, 0.0f, Dir::MaxStepSeconds);

	if (FlashLeft > 0.0f)
	{
		FlashLeft -= RealSeconds;
		if (FlashLeft <= 0.0f && MuzzleFlash)
		{
			MuzzleFlash->SetVisibility(false);
		}
	}

	// Rounds already in the air keep to the men's clock while a fight is on.
	float TracerStep = RealSeconds;

	if (bFightOn && Record)
	{
		ALFGameMode* GameMode = World->GetAuthGameMode<ALFGameMode>();
		ALFPlayerCharacter* Player = GameMode ? GameMode->GetLFPlayer() : nullptr;
		ALFPlayerController* Controller = GameMode ? GameMode->GetLFController() : nullptr;

		// A card on screen (the pause card) holds the whole fight where it is.
		const bool bHeldByCard = Controller && Controller->IsCardOpen();
		if (bHeldByCard)
		{
			TracerStep = 0.0f;
			if (Player && !bScripted)
			{
				// A click on the card must not come back as a shot once it closes.
				Player->ReadFightKeys();
			}
		}
		else if (Player)
		{
			// 1. What the player is doing.
			FLFFightInput Input;
			Player->GetAim(Input.AimOrigin, Input.AimDirection);
			Input.Muzzle = Player->GetMuzzleLocation();
			Input.Chest = Player->GetChestLocation();
			if (bScripted)
			{
				const FVector ToPoint = ScriptAimPoint - Input.AimOrigin;
				if (!ToPoint.IsNearlyZero())
				{
					Input.AimDirection = ToPoint.GetSafeNormal();
					if (Controller)
					{
						// Turn the camera too, so a screenshot shows what is aimed at.
						Controller->SetControlRotation(Input.AimDirection.Rotation());
					}
				}
				Input.bStillHeld = bScriptStill;
				Input.bBendHeld = bScriptBend;
				Input.bMoving = false;
				Input.bFirePressed = bScriptFire;
				Input.bCallPressed = bScriptCall;
				bScriptFire = false;
				bScriptCall = false;
			}
			else
			{
				// Always read, so a press made while the screen was taken is not kept for later.
				FLFFightKeys Keys = Player->ReadFightKeys();
				if (Controller && Controller->IsScreenTaken())
				{
					Keys = FLFFightKeys();
				}
				Input.bStillHeld = Keys.bStillHeld;
				Input.bBendHeld = Keys.bBendHeld;
				Input.bMoving = Keys.bMoving;
				Input.bFirePressed = Keys.bFirePressed;
				Input.bCallPressed = Keys.bCallPressed;
			}
			bBendHeld = Input.bBendHeld;

			// 2. The rules. While a fade covers the deck (the nightfall clearing, a restart clearing) the keys
			// are dead, so the rules are given no time and every clock in them holds: the fight starts when
			// it can be seen. The beat before a restart must run on under its own fade. A scripted run feeds
			// its keys whatever the screen shows, so it is never held.
			const bool bCovered = !bScripted && Controller && Controller->IsFading() && !Sim.IsRestartPending();
			KillLineBreathsSeen = Record->BreathsHeldWithKillLine;
			Sim.Tick(bCovered ? 0.0f : RealSeconds, Input);
			if (Sim.Player().bStill && Sim.Player().bBreathHadKillLine)
			{
				bBreathKillLine = true;
			}
			TracerStep = RealSeconds * Sim.TimeScale();

			// 5. What just happened.
			HandleEvents();

			if (RestartFadeIn >= 0.0f)
			{
				RestartFadeIn -= RealSeconds;
				if (RestartFadeIn < 0.0f && Controller)
				{
					Controller->FadeThrough(FLinearColor::Black, Dir::RestartFadeSeconds, []() {});
				}
			}
			if (bRestartHeld)
			{
				// The fade's dark moment ends the hold. If no fade is running after all, do not wait for one.
				RestartHeldFor += RealSeconds;
				if (!Controller || !Controller->IsFading() || RestartHeldFor > Dir::RestartFadeSeconds * 2.0f + 1.0f)
				{
					ApplyRestart();
				}
			}

			ShowBanners(RealSeconds);

			if (WonBeat >= 0.0f)
			{
				// WonBeat stays at zero or above until EndFight: below zero means no win is being counted.
				WonBeat = FMath::Max(0.0f, WonBeat - RealSeconds);
				if (WonBeat <= 0.0f)
				{
					// The beat is over. Give the last line its time, and let a man who is still walking
					// to the gangway get there, but not for ever.
					WonWaited += RealSeconds;
					if ((IsBannerFree() && !Sim.IsAnyoneLeaving()) || WonWaited >= Dir::WonWaitMaxSeconds)
					{
						EndFight();
					}
				}
			}
		}
	}

	if (bFightOn)
	{
		// 3, 4 and 6: the men, the line, the screen.
		UpdateMen();
		DrawPreview();
		UpdateHud();
	}

	DrawTracers(TracerStep);
}

void ALFFightDirector::UpdateMen()
{
	// While a restart waits for the dark, the figures stay where the last try left them.
	if (!Men[0].IsBuilt() || bRestartHeld)
	{
		return;
	}

	UWorld* World = GetWorld();
	ALFGameMode* GameMode = World ? World->GetAuthGameMode<ALFGameMode>() : nullptr;
	ALFPlayerCharacter* Player = GameMode ? GameMode->GetLFPlayer() : nullptr;

	FVector PlayerFeet = LFDeck::PlayerStartFeet();
	if (Player)
	{
		PlayerFeet = Player->GetFeetLocation();
	}

	const bool bFightLive = bFightOn && WonBeat < 0.0f;

	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		const FLFManSim& Man = Sim.Man(Index);
		FLFFigure& Figure = Men[Index];

		if (Man.State == ELFManState::Gone)
		{
			Figure.SetVisible(false);
			continue;
		}

		if (Man.State != ELFManState::Down)
		{
			const FVector ToPlayer = PlayerFeet - Man.Feet;
			if (ToPlayer.SizeSquared2D() > 1.0)
			{
				ManYaw[Index] = FMath::RadiansToDegrees(FMath::Atan2(ToPlayer.Y, ToPlayer.X));
			}
		}

		Figure.SetVisible(true);
		Figure.SetPose(Man.State == ELFManState::Down ? ELFFigurePose::Down
			: (Man.IsCrouched() ? ELFFigurePose::Crouched : ELFFigurePose::Standing));
		Figure.SetFeet(Man.Feet, ManYaw[Index]);
		Figure.SetGunShown(Man.bArmed);

		// While he draws behind cover his gun hand can be hit, and only then. The gun is put where the
		// rules say that hand is, and while the player is still it is ringed as something to aim at,
		// seen through cover like the line itself.
		const bool bHandOpen = bFightLive && Man.bArmed
			&& Man.State == ELFManState::Telegraphing && Man.Intent == ELFManIntent::Shoot;
		if (bHandOpen)
		{
			const FVector Hand = LFDeck::DrawingHand(Man.Feet);
			Figure.HoldGunAt(Hand);
			if (Sim.Player().bStill)
			{
				DrawHandTarget(Hand);
			}
		}
		else
		{
			Figure.HoldGunAtChest();
		}
	}
}

void ALFFightDirector::DrawPreview()
{
	namespace Dir = LFFightDirectorPrivate;

	if (!bFightOn || bRestartHeld || WonBeat >= 0.0f || !Sim.Player().bStill)
	{
		return;
	}

	const FLFShotPlan& Plan = Sim.Preview();
	const int32 Last = Plan.Points.Num() - 1;
	if (!Plan.bValid || Last < 1)
	{
		return;
	}

	TArray<FVector> Drawn = Plan.Points;
	Dir::DrawFromTheGun(GetWorld(), Plan.bBent, Drawn);

	// The world's line batcher is emptied after every frame it is drawn in, so the line is
	// simply drawn again each frame with no lifetime and leaves no trail.
	const bool bEndsInMan = Plan.End == ELFShotEnd::Killed;

	if (Plan.bBent)
	{
		// One curve, never a bounce. Its last quarter is the stretch that reaches him.
		const int32 RedFrom = bEndsInMan ? FMath::Clamp((Last * 3) / 4, 0, Last - 1) : Last;
		if (RedFrom > 0)
		{
			DrawPolyline(TArray<FVector>(Drawn.GetData(), RedFrom + 1), Dir::LineStraight, Dir::LineThickness, 0.0f);
		}
		if (RedFrom < Last)
		{
			DrawPolyline(TArray<FVector>(Drawn.GetData() + RedFrom, Last - RedFrom + 1), Dir::LineKills, Dir::LineThickness, 0.0f);
		}
	}
	else
	{
		TArray<FVector> Stretch;
		Stretch.SetNum(2);
		for (int32 Index = 0; Index < Last; ++Index)
		{
			Stretch[0] = Drawn[Index];
			Stretch[1] = Drawn[Index + 1];
			const FLinearColor& Color = (bEndsInMan && Index == Last - 1) ? Dir::LineKills
				: (Index == 0 ? Dir::LineStraight : Dir::LineBounced);
			DrawPolyline(Stretch, Color, Dir::LineThickness, 0.0f);
		}
		// Every point between the muzzle and the end is a bounce.
		for (int32 Index = 1; Index < Last; ++Index)
		{
			DrawMarker(Drawn[Index], Dir::LineBounced);
		}
	}

	const FLinearColor& EndColor = bEndsInMan ? Dir::LineKills
		: (Plan.End == ELFShotEnd::Disarmed ? Dir::LineDisarms
		: (Plan.Bounces > 0 ? Dir::LineBounced : Dir::LineStraight));
	DrawMarker(Drawn[Last], EndColor);
}

void ALFFightDirector::HandleEvents()
{
	namespace Dir = LFFightDirectorPrivate;

	const TArray<FLFFightEvent> Events = Sim.DrainEvents();
	if (Events.Num() == 0)
	{
		return;
	}

	UWorld* World = GetWorld();
	ALFGameMode* GameMode = World ? World->GetAuthGameMode<ALFGameMode>() : nullptr;
	ALFPlayerCharacter* Player = GameMode ? GameMode->GetLFPlayer() : nullptr;
	ALFPlayerController* Controller = GameMode ? GameMode->GetLFController() : nullptr;
	ULFSessionSubsystem* Session = GameMode ? GameMode->GetSession() : nullptr;

	// The town and the cylinder are re-read once, after everything in this frame has been played back.
	bool bRefresh = false;

	for (const FLFFightEvent& Event : Events)
	{
		switch (Event.Type)
		{
		case ELFFightEventType::WentStill:
		{
			bBreathKillLine = false;
			Dir::LogFight(Session, TEXT("still"), Dir::Fields(LoggedAttempt));
			break;
		}

		case ELFFightEventType::LeftStill:
		{
			// The rules say on the event whether the breath had a clear kill. What was seen frame by
			// frame and the record's own count of held breaths are kept as a second opinion.
			const bool bHadKillLine = Event.bFlag
				|| bBreathKillLine
				|| (Record && Record->BreathsHeldWithKillLine > KillLineBreathsSeen);
			const TSharedRef<FJsonObject> Out = Dir::Fields(LoggedAttempt);
			Out->SetStringField(TEXT("why"), Dir::StillEndWord(Event.StillEnd));
			Out->SetBoolField(TEXT("had_kill_line"), bHadKillLine);
			Dir::LogFight(Session, TEXT("breath_end"), Out);
			bBreathKillLine = false;
			break;
		}

		case ELFFightEventType::Fired:
		{
			{
				TArray<FVector> Seen = Event.Plan.Points;
				Dir::DrawFromTheGun(GetWorld(), Event.Plan.bBent, Seen);
				AddTracer(Seen, Dir::TracerOurs, 5.0f);
			}

			if (MuzzleFlash)
			{
				const FVector Muzzle = Event.Plan.Points.Num() > 0 ? Event.Plan.Points[0]
					: (Player ? Player->GetMuzzleLocation() : GetActorLocation());
				MuzzleFlash->SetWorldLocation(Muzzle);
				MuzzleFlash->SetVisibility(true);
				FlashLeft = Dir::FlashSeconds;
			}
			bRefresh = true;

			const FLFShotRecord& Shot = Event.Shot;
			TArray<TSharedPtr<FJsonValue>> Touched;
			for (const ELFProp Prop : Shot.Touched)
			{
				Touched.Add(MakeShared<FJsonValueString>(FString(Dir::PropWord(Prop))));
			}
			const TSharedRef<FJsonObject> Out = Dir::ManFields(LoggedAttempt, Shot.Man);
			Out->SetNumberField(TEXT("chamber"), Shot.Chamber);
			Out->SetBoolField(TEXT("bent"), Shot.bBent);
			Out->SetNumberField(TEXT("bounces"), Shot.Bounces);
			Out->SetArrayField(TEXT("touched"), MoveTemp(Touched));
			Out->SetStringField(TEXT("end"), Dir::ShotEndWord(Shot.End));
			Out->SetBoolField(TEXT("lamp"), Shot.bPutOutLamp);
			Out->SetBoolField(TEXT("winch"), Shot.bTrippedWinch);
			Dir::LogFight(Session, TEXT("shot"), Out);
			break;
		}

		case ELFFightEventType::DryFire:
		{
			const bool bEmpty = Record && Record->LiveRounds() == 0;
			if (IsBannerFree())
			{
				Say(bEmpty ? TEXT("Empty.") : TEXT("No way round."), 2.0f, 0.6f);
			}
			const TSharedRef<FJsonObject> Out = Dir::Fields(LoggedAttempt);
			Out->SetStringField(TEXT("why"), bEmpty ? TEXT("empty") : TEXT("no_line"));
			Dir::LogFight(Session, TEXT("dry_fire"), Out);
			break;
		}

		case ELFFightEventType::Called:
		{
			if (LFIsManIndex(Event.Man))
			{
				// Haldane's line goes up now, over whatever was waiting: a line about an earlier moment would
				// only run late. If the call lands, what the man does about it follows after a short read;
				// if it does not, the screen says why.
				BannerQueue.Reset();
				BannerHold = 0.0f;
				Say(LFStory::CallOut(LFManAt(Event.Man)), 4.0f, Event.bFlag ? 1.2f : 2.5f, Event.Man);
				if (!Event.bFlag)
				{
					Say(LFStory::ScreenLine(ELFScreenLine::FightCallNotRattled), 4.0f, 1.5f, Event.Man);
				}
			}
			const TSharedRef<FJsonObject> Out = Dir::ManFields(LoggedAttempt, Event.Man);
			Out->SetBoolField(TEXT("backed_down"), Event.bFlag);
			Dir::LogFight(Session, TEXT("call"), Out);
			break;
		}

		case ELFFightEventType::ManRattled:
			Dir::LogFight(Session, TEXT("man_rattled"), Dir::ManFields(LoggedAttempt, Event.Man));
			break;

		case ELFFightEventType::ManSteadied:
			Dir::LogFight(Session, TEXT("man_steadied"), Dir::ManFields(LoggedAttempt, Event.Man));
			break;

		case ELFFightEventType::ManBackedDown:
			if (LFIsManIndex(Event.Man) && Record)
			{
				Say(LFStory::ManBacksDownLine(LFManAt(Event.Man), *Record), 6.0f, 2.0f, Event.Man);
			}
			bRefresh = true;
			Dir::LogFight(Session, TEXT("man_backed_down"), Dir::ManFields(LoggedAttempt, Event.Man));
			break;

		case ELFFightEventType::ManDisarmed:
			if (LFIsManIndex(Event.Man) && Record)
			{
				Say(LFStory::ManDisarmedLine(LFManAt(Event.Man), *Record), 6.0f, 2.0f, Event.Man);
			}
			bRefresh = true;
			Dir::LogFight(Session, TEXT("man_disarmed"), Dir::ManFields(LoggedAttempt, Event.Man));
			break;

		case ELFFightEventType::ManKilled:
			// Nothing is said, and nothing already said may go on naming him. The casing on the cylinder takes his name.
			UnsayMan(Event.Man);
			bRefresh = true;
			Dir::LogFight(Session, TEXT("man_killed"), Dir::ManFields(LoggedAttempt, Event.Man));
			break;

		case ELFFightEventType::ManGone:
			Dir::LogFight(Session, TEXT("man_gone"), Dir::ManFields(LoggedAttempt, Event.Man));
			break;

		case ELFFightEventType::LampOut:
			Say(LFStory::ScreenLine(ELFScreenLine::LampOut), 6.0f, 1.8f);
			bRefresh = true;
			Dir::LogFight(Session, TEXT("lamp_out"), Dir::Fields(LoggedAttempt));
			break;

		case ELFFightEventType::WinchTripped:
			Say(TEXT("The winch lets go. The chain runs out."), 6.0f, 2.0f);
			bRefresh = true;
			Dir::LogFight(Session, TEXT("winch_tripped"), Dir::Fields(LoggedAttempt));
			break;

		case ELFFightEventType::ManFired:
		{
			// A shot that landed is drawn to Haldane. One that did not is drawn only as far as the cover that stopped it.
			TArray<FVector> Line;
			Line.Add(Event.From);
			Line.Add(Event.bFlag ? Event.To : Dir::WhereShotStops(Sim.Scene(), Event.From, Event.To));
			AddTracer(Line, Dir::TracerTheirs, 3.0f);
			const TSharedRef<FJsonObject> Out = Dir::ManFields(LoggedAttempt, Event.Man);
			Out->SetBoolField(TEXT("hit"), Event.bFlag);
			Dir::LogFight(Session, TEXT("man_fired"), Out);
			break;
		}

		case ELFFightEventType::ManHeldFire:
			Dir::LogFight(Session, TEXT("man_held_fire"), Dir::ManFields(LoggedAttempt, Event.Man));
			break;

		case ELFFightEventType::PlayerHit:
		{
			// The red flash always shows. The word gives way to a line that is still being read.
			if (IsBannerFree())
			{
				Say(TEXT("Hit."), 2.0f, 0.8f);
			}
			if (Controller)
			{
				Controller->FlashHurt();
			}
			const TSharedRef<FJsonObject> Out = Dir::Fields(LoggedAttempt);
			Out->SetNumberField(TEXT("hits"), Event.Count);
			Dir::LogFight(Session, TEXT("player_hit"), Out);
			break;
		}

		case ELFFightEventType::RestartPending:
		{
			// The reason, told both by the event and by the record: stuck unless the third hit has landed.
			const bool bStuck = Event.Count == 1 || (Record && Record->HitsTaken <= LFTuning::HitsSurvived);
			SayNow(LFStory::ScreenLine(bStuck ? ELFScreenLine::FightRestartStuck : ELFScreenLine::FightRestartHit), 5.0f, 2.0f);

			// A fade through black takes its own length to go dark and the same to clear. Start it
			// late in the beat, so the dark falls as the fight starts over rather than before.
			RestartFadeIn = FMath::Max(0.0f, LFTuning::StuckRestartSeconds - Dir::RestartFadeSeconds);

			const TSharedRef<FJsonObject> Out = Dir::Fields(LoggedAttempt);
			Out->SetStringField(TEXT("reason"), bStuck ? TEXT("stuck") : TEXT("third_hit"));
			Dir::LogFight(Session, TEXT("fight_restart"), Out);
			break;
		}

		case ELFFightEventType::Restarted:
		{
			LoggedAttempt = Sim.Attempt();
			RestartFadeIn = -1.0f;
			bBreathKillLine = false;
			Tracers.Reset();

			const TSharedRef<FJsonObject> Out = Dir::Fields(LoggedAttempt);
			Out->SetBoolField(TEXT("restart"), true);
			Dir::LogFight(Session, TEXT("fight_begin"), Out);

			if (!Controller || Controller->Hud().FadeAlpha >= Dir::DarkEnough)
			{
				ApplyRestart();
			}
			else
			{
				// The screen is not dark. Leave everything as the last try left it, fade, and change it in the dark.
				bRestartHeld = true;
				RestartHeldFor = 0.0f;
				const TWeakObjectPtr<ALFFightDirector> WeakThis(this);
				Controller->FadeThrough(FLinearColor::Black, Dir::RestartFadeSeconds, [WeakThis]()
				{
					ALFFightDirector* Director = WeakThis.Get();
					if (Director && Director->bRestartHeld)
					{
						Director->ApplyRestart();
					}
				});
			}
			break;
		}

		case ELFFightEventType::Won:
		{
			RestartFadeIn = -1.0f;
			if (Controller)
			{
				Controller->SetHint(FString());
			}
			WonBeat = Dir::WonBeatSeconds;
			WonWaited = 0.0f;

			const TSharedRef<FJsonObject> Out = Dir::Fields(LoggedAttempt);
			if (Record)
			{
				Out->SetNumberField(TEXT("live_rounds"), Record->LiveRounds());
				Out->SetNumberField(TEXT("men_dead"), Record->MenDead());
			}
			Dir::LogFight(Session, TEXT("fight_won"), Out);
			break;
		}

		default:
			break;
		}
	}

	if (bRefresh && GameMode)
	{
		GameMode->RefreshWorld();
	}
}

void ALFFightDirector::UpdateHud()
{
	namespace Dir = LFFightDirectorPrivate;

	UWorld* World = GetWorld();
	ALFGameMode* GameMode = World ? World->GetAuthGameMode<ALFGameMode>() : nullptr;
	ALFPlayerController* Controller = GameMode ? GameMode->GetLFController() : nullptr;
	if (!Controller)
	{
		return;
	}

	// Only the fight's own fields. The cylinder, the banner and the rest belong to others.
	FLFHudModel& Hud = Controller->Hud();

	if (!bFightOn)
	{
		Hud.bInFight = false;
		Hud.bStill = false;
		Hud.Breath01 = 1.0f;
		Hud.Recovery01 = 0.0f;
		Hud.Hits = 0;
		Hud.AimedName.Reset();
		Hud.bCanCall = false;
		Hud.CallHint.Reset();
		Hud.bCanBend = false;
		Hud.bBending = false;
		Hud.bLineValid = true;
		Hud.bShowCrosshair = false;
		Hud.ManWords.Reset();
		return;
	}

	const FLFPlayerFightState& Breath = Sim.Player();
	const bool bStill = Breath.bStill && WonBeat < 0.0f;
	const int32 Aimed = Sim.AimedMan();
	const bool bKnownManAimed = bStill && Record && LFIsManIndex(Aimed) && Record->bSecretKnown[Aimed]
		&& !Record->IsForgotten(LFManAt(Aimed));

	Hud.bInFight = true;
	Hud.bShowCrosshair = true;
	Hud.bStill = bStill;
	Hud.Breath01 = FMath::Clamp(Breath.BreathLeft / LFTuning::BreathSeconds, 0.0f, 1.0f);
	Hud.Recovery01 = FMath::Clamp(Breath.RecoveryLeft / LFTuning::BreathRecoverySeconds, 0.0f, 1.0f);
	Hud.Hits = Record ? Record->HitsTaken : 0;
	if (bKnownManAimed)
	{
		Hud.AimedName = LFStory::ManName(LFManAt(Aimed));
	}
	else
	{
		Hud.AimedName.Reset();
	}
	// The call is lit only when it would back the man down: he is known, and he is rattled.
	// The rules still take a call at a steady man; it does nothing, and the reason is on the screen first.
	Hud.bCanCall = bStill && Sim.CanCall() && LFIsManIndex(Aimed) && Sim.Man(Aimed).State == ELFManState::Rattled;
	if (!bStill || Hud.bCanCall)
	{
		Hud.CallHint.Reset();
	}
	else if (!LFIsManIndex(Aimed))
	{
		Hud.CallHint = Dir::CallHintNoMan;
	}
	else if (!bKnownManAimed)
	{
		Hud.CallHint = LFStory::ScreenLine(ELFScreenLine::CallHintNotKnown);
	}
	else
	{
		Hud.CallHint = LFStory::ScreenLine(ELFScreenLine::CallHintNotRattled);
	}
	Hud.bCanBend = bStill && Sim.CanBend();
	// Bending means the key is down on a man it can work on, whether or not a curve is clear.
	Hud.bBending = bKnownManAimed && bBendHeld;
	Hud.bLineValid = !bStill || Sim.Preview().bValid;

	// The standing line says what the keys do right now: how to go still, or, while still, what can be done with it.
	if (WonBeat < 0.0f)
	{
		Controller->SetHint(LFStory::ScreenLine(bStill ? ELFScreenLine::FightHowToFire : ELFScreenLine::FightHowToStill));
	}

	// The words over the men's heads, while the player is still: where each man's head is on the
	// screen, and the rules' word for him, with his first name in front once his secret is known.
	// The screen draws them at one size however far off he is.
	Hud.ManWords.SetNum(LFManCount);
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		FLFHudManWord& Shown = Hud.ManWords[Index];
		Shown.bShown = false;

		const FLFManSim& Man = Sim.Man(Index);
		// A man the town has forgotten gets no word and no name, whatever the rules hand back.
		const bool bForgotten = Man.State == ELFManState::Down || (Record && Record->IsForgotten(LFManAt(Index)));
		const TCHAR* Word = (bStill && !bRestartHeld && !bForgotten) ? Sim.ManWord(Index) : nullptr;
		if (!Word || !*Word)
		{
			Shown.Text.Reset();
			continue;
		}

		const double Top = Man.IsCrouched() ? LFDeck::BodyCrouched.Z : LFDeck::BodyStanding.Z;
		FVector2D OnScreen = FVector2D::ZeroVector;
		if (!Controller->ProjectWorldLocationToScreen(Man.Feet + FVector(0.0, 0.0, Top + Dir::WordAboveHead), OnScreen))
		{
			// Behind the view.
			continue;
		}

		const bool bKnown = Record && Record->bSecretKnown[Index];
		Shown.Screen = OnScreen;
		Shown.Text = bKnown
			? FString::Printf(TEXT("%s - %s"), LFStory::ManFirstName(LFManAt(Index)), Word)
			: FString(Word);
		Shown.bRattled = Man.State == ELFManState::Rattled;
		Shown.bShown = true;
	}
}

void ALFFightDirector::DrawPolyline(const TArray<FVector>& Points, const FLinearColor& Color, float Thickness, float LifeTime)
{
	namespace Dir = LFFightDirectorPrivate;

	// The foreground batcher draws over the world, so the line is read through cover:
	// going still is for seeing where the round goes, all the way.
	UWorld* World = GetWorld();
	ULineBatchComponent* Batcher = World ? World->GetLineBatcher(UWorld::ELineBatcherType::Foreground) : nullptr;
	FVector Eye = FVector::ZeroVector;
	double Unit = 0.0;
	if (!Batcher || !Dir::ReadEye(World, Eye, Unit))
	{
		return;
	}

	// The batcher's thickness is in world units: one value would be a slab by the eye and a hair
	// across the deck. So a stretch is drawn in short pieces, each as thick as its distance asks for,
	// and the line holds one width on screen.
	for (int32 Index = 0; Index + 1 < Points.Num(); ++Index)
	{
		const FVector From = Points[Index];
		const double Length = FVector::Dist(From, Points[Index + 1]);
		if (Length < 0.01)
		{
			continue;
		}
		const FVector Along = (Points[Index + 1] - From) / Length;
		double At = 0.0;
		for (int32 Piece = 0; Piece < 600 && At < Length; ++Piece)
		{
			const FVector PieceStart = From + Along * At;
			const double Step = FMath::Clamp(FVector::Dist(Eye, PieceStart) * 0.2, 12.0, 400.0);
			const double To = FMath::Min(At + Step, Length);
			const FVector Middle = From + Along * ((At + To) * 0.5);
			const double Away = FMath::Max(FVector::Dist(Eye, Middle), Dir::NearestSized);
			Batcher->DrawLine(PieceStart, From + Along * To, Color, SDPG_Foreground, static_cast<float>(Thickness * Unit * Away), LifeTime);
			At = To;
		}
	}
}

void ALFFightDirector::DrawMarker(const FVector& At, const FLinearColor& Color)
{
	namespace Dir = LFFightDirectorPrivate;

	UWorld* World = GetWorld();
	ULineBatchComponent* Batcher = World ? World->GetLineBatcher(UWorld::ELineBatcherType::Foreground) : nullptr;
	FVector Eye = FVector::ZeroVector;
	double Unit = 0.0;
	if (!Batcher || !Dir::ReadEye(World, Eye, Unit))
	{
		return;
	}

	// A small cross that keeps its size on screen wherever on the deck it lands.
	const double Away = FMath::Max(FVector::Dist(Eye, At), Dir::NearestSized);
	const double Arm = Dir::MarkerArm * Unit * Away;
	const float Wide = static_cast<float>(Dir::MarkerThickness * Unit * Away);
	const FVector Arms[3] = { FVector(Arm, 0.0, 0.0), FVector(0.0, Arm, 0.0), FVector(0.0, 0.0, Arm) };
	for (const FVector& Each : Arms)
	{
		Batcher->DrawLine(At - Each, At + Each, Color, SDPG_Foreground, Wide, 0.0f);
	}
}

void ALFFightDirector::DrawHandTarget(const FVector& At)
{
	namespace Dir = LFFightDirectorPrivate;

	UWorld* World = GetWorld();
	ULineBatchComponent* Batcher = World ? World->GetLineBatcher(UWorld::ELineBatcherType::Foreground) : nullptr;
	FVector Eye = FVector::ZeroVector;
	double Unit = 0.0;
	if (!Batcher || !Dir::ReadEye(World, Eye, Unit))
	{
		return;
	}

	// A ring turned to the view, as big as the hand the rules test or bigger if that would be too
	// small to see, with the cross in it: the colour is the one the line's end takes when it disarms.
	const double Away = FMath::Max(FVector::Dist(Eye, At), Dir::NearestSized);
	const double Radius = FMath::Max(LFDeck::HandRadius, Dir::HandRingLeast * Unit * Away);
	const float Wide = static_cast<float>(Dir::MarkerThickness * Unit * Away);
	const FVector ToEye = (Eye - At).GetSafeNormal();
	FVector Across = FVector::CrossProduct(FVector::UpVector, ToEye).GetSafeNormal();
	if (Across.IsZero())
	{
		// Seen from straight above or below: any level direction will do.
		Across = FVector::RightVector;
	}
	const FVector Upward = FVector::CrossProduct(ToEye, Across);
	FVector Before = At + Across * Radius;
	for (int32 Side = 1; Side <= Dir::HandRingSides; ++Side)
	{
		const double Angle = 2.0 * UE_DOUBLE_PI * Side / Dir::HandRingSides;
		const FVector Next = At + (Across * FMath::Cos(Angle) + Upward * FMath::Sin(Angle)) * Radius;
		Batcher->DrawLine(Before, Next, Dir::LineDisarms, SDPG_Foreground, Wide, 0.0f);
		Before = Next;
	}
	DrawMarker(At, Dir::LineDisarms);
}

void ALFFightDirector::AddTracer(const TArray<FVector>& Points, const FLinearColor& Color, float Thickness)
{
	namespace Dir = LFFightDirectorPrivate;

	if (Points.Num() < 2)
	{
		return;
	}
	if (Tracers.Num() >= Dir::MaxTracers)
	{
		Tracers.RemoveAt(0);
	}
	FLFFightTracer& Tracer = Tracers.AddDefaulted_GetRef();
	Tracer.Points = Points;
	Tracer.Color = Color;
	Tracer.Thickness = Thickness;
	Tracer.Seconds = Dir::TracerSeconds;
	Tracer.SecondsLeft = Dir::TracerSeconds;
}

void ALFFightDirector::DrawTracers(float GameSeconds)
{
	for (int32 Index = Tracers.Num() - 1; Index >= 0; --Index)
	{
		FLFFightTracer& Tracer = Tracers[Index];

		// Drawn before it is aged, so even a tracer shorter than a frame is seen once.
		const float Left01 = Tracer.Seconds > 0.0f ? FMath::Clamp(Tracer.SecondsLeft / Tracer.Seconds, 0.0f, 1.0f) : 0.0f;
		FLinearColor Color = Tracer.Color * Left01;
		Color.A = Left01;
		DrawPolyline(Tracer.Points, Color, Tracer.Thickness, 0.0f);

		Tracer.SecondsLeft -= GameSeconds;
		if (Tracer.SecondsLeft <= 0.0f)
		{
			Tracers.RemoveAt(Index);
		}
	}
}

void ALFFightDirector::Say(const FString& Text, float Seconds, float Hold, int32 NamedMan)
{
	namespace Dir = LFFightDirectorPrivate;

	if (Text.IsEmpty())
	{
		return;
	}
	if (BannerQueue.Num() >= Dir::MaxBannersWaiting)
	{
		BannerQueue.RemoveAt(0);
	}
	FLFFightBanner& Banner = BannerQueue.AddDefaulted_GetRef();
	Banner.Text = Text;
	Banner.Seconds = Seconds;
	Banner.Hold = Hold;
	Banner.Man = NamedMan;
}

void ALFFightDirector::SayNow(const FString& Text, float Seconds, float Hold)
{
	BannerQueue.Reset();
	BannerHold = 0.0f;
	Say(Text, Seconds, Hold);
}

void ALFFightDirector::UnsayMan(int32 Man)
{
	if (!LFIsManIndex(Man))
	{
		return;
	}

	BannerQueue.RemoveAll([Man](const FLFFightBanner& Banner) { return Banner.Man == Man; });

	if (ShownBannerMan == Man && ShownBannerLeft > 0.0f)
	{
		UWorld* World = GetWorld();
		ALFGameMode* GameMode = World ? World->GetAuthGameMode<ALFGameMode>() : nullptr;
		if (ALFPlayerController* Controller = GameMode ? GameMode->GetLFController() : nullptr)
		{
			Controller->Announce(FString(), 0.0f);
		}
		BannerHold = 0.0f;
	}
	if (ShownBannerMan == Man)
	{
		ShownBannerMan = -1;
		ShownBannerLeft = 0.0f;
	}
}

void ALFFightDirector::ShowBanners(float RealSeconds)
{
	ShownBannerLeft = FMath::Max(0.0f, ShownBannerLeft - RealSeconds);
	BannerHold = FMath::Max(0.0f, BannerHold - RealSeconds);
	if (BannerHold > 0.0f || BannerQueue.Num() == 0)
	{
		return;
	}

	UWorld* World = GetWorld();
	ALFGameMode* GameMode = World ? World->GetAuthGameMode<ALFGameMode>() : nullptr;
	ALFPlayerController* Controller = GameMode ? GameMode->GetLFController() : nullptr;

	const FLFFightBanner Next = BannerQueue[0];
	BannerQueue.RemoveAt(0);
	BannerHold = Next.Hold;
	ShownBannerMan = Next.Man;
	ShownBannerLeft = Next.Seconds;
	if (Controller)
	{
		Controller->Announce(Next.Text, Next.Seconds);
	}
}

void ALFFightDirector::ApplyRestart()
{
	bRestartHeld = false;
	RestartHeldFor = 0.0f;

	UWorld* World = GetWorld();
	ALFGameMode* GameMode = World ? World->GetAuthGameMode<ALFGameMode>() : nullptr;
	if (ALFPlayerCharacter* Player = GameMode ? GameMode->GetLFPlayer() : nullptr)
	{
		Player->PlaceAt(LFDeck::PlayerStartFeet(), LFDeck::PlayerStartYaw());
	}
	if (GameMode)
	{
		// The lamp is lit again and the cylinder is full.
		GameMode->RefreshWorld();
	}
	UpdateMen();
}

void ALFFightDirector::EndFight()
{
	WonBeat = -1.0f;
	WonWaited = 0.0f;
	bFightOn = false;
	RestartFadeIn = -1.0f;
	bRestartHeld = false;
	BannerQueue.Reset();
	BannerHold = 0.0f;

	// The men who lived are the town's to show from here on. The dead are gone.
	for (FLFFigure& Figure : Men)
	{
		Figure.SetVisible(false);
	}
	UpdateHud();

	UWorld* World = GetWorld();
	ALFGameMode* GameMode = World ? World->GetAuthGameMode<ALFGameMode>() : nullptr;
	if (ALFPlayerCharacter* Player = GameMode ? GameMode->GetLFPlayer() : nullptr)
	{
		Player->SetGunDrawn(false);
	}
	if (GameMode)
	{
		GameMode->OnFightWon();
	}
}
