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

void FLFFightSim::Begin(FLFNightRecord& InRecord, int32 InSeed)
{
	Record = &InRecord;
	Seed = InSeed;
	Random.Initialize(Seed);

	bWon = false;
	RestartLeft = 0.0f;
	RestartReason = 0;
	Events.Reset();

	PlayerState = FLFPlayerFightState();
	PlayerState.BreathLeft = LFTuning::BreathSeconds;
	PreviewPlan = FLFShotPlan();
	AimedManIndex = -1;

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
			PlayerState.BreathLeft = LFTuning::BreathSeconds;
			PreviewPlan = FLFShotPlan();
			AimedManIndex = -1;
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
	return PlayerState.bStill ? LFTuning::StillTimeScale : 1.0f;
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
	if (!CanCall())
	{
		return false;
	}

	// With the bend key held the preview is already the bent line, or the lack of one.
	if (PreviewPlan.bBent)
	{
		return PreviewPlan.bValid;
	}

	// Otherwise the preview is the straight line, whose first point is the muzzle.
	if (PreviewPlan.Points.Num() == 0)
	{
		return false;
	}
	return LFShotSolver::SolveBend(CurrentScene, PreviewPlan.Points[0], AimedManIndex, Men[AimedManIndex].Chest()).bValid;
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
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		FLFManSim Fresh;
		Fresh.Who = LFManAt(Index);
		Fresh.State = ELFManState::Hiding;
		Fresh.Intent = ELFManIntent::None;
		// The first hide of every try is the longest one: the same opening every time.
		Fresh.TimeLeft = LFTuning::HideMaxSeconds;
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

void FLFFightSim::UpdateAim(const FLFFightInput& Input)
{
	AimedManIndex = -1;
	PreviewPlan = FLFShotPlan();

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

	const FLFShotPlan Straight = LFShotSolver::SolveStraight(CurrentScene, Input.Muzzle, AimPoint);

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
		LFTuning::AimConeDegrees);

	// A bullet only bends to a man whose secret is known.
	const bool bKnown = LFIsManIndex(AimedManIndex) && Record->bSecretKnown[AimedManIndex];
	FLFShotPlan Bent;
	Bent.bBent = true;
	if (bKnown)
	{
		Bent = LFShotSolver::SolveBend(CurrentScene, Input.Muzzle, AimedManIndex, Men[AimedManIndex].Chest());
	}

	// A kill line only counts with a round to fire it: an empty gun has no fire to hold.
	if (Record->LiveRounds() > 0 && (Straight.End == ELFShotEnd::Killed || (bKnown && Bent.bValid)))
	{
		PlayerState.bBreathHadKillLine = true;
	}

	// Bend held at a known man: the curve, or no line at all if no curve is clear.
	// Bend held at a stranger, or at nobody: the straight line.
	if (Input.bBendHeld && bKnown)
	{
		PreviewPlan = MoveTemp(Bent);
	}
	else
	{
		PreviewPlan = Straight;
	}
}

void FLFFightSim::TickPlayer(float RealDeltaSeconds, const FLFFightInput& Input)
{
	// The wait before the next breath runs in real time, still key or not.
	if (PlayerState.RecoveryLeft > 0.0f)
	{
		PlayerState.RecoveryLeft = FMath::Max(PlayerState.RecoveryLeft - RealDeltaSeconds, 0.0f);
	}

	if (PlayerState.bStill)
	{
		if (!Input.bStillHeld)
		{
			EndStill(ELFStillEnd::LetGo);
		}
		else if (Input.bMoving)
		{
			EndStill(ELFStillEnd::Moved);
		}
	}
	else if (Input.bStillHeld && !Input.bMoving && PlayerState.RecoveryLeft <= 0.0f)
	{
		PlayerState.bStill = true;
		PlayerState.BreathLeft = LFTuning::BreathSeconds;
		PlayerState.bBreathHadKillLine = false;
		Emit(ELFFightEventType::WentStill);
	}

	if (!PlayerState.bStill)
	{
		// Not still: no line, no shot, no call.
		return;
	}

	UpdateAim(Input);

	if (Input.bFirePressed)
	{
		Fire(Input);
	}
	else if (Input.bCallPressed)
	{
		Call(Input);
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
			Him.RattledLeft = 0.0f;
			Him.ShotsFromCover = 0;
			Emit(ELFFightEventType::ManSteadied, Index);

			if (Him.bMoving)
			{
				// Still on his way back: he finishes the run, then hides as any runner does.
				Him.State = ELFManState::Running;
				Him.Intent = ELFManIntent::None;
			}
			else
			{
				LFFightSimPrivate::GoToGround(Him, Random);
			}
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

void FLFFightSim::Fire(const FLFFightInput& Input)
{
	if (Record == nullptr || !PlayerState.bStill)
	{
		return;
	}

	// No line (a bend that cannot be made) or nothing in the gun: a click, and the breath goes on.
	if (!PreviewPlan.bValid || Record->LiveRounds() <= 0)
	{
		Emit(ELFFightEventType::DryFire);
		return;
	}

	const int32 Chamber = Record->FireRound();
	if (Chamber < 0)
	{
		Emit(ELFFightEventType::DryFire);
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
		// Nobody in the aim, or a stranger: there is nothing to call out.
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
	}

	// Calling out is breathing out.
	EndStill(ELFStillEnd::Called);
	CheckEnd();
}

void FLFFightSim::RattleAll()
{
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
	Him.RattledLeft = LFTuning::RattledSeconds;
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
	PlayerState.BreathLeft = LFTuning::BreathSeconds;
	// Every way out costs the same wait. "Costs nothing" only ever meant no round.
	PlayerState.RecoveryLeft = LFTuning::BreathRecoverySeconds;

	// A breath that ended with no round fired and no call made is one the player held.
	const bool bHeld = Why == ELFStillEnd::LetGo || Why == ELFStillEnd::Moved || Why == ELFStillEnd::OutOfBreath;
	if (bHeld && Record != nullptr)
	{
		Record->NoteHeldBreath(PlayerState.bBreathHadKillLine);
	}

	FLFFightEvent& Left = Emit(ELFFightEventType::LeftStill);
	Left.StillEnd = Why;
	Left.bFlag = PlayerState.bBreathHadKillLine;

	AimedManIndex = -1;
	PreviewPlan = FLFShotPlan();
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
