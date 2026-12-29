#include "Rules/LFFightSim.h"

#include "Rules/LFTuning.h"

/**
 * The order of one tick, because it decides what "the line you drew" means:
 *
 * 1. The player. Stillness starts or ends on this tick's keys. If the player is still, the line
 *    is worked out against the deck as the last tick left it (which is what is on screen) with
 *    this tick's aim, and a shot or a call is decided from exactly that line.
 * 2. The men, on their own clocks: slowed if the player is still after step 1, full speed if not.
 *    So the tick a shot is let go on already runs at full speed.
 * 3. The table of shapes is rebuilt, the line is worked out again for drawing, and the fight
 *    checks whether it is won or has to start over.
 *
 * Choices this file makes where the header leaves room:
 *
 * - A held still key goes still again by itself the moment the wait is over. Nothing has to be
 *   let go and pressed again.
 * - During the beat before a restart the deck holds still: nobody moves and nobody fires.
 * - Once the fight is won the record is closed and no key does anything, but a man who was
 *   walking off keeps walking, at full speed, until he is gone. The game clears the deck itself.
 * - A man's shot that cover stops is reported as far as the thing that stopped it, so the game
 *   never draws it through a crate.
 */
namespace LFFightSimPrivate
{
	/** A fresh hide: one roll, anywhere from the shortest hide to the longest. */
	float RollHide(const FRandomStream& Rolls)
	{
		return LFTuning::HideMinSeconds + (LFTuning::HideMaxSeconds - LFTuning::HideMinSeconds) * Rolls.FRand();
	}

	/** Walks Feet toward Target by at most Step cm. True once he is standing on it. */
	bool StepToward(FVector& Feet, const FVector& Target, double Step)
	{
		const FVector Span = Target - Feet;
		const double Distance = Span.Size();
		if (Distance <= Step || Distance < UE_DOUBLE_KINDA_SMALL_NUMBER)
		{
			Feet = Target;
			return true;
		}

		Feet += Span * (Step / Distance);
		return false;
	}

	/** He has no gun any more: he walks to the head of the gangway, then down it. */
	void SendOff(FLFManSim& Him)
	{
		Him.State = ELFManState::Leaving;
		Him.Intent = ELFManIntent::None;
		Him.TimeLeft = 0.0f;
		Him.RattledLeft = 0.0f;
		Him.bFiredThisLean = false;
		Him.bArmed = false;
		Him.bMoving = true;
		Him.MoveTo = LFDeck::GangwayTop();
	}

	/** Back behind the cover he is at, with a fresh wait before he shows himself again. */
	void GoToGround(FLFManSim& Him, const FRandomStream& Rolls)
	{
		Him.State = ELFManState::Hiding;
		Him.Intent = ELFManIntent::None;
		Him.bMoving = false;
		Him.bFiredThisLean = false;
		Him.TimeLeft = RollHide(Rolls);
	}

	/**
	 * Where a man's shot from From at To stops: at the first solid or metal thing on the line,
	 * or at To if nothing stops it. Glass, men and gun hands do not stop it.
	 */
	FVector ShotStop(const FLFShotScene& Scene, const FVector& From, const FVector& To)
	{
		TArray<int32> PassedThrough;
		FLFSceneHit Met;
		while (Scene.Trace(From, To, Met, PassedThrough))
		{
			if (Met.Surface == ELFSurface::Solid || Met.Surface == ELFSurface::Metal)
			{
				return Met.Point;
			}
			PassedThrough.Add(Met.ShapeIndex);
		}
		return To;
	}
}

void FLFFightSim::Begin(FLFNightRecord& InRecord, int32 InSeed, FLFCombatSettings InSettings)
{
	Combat = InSettings;
	Record = &InRecord;
	Seed = InSeed;
	Random.Initialize(Seed);

	bWon = false;
	RestartLeft = 0.0f;
	RestartReason = 0;
	Events.Reset();

	PlayerState = FLFPlayerFightState();
	PlayerState.BreathLeft = Combat.Breath();
	ResetMen();
	RebuildScene();
}

void FLFFightSim::Tick(float RealDeltaSeconds, const FLFFightInput& Input)
{
	if (Record == nullptr)
	{
		return;
	}

	const float RealDelta = FMath::Max(RealDeltaSeconds, 0.0f);

	// Won: the record is closed and the keys are dead. Only the men already walking off still
	// move, at full speed, so the last man is seen to leave. Walking off touches no record.
	if (bWon)
	{
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			if (Men[Index].State == ELFManState::Leaving)
			{
				TickMan(Men[Index], RealDelta, Input);
			}
		}
		return;
	}

	// The beat before the fight starts over. The deck holds still and no key does anything.
	if (RestartLeft > 0.0f)
	{
		RestartLeft -= RealDelta;
		if (RestartLeft <= 0.0f)
		{
			RestartLeft = 0.0f;
			RestartReason = 0;

			Record->RestartFight();
			Random.Initialize(Seed + Record->FightAttempts);

			ResetMen();
			PlayerState = FLFPlayerFightState();
			PlayerState.BreathLeft = Combat.Breath();
			RebuildScene();

			Emit(ELFFightEventType::Restarted).Count = Record->FightAttempts;
		}
		return;
	}

	// 1. The player, against the deck as it stands on screen.
	TickPlayer(RealDelta, Input);

	// 2. The men, slowed only if the player is still now.
	if (!bWon && RestartLeft <= 0.0f)
	{
		const float GameDelta = RealDelta * TimeScale();
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			TickMan(Men[Index], GameDelta, Input);
			if (RestartLeft > 0.0f)
			{
				// The third hit landed. Nobody else gets a turn.
				break;
			}
		}
	}

	// 3. What a round can meet now, the line to draw, and whether the fight is over.
	RebuildScene();

	if (!bWon && RestartLeft <= 0.0f)
	{
		if (PlayerState.bStill)
		{
			UpdateAim(Input);
		}
		CheckEnd();
	}
}

float FLFFightSim::TimeScale() const
{
	return PlayerState.bStill ? Combat.Scale() : 1.0f;
}

bool FLFFightSim::CanCall() const
{
	return Record != nullptr
		&& PlayerState.bStill
		&& LFIsManIndex(AimedManIndex)
		&& Men[AimedManIndex].IsInFight()
		&& Record->bSecretKnown[AimedManIndex];
}

bool FLFFightSim::IsAnyoneLeaving() const
{
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		if (Men[Index].State == ELFManState::Leaving)
		{
			return true;
		}
	}
	return false;
}

bool FLFFightSim::CanBend() const
{
	return CanCall() && Curve.bValid;
}

void FLFFightSim::SetAccessibility(bool bToggle, bool bExtended)
{
	if (Combat.bToggle != bToggle)
	{
		Combat.bToggle = bToggle;
		bToggleOn = bToggle && PlayerState.bStill;
	}
	if (Combat.bExtended != bExtended)
	{
		// Switching lengths preserves the fraction left. Cycling the setting cannot refill a breath.
		const float Portion = PlayerState.BreathLeft / Combat.Breath();
		Combat.bExtended = bExtended;
		PlayerState.BreathLeft = Portion * Combat.Breath();
	}
}

const TCHAR* FLFFightSim::ManWord(int32 Index) const
{
	if (!LFIsManIndex(Index))
	{
		return TEXT("");
	}

	const FLFManSim& Him = Men[Index];
	switch (Him.State)
	{
	case ELFManState::Hiding:
		return TEXT("waiting");
	case ELFManState::Telegraphing:
		return Him.Intent == ELFManIntent::Run ? TEXT("eyeing the rail") : TEXT("drawing");
	case ELFManState::LeanedOut:
		// Leaned out with his gun up. Not "drawing": his hand can no longer be hit.
		return TEXT("aiming");
	case ELFManState::Running:
		return TEXT("eyeing the rail");
	case ELFManState::Rattled:
		return TEXT("rattled");
	case ELFManState::Leaving:
	case ELFManState::Gone:
	case ELFManState::Down:
		return TEXT("");
	}
	return TEXT("");
}

TArray<FLFFightEvent> FLFFightSim::DrainEvents()
{
	TArray<FLFFightEvent> Drained = MoveTemp(Events);
	Events.Reset();
	return Drained;
}

int32 FLFFightSim::Attempt() const
{
	return Record != nullptr ? Record->FightAttempts : 0;
}

void FLFFightSim::ResetMen()
{
	ResetAim();
	bStillKeyDown = false;
	CallsSinceWarning = 0;
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		FLFManSim Fresh;
		Fresh.Who = LFManAt(Index);
		Fresh.State = ELFManState::Hiding;
		Fresh.Intent = ELFManIntent::None;
		Fresh.TimeLeft = LFTuning::HideMaxSeconds;
		if (Combat.bEarlyDraw)
		{
			// Offer a bank off the winch even to someone who goes still immediately.
			if (Fresh.Who == ELFMan::Teague)
			{
				Fresh.State = ELFManState::Telegraphing;
				Fresh.Intent = ELFManIntent::Shoot;
				Fresh.TimeLeft = LFTuning::FirstDrawSeconds;
			}
			else
			{
				Fresh.TimeLeft -= (LFManCount - 1 - Index) * LFTuning::OpeningStagger;
			}
		}
		Fresh.Cover = 0;
		Fresh.Feet = LFDeck::Lane(Fresh.Who).Covers[0].Feet;
		Fresh.MoveTo = Fresh.Feet;
		Men[Index] = Fresh;
	}
}

void FLFFightSim::RebuildScene()
{
	CurrentScene.Shapes = LFDeck::StaticShapes();

	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		const FLFManSim& Him = Men[Index];
		if (!Him.IsInFight())
		{
			// Walking off, gone or down: nothing of him can be hit.
			continue;
		}

		const FVector& BodySize = Him.IsCrouched() ? LFDeck::BodyCrouched : LFDeck::BodyStanding;
		FLFShape Body = FLFShape::Box(Him.Feet + FVector(0.0, 0.0, BodySize.Z * 0.5), BodySize, ELFSurface::Man, ELFProp::None);
		Body.Man = Index;
		CurrentScene.Add(Body);

		// The hand is always in the table, and only switched on while he draws.
		FLFShape Hand = FLFShape::Sphere(LFDeck::DrawingHand(Him.Feet), LFDeck::HandRadius, ELFSurface::GunHand, ELFProp::None);
		Hand.Man = Index;
		Hand.bEnabled = Him.State == ELFManState::Telegraphing && Him.Intent == ELFManIntent::Shoot && Him.bArmed;
		CurrentScene.Add(Hand);
	}
}

void FLFFightSim::ResetAim()
{
	Assist.Reset();
	PreviewPlan = FLFShotPlan();
	Curve = FLFShotPlan();
	AimedManIndex = -1;
	bAssisted = false;
	bSelectionLost = false;
	bToggleOn = false;
	Trace = FLFBreathTrace();
}

void FLFFightSim::UpdateAim(const FLFFightInput& Input)
{
	if (Record == nullptr || !PlayerState.bStill)
	{
		return;
	}

	FVector AimDirection = Input.AimDirection.GetSafeNormal();
	if (AimDirection.IsZero())
	{
		AimDirection = FVector::ForwardVector;
	}

	// The aim point is where the camera looks: the first thing its ray meets, or its far end.
	const FVector FarEnd = Input.AimOrigin + AimDirection * LFTuning::MaxSegmentLength;
	FLFSceneHit Looked;
	const FVector AimPoint = CurrentScene.Trace(Input.AimOrigin, FarEnd, Looked) ? Looked.Point : FarEnd;

	FLFShotPlan Straight = LFShotSolver::SolveStraight(CurrentScene, Input.Muzzle, AimPoint);

	// Who a call or a bend would go to: the man nearest the aim, cover or not.
	FVector Chests[LFManCount];
	bool Eligible[LFManCount];
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		Chests[Index] = Men[Index].Chest();
		Eligible[Index] = Men[Index].IsInFight();
	}
	AimedManIndex = LFShotSolver::PickAimedMan(
		Input.AimOrigin, AimDirection,
		TConstArrayView<FVector>(Chests, LFManCount),
		TConstArrayView<bool>(Eligible, LFManCount),
		Combat.Cone());

	// A bullet only bends to a man whose secret is known.
	const bool bKnown = LFIsManIndex(AimedManIndex) && Record->bSecretKnown[AimedManIndex];
	Curve = FLFShotPlan();
	if (bKnown)
	{
		Curve = LFShotSolver::SolveBend(CurrentScene, Input.Muzzle, AimedManIndex, Men[AimedManIndex].Chest());
	}

	// Clear the latch before finding the next candidate. Otherwise a free line
	// could fire for one frame before the hand is acquired again.
	if (bSelectionLost && FVector::DotProduct(LostDirection, AimDirection)
		< FMath::Cos(FMath::DegreesToRadians(LFTuning::ReselectDegrees)))
	{
		bSelectionLost = false;
	}
	const bool bBending = Input.bBendHeld && bKnown;
	const bool bLive = Record->LiveRounds() > 0;
	bool bNewAssist = false;
	if (Combat.bAssist && bLive && !bBending && !bSelectionLost)
	{
		bNewAssist = Assist.TryAssist(CurrentScene, Input.AimOrigin, AimDirection, Input.Muzzle, Straight, !Record->bLampOut);
	}
	else
	{
		Assist.Reset();
	}

	// Keep the old counter for comparisons, and record what was actually selected separately.
	PlayerState.bBreathHadKillLine |= bLive && (Straight.End == ELFShotEnd::Killed || Curve.bValid);
	Trace.bBendAvailable |= bLive && Curve.bValid;
	Trace.bBendSelected |= bLive && bBending && Curve.bValid;

	FLFShotPlan Next = bBending ? FLFShotPlan(Curve) : MoveTemp(Straight);
	const bool bChanged = PreviewPlan.End != Next.End || PreviewPlan.Man != Next.Man;
	const bool bWasHand = PreviewPlan.End == ELFShotEnd::Disarmed;
	const bool bWasWarning = (PreviewPlan.bThroughLamp && !Record->bLampOut)
		|| (PreviewPlan.bHitsWinch && !Record->bWinchTripped);
	const bool bLostRoute = (bWasHand && bChanged)
		|| (bAssisted && bChanged && Next.End == ELFShotEnd::Killed)
		|| (bAssisted && PreviewPlan.Man >= 0 && Next.Man >= 0 && PreviewPlan.Man != Next.Man);
	const bool bUnsafe = bWasWarning && PreviewPlan.End == ELFShotEnd::Nothing && Next.End == ELFShotEnd::Killed;
	const bool bBendSwitched = PreviewPlan.bBent && Input.bBendHeld && PreviewPlan.Man != Next.Man;

	// Keep a vanished hand or changed target from becoming an unintended kill. A fresh
	// direction is required after a loss. No key is queued while the line is absent.
	if (!Combat.bClassic && !bSelectionLost && PreviewPlan.bValid &&
		((!bBending && (bLostRoute || bUnsafe)) || bBendSwitched))
	{
		bSelectionLost = true;
		Trace.bLostSelection = true;
		LostDirection = AimDirection;
		Assist.Reset();
	}
	if (bSelectionLost)
	{
		PreviewPlan = FLFShotPlan();
		bAssisted = false;
		return;
	}

	PreviewPlan = MoveTemp(Next);
	bAssisted = bNewAssist;
	Trace.bHadAssistance |= bAssisted;
	Trace.bAssisted = bAssisted;
	Trace.bLive = bLive && PreviewPlan.bValid;
	Trace.End = PreviewPlan.End;
	Trace.Man = PreviewPlan.Man;
	Trace.Surface = PreviewPlan.Touched.IsEmpty() ? ELFProp::None : PreviewPlan.Touched[0];
}

void FLFFightSim::Decline(ELFRefusal Why)
{
	if (!Combat.bClassic) Emit(ELFFightEventType::InputDeclined, AimedManIndex).Reason = Why;
}

void FLFFightSim::TickPlayer(float RealDeltaSeconds, const FLFFightInput& Input)
{
	// The wait before the next breath runs in real time, still key or not.
	if (PlayerState.RecoveryLeft > 0.0f)
	{
		PlayerState.RecoveryLeft = FMath::Max(PlayerState.RecoveryLeft - RealDeltaSeconds, 0.0f);
	}

	if (Combat.bToggle && Input.bStillHeld && !bStillKeyDown && !Input.bMoving)
	{
		bToggleOn = !bToggleOn;
	}
	bStillKeyDown = Input.bStillHeld;
	const bool bRequested = Combat.bToggle ? bToggleOn : Input.bStillHeld;
	if (Input.bMoving) bToggleOn = false;

	if (PlayerState.bStill)
	{
		if (!bRequested)
		{
			EndStill(ELFStillEnd::LetGo);
		}
		else if (Input.bMoving)
		{
			EndStill(ELFStillEnd::Moved);
		}
	}
	else if (bRequested && !Input.bMoving && PlayerState.RecoveryLeft <= 0.0f)
	{
		PlayerState.bStill = true;
		PlayerState.BreathLeft = Combat.Breath();
		PlayerState.bBreathHadKillLine = false;
		FLFFightEvent& Started = Emit(ELFFightEventType::WentStill);
		for (const FLFManSim& Him : Men)
		{
			if (Him.State == ELFManState::Rattled && Record->bSecretKnown[LFIndex(Him.Who)])
			{
				++Started.Listeners;
			}
		}
	}

	if (!PlayerState.bStill)
	{
		if (Input.bCallPressed)
		{
			Decline(PlayerState.RecoveryLeft > 0.f ? ELFRefusal::Recovering : ELFRefusal::NotStill);
		}
		return;
	}

	// A click can arrive in the same input frame as a mouse move or Shift. Confirm
	// the visible outcome, never an unseen replacement. Panning itself stays free.
	const int32 ShownMan = AimedManIndex;
	const bool bCheckTrigger = Input.bFirePressed && !Combat.bClassic;
	const bool bWasLost = bSelectionLost;
	const FLFShotPlan Shown = bCheckTrigger ? PreviewPlan : FLFShotPlan();
	UpdateAim(Input);

	if (Input.bFirePressed)
	{
		const bool bChanged = Shown.End != PreviewPlan.End || Shown.Man != PreviewPlan.Man
			|| Shown.bBent != PreviewPlan.bBent || Shown.Touched != PreviewPlan.Touched;
		if (bCheckTrigger && PreviewPlan.bValid && (bWasLost || ((Shown.bValid || Shown.bBent) && bChanged)))
		{
			Decline(ELFRefusal::ShotChanged);
		}
		else
		{
			Fire(Input);
		}
	}
	else if (Input.bCallPressed)
	{
		if (!Combat.bClassic && LFIsManIndex(ShownMan) && ShownMan != AimedManIndex)
		{
			Decline(ELFRefusal::ListenerChanged);
		}
		else
		{
			Call(Input);
		}
	}

	if (PlayerState.bStill)
	{
		// The breath is real seconds too.
		PlayerState.BreathLeft -= RealDeltaSeconds;
		if (PlayerState.BreathLeft <= 0.0f)
		{
			PlayerState.BreathLeft = 0.0f;
			EndStill(ELFStillEnd::OutOfBreath);
		}
	}
}

void FLFFightSim::TickMan(FLFManSim& Him, float GameDeltaSeconds, const FLFFightInput& Input)
{
	const int32 Index = LFIndex(Him.Who);
	const FLFManLane& Lane = LFDeck::Lane(Him.Who);
	const int32 LastCover = LFTuning::CoversPerLane - 1;
	const double Step = static_cast<double>(LFTuning::ManRunSpeed) * static_cast<double>(GameDeltaSeconds);

	switch (Him.State)
	{
	case ELFManState::Hiding:
		Him.TimeLeft -= GameDeltaSeconds;
		if (Him.TimeLeft <= 0.0f)
		{
			// Two shots from a cover, then on to the next one. From the last there is nowhere to go.
			const bool bMoveUp = Him.ShotsFromCover >= LFTuning::ShotsPerCover && Him.Cover < LastCover;
			Him.State = ELFManState::Telegraphing;
			Him.Intent = bMoveUp ? ELFManIntent::Run : ELFManIntent::Shoot;
			Him.TimeLeft += LFTuning::TelegraphSeconds;
		}
		break;

	case ELFManState::Telegraphing:
		Him.TimeLeft -= GameDeltaSeconds;
		if (Him.TimeLeft <= 0.0f)
		{
			if (Him.Intent == ELFManIntent::Run && Him.Cover < LastCover)
			{
				++Him.Cover;
				Him.State = ELFManState::Running;
				Him.MoveTo = Lane.Covers[Him.Cover].Feet;
				Him.bMoving = true;
				Him.TimeLeft = 0.0f;
			}
			else
			{
				// He steps out of cover in one move, gun up.
				Him.State = ELFManState::LeanedOut;
				Him.Intent = ELFManIntent::Shoot;
				Him.Feet = Lane.Covers[Him.Cover].LeanFeet;
				Him.bMoving = false;
				Him.bFiredThisLean = false;
				Him.TimeLeft += LFTuning::LeanSeconds;
			}
		}
		break;

	case ELFManState::LeanedOut:
		Him.TimeLeft -= GameDeltaSeconds;
		if (!Him.bFiredThisLean && (LFTuning::LeanSeconds - Him.TimeLeft) >= LFTuning::LeanFireAt)
		{
			Him.bFiredThisLean = true;
			++Him.ShotsFromCover;

			const FVector Gun = Him.Feet + FVector(0.0, 0.0, LFDeck::GunHeight);
			if (Him.Who == ELFMan::Marrow)
			{
				// Wick has never fired that gun. He aims, and that is all.
				FLFFightEvent& Held = Emit(ELFFightEventType::ManHeldFire, Index);
				Held.From = Gun;
				Held.To = Input.Chest;
			}
			else
			{
				// Geometry first: a line stopped by anything solid or metal is a miss, with no roll.
				bool bHit = false;
				const bool bBlocked = CurrentScene.IsBlocked(Gun, Input.Chest);
				if (!bBlocked)
				{
					const float Chance = LFTuning::HitChance * (Record->bLampOut ? LFTuning::DarkHitScale : 1.0f);
					bHit = Random.FRand() < Chance;
				}

				FLFFightEvent& Shot = Emit(ELFFightEventType::ManFired, Index);
				Shot.bFlag = bHit;
				Shot.From = Gun;
				// A stopped shot ends where it was stopped, so it is never drawn through cover.
				Shot.To = bBlocked ? LFFightSimPrivate::ShotStop(CurrentScene, Gun, Input.Chest) : Input.Chest;

				if (bHit)
				{
					const int32 Hits = Record->TakeHit();
					Emit(ELFFightEventType::PlayerHit, Index).Count = Hits;
					CheckEnd();
				}
			}
		}
		if (Him.TimeLeft <= 0.0f)
		{
			Him.Feet = Lane.Covers[Him.Cover].Feet;
			LFFightSimPrivate::GoToGround(Him, Random);
		}
		break;

	case ELFManState::Running:
		if (LFFightSimPrivate::StepToward(Him.Feet, Him.MoveTo, Step))
		{
			Him.ShotsFromCover = 0;
			LFFightSimPrivate::GoToGround(Him, Random);
		}
		break;

	case ELFManState::Rattled:
		if (Him.bMoving && LFFightSimPrivate::StepToward(Him.Feet, Him.MoveTo, Step))
		{
			Him.bMoving = false;
		}
		Him.RattledLeft -= GameDeltaSeconds;
		if (Him.RattledLeft <= 0.0f)
		{
			Steady(Him);
		}
		break;

	case ELFManState::Leaving:
		if (LFFightSimPrivate::StepToward(Him.Feet, Him.MoveTo, Step))
		{
			if (Him.MoveTo.Equals(LFDeck::GangwayBottom()))
			{
				Him.State = ELFManState::Gone;
				Him.bMoving = false;
				Emit(ELFFightEventType::ManGone, Index);
			}
			else
			{
				Him.MoveTo = LFDeck::GangwayBottom();
			}
		}
		break;

	case ELFManState::Gone:
	case ELFManState::Down:
		break;
	}
}

void FLFFightSim::Steady(FLFManSim& Him)
{
	Him.RattledLeft = 0.0f;
	Him.ShotsFromCover = 0;
	Emit(ELFFightEventType::ManSteadied, LFIndex(Him.Who));
	if (Him.bMoving)
	{
		Him.State = ELFManState::Running;
		Him.Intent = ELFManIntent::None;
	}
	else
	{
		LFFightSimPrivate::GoToGround(Him, Random);
	}
}

void FLFFightSim::Fire(const FLFFightInput& Input)
{
	if (Record == nullptr || !PlayerState.bStill)
	{
		return;
	}

	// No line (a bend that cannot be made) or nothing in the gun: a click, and the breath goes on.
	if (!PreviewPlan.bValid || Record->LiveRounds() <= 0)
	{
		Emit(ELFFightEventType::DryFire).bFlag = bSelectionLost;
		return;
	}

	const int32 Chamber = Record->FireRound();
	if (Chamber < 0)
	{
		Emit(ELFFightEventType::DryFire).bFlag = bSelectionLost;
		return;
	}

	// One solver, one answer: the round flies the line that was drawn, and what it does is fixed here.
	const FLFShotPlan Plan = PreviewPlan;

	FLFShotRecord Shot;
	Shot.Chamber = Chamber;
	Shot.bBent = Plan.bBent;
	Shot.Bounces = Plan.Bounces;
	Shot.Touched = Plan.Touched;
	Shot.bPutOutLamp = Plan.bThroughLamp && !Record->bLampOut;
	Shot.bTrippedWinch = Plan.bHitsWinch && !Record->bWinchTripped;
	Shot.End = Plan.End;
	Shot.Man = Plan.Man;
	Record->RecordShot(Shot);

	{
		FLFFightEvent& Fired = Emit(ELFFightEventType::Fired, Plan.Man);
		Fired.Trace = Trace;
		Fired.Plan = Plan;
		Fired.Shot = Shot;
		Fired.From = Input.Muzzle;
		Fired.To = Plan.Points.Num() > 0 ? Plan.Points.Last() : Input.Muzzle;
	}

	if (Shot.bPutOutLamp)
	{
		Emit(ELFFightEventType::LampOut);
	}
	if (Shot.bTrippedWinch)
	{
		Emit(ELFFightEventType::WinchTripped);
	}

	// The man the line ends in, before anyone is rattled: a dead man does not lose his nerve.
	if (LFIsManIndex(Plan.Man) && Men[Plan.Man].IsInFight())
	{
		FLFManSim& Target = Men[Plan.Man];
		if (Plan.End == ELFShotEnd::Killed)
		{
			Target.State = ELFManState::Down;
			Target.Intent = ELFManIntent::None;
			Target.TimeLeft = 0.0f;
			Target.RattledLeft = 0.0f;
			Target.bMoving = false;
			Emit(ELFFightEventType::ManKilled, Plan.Man);
		}
		else if (Plan.End == ELFShotEnd::Disarmed)
		{
			LFFightSimPrivate::SendOff(Target);
			Emit(ELFFightEventType::ManDisarmed, Plan.Man);
		}
	}

	// The lamp and the winch on one round give one rattled window.
	if (Shot.bPutOutLamp || Shot.bTrippedWinch)
	{
		RattleAll();
	}

	EndStill(ELFStillEnd::Fired);
	CheckEnd();
}

void FLFFightSim::Call(const FLFFightInput& Input)
{
	if (!CanCall())
	{
		Decline(LFIsManIndex(AimedManIndex) ? ELFRefusal::Unknown : ELFRefusal::NoMan);
		return;
	}

	const int32 Heard = AimedManIndex;
	FLFManSim& Him = Men[Heard];

	// Only a man who has lost his nerve listens. Anyone else hears it and carries on.
	bool bBackedDown = false;
	if (Him.State == ELFManState::Rattled && Record->BackDown(Him.Who))
	{
		LFFightSimPrivate::SendOff(Him);
		bBackedDown = true;
	}

	Emit(ELFFightEventType::Called, Heard).bFlag = bBackedDown;
	if (bBackedDown)
	{
		Emit(ELFFightEventType::ManBackedDown, Heard);
		// The longer window is for finding a listener. A fourth surrender still takes
		// a second warning. A disarm costs no call, so the one-round trick remains legal.
		++CallsSinceWarning;
		if (!Combat.bClassic && CallsSinceWarning >= LFTuning::CallsPerWarning)
		{
			for (FLFManSim& Remaining : Men)
			{
				if (Remaining.State == ELFManState::Rattled) Steady(Remaining);
			}
		}
	}

	// Calling out is breathing out.
	EndStill(ELFStillEnd::Called);
	CheckEnd();
}

void FLFFightSim::RattleAll()
{
	CallsSinceWarning = 0;
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		Rattle(Men[Index]);
	}
}

void FLFFightSim::Rattle(FLFManSim& Him)
{
	if (!Him.IsInFight())
	{
		return;
	}

	// A second warning resets the clock. It does not add to it, and it does not send him back again.
	Him.RattledLeft = Combat.Rattled();
	if (Him.State == ELFManState::Rattled)
	{
		return;
	}

	Him.State = ELFManState::Rattled;
	Him.Intent = ELFManIntent::None;
	Him.TimeLeft = 0.0f;
	Him.bFiredThisLean = false;

	const FLFManLane& Lane = LFDeck::Lane(Him.Who);
	if (Him.Cover > 0)
	{
		// Back one cover, on his feet and in the open until he gets there.
		--Him.Cover;
		Him.MoveTo = Lane.Covers[Him.Cover].Feet;
		Him.bMoving = true;
	}
	else
	{
		// Nowhere further back to go: he drops behind the cover he has.
		Him.Feet = Lane.Covers[0].Feet;
		Him.MoveTo = Him.Feet;
		Him.bMoving = false;
	}

	Emit(ELFFightEventType::ManRattled, LFIndex(Him.Who));
}

void FLFFightSim::EndStill(ELFStillEnd Why)
{
	if (!PlayerState.bStill)
	{
		return;
	}

	PlayerState.bStill = false;
	PlayerState.BreathLeft = Combat.Breath();
	PlayerState.RecoveryDuration = LFTuning::BreathRecoverySeconds;
	if (!Combat.bClassic)
	{
		if (Why == ELFStillEnd::Fired) PlayerState.RecoveryDuration = LFTuning::FireRecovery;
		if (Why == ELFStillEnd::Moved || Why == ELFStillEnd::LetGo) PlayerState.RecoveryDuration = LFTuning::CancelRecovery;
	}
	PlayerState.RecoveryLeft = PlayerState.RecoveryDuration;

	// A breath that ended with no round fired and no call made is one the player held.
	const bool bHeld = Why == ELFStillEnd::LetGo || Why == ELFStillEnd::Moved || Why == ELFStillEnd::OutOfBreath;
	if (bHeld && Record != nullptr)
	{
		Record->NoteHeldBreath(PlayerState.bBreathHadKillLine);
	}

	FLFFightEvent& Left = Emit(ELFFightEventType::LeftStill);
	Left.StillEnd = Why;
	Left.bFlag = PlayerState.bBreathHadKillLine;

	Left.Trace = Trace;
	Left.Trace.bLive &= !bSelectionLost;
	ResetAim();
}

void FLFFightSim::CheckEnd()
{
	if (Record == nullptr || bWon || RestartLeft > 0.0f)
	{
		return;
	}

	if (Record->EndFightIfOver())
	{
		bWon = true;
		Emit(ELFFightEventType::Won);
		EndStill(ELFStillEnd::FightChanged);
		return;
	}

	int32 Reason = -1;
	if (Record->HitsTaken > LFTuning::HitsSurvived)
	{
		// The third hit.
		Reason = 0;
	}
	else if (Record->LiveRounds() == 0)
	{
		// Empty. The fight can still be finished only by calling a man who is rattled and known.
		bool bSomeoneToCall = false;
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			const FLFManSim& Him = Men[Index];
			if (Him.IsInFight() && Him.State == ELFManState::Rattled && Record->bSecretKnown[Index])
			{
				bSomeoneToCall = true;
				break;
			}
		}
		if (!bSomeoneToCall)
		{
			Reason = 1;
		}
	}

	if (Reason < 0)
	{
		return;
	}

	RestartReason = Reason;
	RestartLeft = LFTuning::StuckRestartSeconds;

	FLFFightEvent& Pending = Emit(ELFFightEventType::RestartPending);
	Pending.Count = Reason;
	Pending.bFlag = Reason == 1;

	EndStill(ELFStillEnd::FightChanged);
}

FLFFightEvent& FLFFightSim::Emit(ELFFightEventType Type, int32 ManIndex)
{
	FLFFightEvent& Event = Events.AddDefaulted_GetRef();
	Event.Type = Type;
	Event.Man = ManIndex;
	return Event;
}
