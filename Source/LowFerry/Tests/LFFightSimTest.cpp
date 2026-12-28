#include "Misc/AutomationTest.h"
#include "Math/RandomStream.h"
#include "Rules/LFDeckLayout.h"
#include "Rules/LFFightSim.h"
#include "Rules/LFNightRecord.h"
#include "Rules/LFShotScene.h"
#include "Rules/LFShotSolver.h"
#include "Rules/LFTuning.h"
#include "Rules/LFTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Helpers for this file only. The build merges .cpp files together, so they live in a
 * namespace named after the file.
 *
 * Every test here plays the fight the way the game does: one Tick per frame at sixty frames a
 * second, with the keys a player could hold. Nothing reaches into the sim to set a man's state.
 */
namespace LFFightSimTestPrivate
{
	/** One frame at sixty a second. */
	constexpr float Step = 1.0f / 60.0f;

	/** A clock counted in frames may land this many frames either side of the exact time. */
	constexpr int32 FrameSlack = 2;

	/** For counting events whoever they are about. */
	constexpr int32 AnyMan = -2;

	/** The seed the tests use unless they are about seeds. */
	constexpr int32 TestSeed = 7;

	const TCHAR* ManName(int32 Index)
	{
		static const TCHAR* const Names[LFManCount] = { TEXT("Teague"), TEXT("Pike"), TEXT("Marrow"), TEXT("Reese") };
		return LFIsManIndex(Index) ? Names[Index] : TEXT("nobody");
	}

	const TCHAR* EventName(ELFFightEventType Type)
	{
		switch (Type)
		{
		case ELFFightEventType::WentStill: return TEXT("WentStill");
		case ELFFightEventType::LeftStill: return TEXT("LeftStill");
		case ELFFightEventType::Fired: return TEXT("Fired");
		case ELFFightEventType::DryFire: return TEXT("DryFire");
		case ELFFightEventType::InputDeclined: return TEXT("InputDeclined");
		case ELFFightEventType::Called: return TEXT("Called");
		case ELFFightEventType::ManRattled: return TEXT("ManRattled");
		case ELFFightEventType::ManSteadied: return TEXT("ManSteadied");
		case ELFFightEventType::ManBackedDown: return TEXT("ManBackedDown");
		case ELFFightEventType::ManDisarmed: return TEXT("ManDisarmed");
		case ELFFightEventType::ManKilled: return TEXT("ManKilled");
		case ELFFightEventType::ManGone: return TEXT("ManGone");
		case ELFFightEventType::LampOut: return TEXT("LampOut");
		case ELFFightEventType::WinchTripped: return TEXT("WinchTripped");
		case ELFFightEventType::ManFired: return TEXT("ManFired");
		case ELFFightEventType::ManHeldFire: return TEXT("ManHeldFire");
		case ELFFightEventType::PlayerHit: return TEXT("PlayerHit");
		case ELFFightEventType::RestartPending: return TEXT("RestartPending");
		case ELFFightEventType::Restarted: return TEXT("Restarted");
		case ELFFightEventType::Won: return TEXT("Won");
		}
		return TEXT("Unknown");
	}

	const TCHAR* StillEndName(ELFStillEnd Why)
	{
		switch (Why)
		{
		case ELFStillEnd::Fired: return TEXT("Fired");
		case ELFStillEnd::Called: return TEXT("Called");
		case ELFStillEnd::LetGo: return TEXT("LetGo");
		case ELFStillEnd::Moved: return TEXT("Moved");
		case ELFStillEnd::OutOfBreath: return TEXT("OutOfBreath");
		case ELFStillEnd::FightChanged: return TEXT("FightChanged");
		}
		return TEXT("Unknown");
	}

	/** One event as a word: its type, then the man it is about, then why a stillness ended. */
	FString EventWord(const FLFFightEvent& Event)
	{
		FString Text = EventName(Event.Type);
		if (LFIsManIndex(Event.Man))
		{
			Text += TEXT(":");
			Text += ManName(Event.Man);
		}
		if (Event.Type == ELFFightEventType::LeftStill)
		{
			Text += TEXT(":");
			Text += StillEndName(Event.StillEnd);
		}
		return Text;
	}

	int32 FramesFor(float Seconds)
	{
		return FMath::RoundToInt32(Seconds / Step);
	}

	/** True if a count of frames is the given time, give or take FrameSlack. */
	bool FramesMatch(int32 Frames, float Seconds)
	{
		return FMath::Abs(Frames - FramesFor(Seconds)) <= FrameSlack;
	}

	/** Where rounds leave from and the camera looks from when the player has not moved since the fight began. */
	FVector StartEye()
	{
		return LFDeck::PlayerStartFeet() + FVector(0.0, 0.0, LFDeck::PlayerEye);
	}

	/** Where the men aim when the player has not moved since the fight began: behind the crate. */
	FVector StartChest()
	{
		return LFDeck::PlayerStartFeet() + FVector(0.0, 0.0, LFDeck::PlayerChest);
	}

	/** A patch of bare planks in the middle of the deck: a round fired at it hits the floor and nothing else. */
	FVector FloorAim()
	{
		return (LFDeck::GangwayTop() + LFDeck::PlayerStartFeet()) * 0.5;
	}

	/** A chest out on the bare planks, where the men at their first covers have a clear line to it. */
	FVector OpenChest()
	{
		return FloorAim() + FVector(0.0, 0.0, LFDeck::PlayerChest);
	}

	TArray<ELFMan> AllFour()
	{
		return TArray<ELFMan>({ ELFMan::Teague, ELFMan::Pike, ELFMan::Marrow, ELFMan::Reese });
	}

	/** Nobody's secret: the player asked no one anything. */
	TArray<ELFMan> NoSecrets()
	{
		return TArray<ELFMan>();
	}

	/** A night that has reached the deck. Secrets can only be learned before the fight, so they are learned here. */
	FLFNightRecord RecordReadyToFight(const TArray<ELFMan>& Known)
	{
		FLFNightRecord Record;
		Record.TakeJob();
		for (const ELFMan Man : Known)
		{
			Record.LearnSecret(Man);
		}
		Record.BeginFight();
		return Record;
	}

	/** One frame's keys and aim, with the player stood where the fight starts, looking at AimPoint. */
	FLFFightInput Look(const FVector& AimPoint, bool bStill)
	{
		FLFFightInput Input;
		Input.AimOrigin = StartEye();
		Input.Muzzle = StartEye();
		Input.Chest = StartChest();
		Input.AimDirection = (AimPoint - Input.AimOrigin).GetSafeNormal();
		Input.bStillHeld = bStill;
		return Input;
	}

	/** The same, with the player stood somewhere else. */
	FLFFightInput LookFrom(const FVector& Eye, const FVector& AimPoint, bool bStill)
	{
		FLFFightInput Input;
		Input.AimOrigin = Eye;
		Input.Muzzle = Eye;
		Input.Chest = Eye - FVector(0.0, 0.0, LFDeck::PlayerEye - LFDeck::PlayerChest);
		Input.AimDirection = (AimPoint - Eye).GetSafeNormal();
		Input.bStillHeld = bStill;
		return Input;
	}

	FLFFightInput Firing(FLFFightInput Input)
	{
		Input.bFirePressed = true;
		return Input;
	}

	FLFFightInput Calling(FLFFightInput Input)
	{
		Input.bCallPressed = true;
		return Input;
	}

	FLFFightInput Bending(FLFFightInput Input)
	{
		Input.bBendHeld = true;
		return Input;
	}

	FLFFightInput Walking(FLFFightInput Input)
	{
		Input.bMoving = true;
		return Input;
	}

	/** The same keys, with the player's chest out on the bare planks. */
	FLFFightInput Exposed(FLFFightInput Input)
	{
		Input.Chest = OpenChest();
		return Input;
	}

	/** A fight, the record it writes to, and everything it has said so far. */
	struct FFight
	{
		FLFNightRecord Record;
		FLFFightSim Sim;
		/** Every event so far, oldest first. */
		TArray<FLFFightEvent> Log;
		/** The frame each event in Log came out on. Frame 1 is the first Tick. */
		TArray<int32> LogFrames;
		/** Frames ticked so far. */
		int32 Frames = 0;

		explicit FFight(const TArray<ELFMan>& Known = TArray<ELFMan>(), int32 Seed = TestSeed, FLFCombatSettings Settings = FLFCombatSettings::Classic())
		{
			Record = RecordReadyToFight(Known);
			// The existing regression suite locks down the original timing and geometry.
			Sim.Begin(Record, Seed, Settings);
		}

		// The sim keeps a pointer to Record, so a fight stays where it was made.
		FFight(const FFight&) = delete;
		FFight& operator=(const FFight&) = delete;

		/** One frame. */
		void Tick(const FLFFightInput& Input)
		{
			Sim.Tick(Step, Input);
			++Frames;

			const TArray<FLFFightEvent> Fresh = Sim.DrainEvents();
			for (const FLFFightEvent& Event : Fresh)
			{
				Log.Add(Event);
				LogFrames.Add(Frames);
			}
		}

		void TickFrames(const FLFFightInput& Input, int32 HowMany)
		{
			for (int32 Frame = 0; Frame < HowMany; ++Frame)
			{
				Tick(Input);
			}
		}

		void TickFor(const FLFFightInput& Input, float Seconds)
		{
			TickFrames(Input, FramesFor(Seconds));
		}

		/** Ticks with the same input until Done() is true or LimitSeconds have gone by. True if Done() came true. */
		bool TickUntil(const FLFFightInput& Input, float LimitSeconds, TFunctionRef<bool()> Done)
		{
			const int32 Limit = FramesFor(LimitSeconds);
			for (int32 Frame = 0; Frame < Limit; ++Frame)
			{
				if (Done())
				{
					return true;
				}
				Tick(Input);
			}
			return Done();
		}

		/** Holds the still key through the wait until the player is still again. */
		bool WaitUntilStill(const FLFFightInput& Input)
		{
			return TickUntil(Input, LFTuning::BreathRecoverySeconds + 1.0f, [this]() { return Sim.Player().bStill; });
		}

		int32 Count(ELFFightEventType Type, int32 Man = AnyMan) const
		{
			int32 Found = 0;
			for (const FLFFightEvent& Event : Log)
			{
				if (Event.Type == Type && (Man == AnyMan || Event.Man == Man))
				{
					++Found;
				}
			}
			return Found;
		}

		/** Index in Log of the first such event at or after From, or -1. */
		int32 Find(ELFFightEventType Type, int32 Man = AnyMan, int32 From = 0) const
		{
			for (int32 Index = FMath::Max(From, 0); Index < Log.Num(); ++Index)
			{
				if (Log[Index].Type == Type && (Man == AnyMan || Log[Index].Man == Man))
				{
					return Index;
				}
			}
			return -1;
		}

		/** Everything said from event From onward, as one line of words. */
		FString Said(int32 From = 0) const
		{
			FString Text;
			for (int32 Index = FMath::Max(From, 0); Index < Log.Num(); ++Index)
			{
				if (!Text.IsEmpty())
				{
					Text += TEXT(" ");
				}
				Text += EventWord(Log[Index]);
			}
			return Text;
		}

		FString Word(int32 Man) const
		{
			return FString(Sim.ManWord(Man));
		}

		/** The man's body in the table of shapes, or null if he has none. */
		const FLFShape* Body(int32 Man) const
		{
			for (const FLFShape& Shape : Sim.Scene().Shapes)
			{
				if (Shape.Surface == ELFSurface::Man && Shape.Man == Man)
				{
					return &Shape;
				}
			}
			return nullptr;
		}

		/** The man's gun hand in the table of shapes, or null if he has none. */
		const FLFShape* Hand(int32 Man) const
		{
			for (const FLFShape& Shape : Sim.Scene().Shapes)
			{
				if (Shape.Surface == ELFSurface::GunHand && Shape.Man == Man)
				{
					return &Shape;
				}
			}
			return nullptr;
		}

		bool HandOut(int32 Man) const
		{
			const FLFShape* Shape = Hand(Man);
			return Shape != nullptr && Shape->bEnabled;
		}

		/** Height of the man's body in the table of shapes, or 0 if he has none. */
		double BodyHeight(int32 Man) const
		{
			const FLFShape* Shape = Body(Man);
			return Shape != nullptr ? Shape->HalfSize.Z * 2.0 : 0.0;
		}
	};

	/** True if a hide time is one the design allows. */
	bool IsHideTime(float Seconds)
	{
		return Seconds >= LFTuning::HideMinSeconds && Seconds <= LFTuning::HideMaxSeconds;
	}

	/** An aim, from the start, whose line meets the winch and hits nobody. */
	bool FindQuietWinchAim(const FLFFightSim& Sim, FVector& OutAim)
	{
		return LFShotSolver::FindAim(Sim.Scene(), StartEye(),
			[](const FLFShotPlan& Plan) { return Plan.bHitsWinch && Plan.End == ELFShotEnd::Nothing; },
			OutAim);
	}

	/** The keys for one frame of the scripted fight in the determinism test: the same whatever the men do. */
	FLFFightInput ScriptedFrame(int32 Frame)
	{
		const FVector TeagueFirst = LFDeck::Lane(ELFMan::Teague).Covers[0].Feet + FVector(0.0, 0.0, LFDeck::ChestCrouched);
		const FVector ReeseFirst = LFDeck::Lane(ELFMan::Reese).Covers[0].Feet + FVector(0.0, 0.0, LFDeck::ChestCrouched);

		if (Frame < 300)
		{
			return Look(FloorAim(), false);
		}
		if (Frame < 420)
		{
			// The lamp.
			FLFFightInput Input = Look(LFDeck::PropCentre(ELFProp::Lamp), true);
			Input.bFirePressed = Frame == 400;
			return Input;
		}
		if (Frame < 900)
		{
			return Look(FloorAim(), false);
		}
		if (Frame < 1000)
		{
			// A bent round for Teague.
			FLFFightInput Input = Bending(Look(TeagueFirst, true));
			Input.bFirePressed = Frame == 990;
			return Input;
		}
		if (Frame < 1500)
		{
			return Look(FloorAim(), false);
		}
		if (Frame < 1700)
		{
			// A word for Reese.
			FLFFightInput Input = Look(ReeseFirst, true);
			Input.bCallPressed = Frame == 1600;
			return Input;
		}
		// Then breaths held and let go.
		return Look(FloorAim(), (Frame % 600) < 200);
	}

	void PlayScript(FFight& Fight, int32 FrameCount)
	{
		for (int32 Frame = 0; Frame < FrameCount; ++Frame)
		{
			Fight.Tick(ScriptedFrame(Frame));
		}
	}

	/** True if two fights said exactly the same things on exactly the same frames. */
	bool SameStory(const FFight& A, const FFight& B)
	{
		if (A.Log.Num() != B.Log.Num())
		{
			return false;
		}
		for (int32 Index = 0; Index < A.Log.Num(); ++Index)
		{
			const FLFFightEvent& Left = A.Log[Index];
			const FLFFightEvent& Right = B.Log[Index];
			if (A.LogFrames[Index] != B.LogFrames[Index]
				|| Left.Type != Right.Type
				|| Left.Man != Right.Man
				|| Left.bFlag != Right.bFlag
				|| Left.Count != Right.Count
				|| Left.StillEnd != Right.StillEnd
				|| Left.From != Right.From
				|| Left.To != Right.To
				|| Left.Shot.Chamber != Right.Shot.Chamber
				|| Left.Plan.Points.Num() != Right.Plan.Points.Num())
			{
				return false;
			}
		}
		return true;
	}
}

// --- The first moment ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFightBeginTest, "LowFerry.Rules.Fight.Begin", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFFightBeginTest::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;

	FFight Fight;
	const FLFFightSim& Sim = Fight.Sim;
	const TArray<FLFShape>& Static = LFDeck::StaticShapes();

	TestEqual(TEXT("the record is in the Fight phase"), Fight.Record.Phase, ELFPhase::Fight);
	TestFalse(TEXT("a fresh fight is not won"), Sim.IsWon());
	TestFalse(TEXT("a fresh fight is not about to restart"), Sim.IsRestartPending());
	TestEqual(TEXT("a fresh fight is the first attempt"), Sim.Attempt(), 1);
	TestEqual(TEXT("time runs at full speed while the player is not still"), Sim.TimeScale(), 1.0f, 0.0001f);
	TestEqual(TEXT("Begin says nothing"), Fight.Sim.DrainEvents().Num(), 0);

	TestFalse(TEXT("the player does not start still"), Sim.Player().bStill);
	TestEqual(TEXT("the player starts with a full breath"), Sim.Player().BreathLeft, LFTuning::BreathSeconds, 0.0001f);
	TestEqual(TEXT("the player starts with no wait before going still"), Sim.Player().RecoveryLeft, 0.0f, 0.0001f);
	TestEqual(TEXT("nobody is aimed at before the player is still"), Sim.AimedMan(), -1);
	TestFalse(TEXT("nobody can be called before the player is still"), Sim.CanCall());
	TestFalse(TEXT("nothing can be bent before the player is still"), Sim.CanBend());

	// The table of shapes: the deck, then a body and a hand for each man.
	const TArray<FLFShape>& Shapes = Sim.Scene().Shapes;
	if (TestEqual(TEXT("the scene is the deck plus a body and a hand for each of the four men"), Shapes.Num(), Static.Num() + 2 * LFManCount))
	{
		bool bDeckFirst = true;
		for (int32 Index = 0; Index < Static.Num(); ++Index)
		{
			bDeckFirst = bDeckFirst && Shapes[Index].Prop == Static[Index].Prop && Shapes[Index].Surface == Static[Index].Surface && Shapes[Index].Center == Static[Index].Center;
		}
		TestTrue(TEXT("the scene starts with LFDeck::StaticShapes(), in order"), bDeckFirst);
	}

	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		const FLFManSim& Man = Sim.Man(Index);
		const FVector Feet = LFDeck::Lane(LFManAt(Index)).Covers[0].Feet;

		TestTrue(*FString::Printf(TEXT("%s: Man(index) and Man(who) are the same man"), ManName(Index)), &Sim.Man(LFManAt(Index)) == &Man);
		TestEqual(*FString::Printf(TEXT("%s knows who he is"), ManName(Index)), Man.Who, LFManAt(Index));
		TestEqual(*FString::Printf(TEXT("%s starts Hiding"), ManName(Index)), Man.State, ELFManState::Hiding);
		TestEqual(*FString::Printf(TEXT("%s starts with no intent"), ManName(Index)), Man.Intent, ELFManIntent::None);
		TestEqual(*FString::Printf(TEXT("%s starts at cover 0"), ManName(Index)), Man.Cover, 0);
		TestEqual(*FString::Printf(TEXT("%s starts with his feet at cover 0 of his lane"), ManName(Index)), Man.Feet, Feet, 0.01f);
		TestEqual(*FString::Printf(TEXT("%s starts with the full HideMaxSeconds to wait"), ManName(Index)), Man.TimeLeft, LFTuning::HideMaxSeconds, 0.0001f);
		TestEqual(*FString::Printf(TEXT("%s starts with no shots from his cover"), ManName(Index)), Man.ShotsFromCover, 0);
		TestTrue(*FString::Printf(TEXT("%s starts armed, crouched and in the fight"), ManName(Index)), Man.bArmed && Man.IsCrouched() && Man.IsInFight() && !Man.bMoving);
		TestEqual(*FString::Printf(TEXT("%s's word is \"waiting\""), ManName(Index)), Fight.Word(Index), FString(TEXT("waiting")));

		const FLFShape* Body = Fight.Body(Index);
		if (TestTrue(*FString::Printf(TEXT("%s has a body in the scene"), ManName(Index)), Body != nullptr))
		{
			TestFalse(*FString::Printf(TEXT("%s's body is a box"), ManName(Index)), Body->bSphere);
			TestTrue(*FString::Printf(TEXT("%s's body is switched on"), ManName(Index)), Body->bEnabled);
			TestEqual(*FString::Printf(TEXT("%s's body is the crouched size"), ManName(Index)), Body->HalfSize * 2.0, LFDeck::BodyCrouched, 0.01f);
			TestEqual(*FString::Printf(TEXT("%s's body stands on his feet"), ManName(Index)), Body->Center, Feet + FVector(0.0, 0.0, LFDeck::BodyCrouched.Z * 0.5), 0.01f);
		}

		const FLFShape* Hand = Fight.Hand(Index);
		if (TestTrue(*FString::Printf(TEXT("%s has a hand in the scene"), ManName(Index)), Hand != nullptr))
		{
			TestTrue(*FString::Printf(TEXT("%s's hand is a ball"), ManName(Index)), Hand->bSphere);
			TestFalse(*FString::Printf(TEXT("%s's hand is switched off while he waits"), ManName(Index)), Hand->bEnabled);
			TestEqual(*FString::Printf(TEXT("%s's hand has the radius HandRadius"), ManName(Index)), Hand->Radius, LFDeck::HandRadius, 0.001);
			TestEqual(*FString::Printf(TEXT("%s's hand is at DrawingHand(Feet)"), ManName(Index)), Hand->Center, LFDeck::DrawingHand(Feet), 0.01f);
		}
	}

	TestEqual(TEXT("ManWord(-1) is empty"), Fight.Word(-1), FString());
	TestEqual(TEXT("ManWord(LFManCount) is empty"), Fight.Word(LFManCount), FString());

	return true;
}

// --- Time -------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFightTimeTest, "LowFerry.Rules.Fight.Time", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFFightTimeTest::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;

	const FLFFightInput Hold = Look(FloorAim(), true);
	const FLFFightInput Idle = Look(FloorAim(), false);

	// Not still: a second is a second for the men.
	{
		FFight Fight;
		Fight.TickFrames(Idle, 60);
		TestEqual(TEXT("after one second at full speed a man has one second less to wait"),
			Fight.Sim.Man(ELFMan::Teague).TimeLeft, LFTuning::HideMaxSeconds - 1.0f, 0.01f);
		TestEqual(TEXT("idling says nothing"), Fight.Said(), FString());
	}

	FFight Fight;
	const FLFFightSim& Sim = Fight.Sim;
	const FLFManSim& Teague = Sim.Man(ELFMan::Teague);

	Fight.Tick(Hold);
	TestTrue(TEXT("holding the still key while standing still goes still on the first frame"), Sim.Player().bStill);
	TestEqual(TEXT("while still, TimeScale() is StillTimeScale"), Sim.TimeScale(), LFTuning::StillTimeScale, 0.000001f);

	// Two real seconds into the breath: the men's clocks have moved a twentieth of that.
	Fight.TickFrames(Hold, 119);
	TestTrue(TEXT("two seconds into a six second breath the player is still still"), Sim.Player().bStill);
	TestEqual(TEXT("after two real seconds of stillness a man's clock has moved 2 * StillTimeScale seconds"),
		Teague.TimeLeft, LFTuning::HideMaxSeconds - 2.0f * LFTuning::StillTimeScale, 0.005f);
	TestEqual(TEXT("after two real seconds of stillness the breath has two seconds less"),
		Sim.Player().BreathLeft, LFTuning::BreathSeconds - 2.0f, 0.01f);

	// The breath lasts BreathSeconds of real time, whatever the men's clocks do.
	TestTrue(TEXT("the breath runs out by itself"), Fight.TickUntil(Hold, LFTuning::BreathSeconds + 1.0f, [&Sim]() { return !Sim.Player().bStill; }));
	TestTrue(*FString::Printf(TEXT("the breath lasts BreathSeconds of real time (it lasted %d frames)"), Fight.Frames), FramesMatch(Fight.Frames, LFTuning::BreathSeconds));
	TestEqual(TEXT("a breath held to the end says WentStill then LeftStill:OutOfBreath"), Fight.Said(), FString(TEXT("WentStill LeftStill:OutOfBreath")));
	TestEqual(TEXT("running out of breath sets the wait to exactly BreathRecoverySeconds"), Sim.Player().RecoveryLeft, LFTuning::BreathRecoverySeconds, 0.0001f);
	TestEqual(TEXT("out of the stillness the breath reads full again"), Sim.Player().BreathLeft, LFTuning::BreathSeconds, 0.0001f);
	TestEqual(TEXT("out of the stillness time runs at full speed"), Sim.TimeScale(), 1.0f, 0.0001f);
	TestEqual(TEXT("a breath held to the end counts as one held breath"), Fight.Record.BreathsHeld, 1);
	TestEqual(TEXT("a breath with no kill line is not counted as one"), Fight.Record.BreathsHeldWithKillLine, 0);
	TestEqual(TEXT("a held breath costs no round"), Fight.Record.LiveRounds(), LFStartingRounds);
	TestEqual(TEXT("over a whole breath a man's clock moved about BreathSeconds * StillTimeScale"),
		Teague.TimeLeft, LFTuning::HideMaxSeconds - LFTuning::BreathSeconds * LFTuning::StillTimeScale, 0.05f);

	// Stillness is refused until the wait is over, even with the key held the whole time.
	const int32 OutFrame = Fight.Frames;
	bool bStayedOut = true;
	for (int32 Frame = 0; Frame < 60; ++Frame)
	{
		Fight.Tick(Hold);
		bStayedOut = bStayedOut && !Sim.Player().bStill;
	}
	TestTrue(TEXT("for the first second after running out of breath, holding the still key does nothing"), bStayedOut);
	TestEqual(TEXT("nothing is said while stillness is refused"), Fight.Said(), FString(TEXT("WentStill LeftStill:OutOfBreath")));

	// With the key still held, the player goes still again by themselves the moment the wait is over.
	TestTrue(TEXT("holding the still key through the wait goes still again when it ends"), Fight.TickUntil(Hold, LFTuning::BreathRecoverySeconds + 1.0f, [&Sim]() { return Sim.Player().bStill; }));
	TestTrue(*FString::Printf(TEXT("the wait lasts BreathRecoverySeconds of real time (it lasted %d frames)"), Fight.Frames - OutFrame), FramesMatch(Fight.Frames - OutFrame, LFTuning::BreathRecoverySeconds));
	TestEqual(TEXT("still again: the wait is over"), Sim.Player().RecoveryLeft, 0.0f, 0.0001f);
	TestEqual(TEXT("the second stillness says WentStill once more"), Fight.Said(), FString(TEXT("WentStill LeftStill:OutOfBreath WentStill")));
	TestEqual(TEXT("during the wait the men's clocks ran at full speed"),
		Teague.TimeLeft, LFTuning::HideMaxSeconds - LFTuning::BreathSeconds * LFTuning::StillTimeScale - LFTuning::BreathRecoverySeconds, 0.05f);

	return true;
}

// --- Holding a breath and letting it go ----------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFightHeldBreathTest, "LowFerry.Rules.Fight.HeldBreath", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFFightHeldBreathTest::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;

	const FLFFightInput Hold = Look(FloorAim(), true);
	const FLFFightInput Idle = Look(FloorAim(), false);

	// Let go without firing.
	{
		FFight Fight;
		Fight.TickFrames(Hold, 30);
		Fight.Tick(Idle);

		TestEqual(TEXT("letting go says WentStill then LeftStill:LetGo"), Fight.Said(), FString(TEXT("WentStill LeftStill:LetGo")));
		TestFalse(TEXT("letting go ends the stillness"), Fight.Sim.Player().bStill);
		TestEqual(TEXT("letting go counts one held breath"), Fight.Record.BreathsHeld, 1);
		TestEqual(TEXT("a breath aimed at the planks had no kill line"), Fight.Record.BreathsHeldWithKillLine, 0);
		TestFalse(TEXT("the LeftStill event says there was no kill line"), Fight.Log.Last().bFlag);
		TestEqual(TEXT("letting go costs no round"), Fight.Record.LiveRounds(), LFStartingRounds);
		TestEqual(TEXT("letting go fires nothing"), Fight.Record.RoundsFired(), 0);
		TestEqual(TEXT("letting go still costs the wait: RecoveryLeft is BreathRecoverySeconds"), Fight.Sim.Player().RecoveryLeft, LFTuning::BreathRecoverySeconds, 0.0001f);

		// Moving refuses stillness, however long the key is held.
		Fight.TickFor(Walking(Hold), LFTuning::BreathRecoverySeconds + 1.0f);
		TestFalse(TEXT("holding the still key while moving never goes still"), Fight.Sim.Player().bStill);
		TestEqual(TEXT("no second WentStill while moving"), Fight.Count(ELFFightEventType::WentStill), 1);
		TestEqual(TEXT("the wait still runs down while moving"), Fight.Sim.Player().RecoveryLeft, 0.0f, 0.0001f);

		// Stop, go still, then take a step.
		Fight.Tick(Hold);
		TestTrue(TEXT("stopping with the key held goes still"), Fight.Sim.Player().bStill);
		Fight.Tick(Walking(Hold));
		TestFalse(TEXT("moving ends the stillness"), Fight.Sim.Player().bStill);
		TestEqual(TEXT("moving out of a breath says LeftStill:Moved"), Fight.Said(), FString(TEXT("WentStill LeftStill:LetGo WentStill LeftStill:Moved")));
		TestEqual(TEXT("moving out of a breath counts as a held breath too"), Fight.Record.BreathsHeld, 2);
		TestEqual(TEXT("moving out of a breath costs the wait"), Fight.Sim.Player().RecoveryLeft, LFTuning::BreathRecoverySeconds, 0.0001f);
	}

	// A breath that had a kill line, because a bend to a known man was clear, and was let go.
	{
		FFight Fight(TArray<ELFMan>({ ELFMan::Teague }));
		const int32 Teague = LFIndex(ELFMan::Teague);

		Fight.TickFrames(Look(Fight.Sim.Man(Teague).Chest(), true), 5);
		TestEqual(TEXT("aimed at a hiding man without the bend key, the line drawn is straight and kills nobody"), Fight.Sim.Preview().End, ELFShotEnd::Nothing);
		TestTrue(TEXT("but his secret is known and a curve is clear, so the breath has a kill line"), Fight.Sim.Player().bBreathHadKillLine);

		Fight.Tick(Idle);
		TestEqual(TEXT("that breath, let go, is a held breath"), Fight.Record.BreathsHeld, 1);
		TestEqual(TEXT("and it is counted as one that had a kill line"), Fight.Record.BreathsHeldWithKillLine, 1);
		TestTrue(TEXT("the LeftStill event says there was a kill line"), Fight.Log.Last().bFlag);
		TestEqual(TEXT("nobody died of it"), Fight.Record.MenDead(), 0);

		// The next breath starts clean.
		TestTrue(TEXT("the player can go still again after the wait"), Fight.WaitUntilStill(Hold));
		TestFalse(TEXT("a new breath starts with no kill line"), Fight.Sim.Player().bBreathHadKillLine);
		Fight.Tick(Idle);
		TestEqual(TEXT("the second breath is counted"), Fight.Record.BreathsHeld, 2);
		TestEqual(TEXT("the second breath had no kill line"), Fight.Record.BreathsHeldWithKillLine, 1);
	}

	// A breath that had a kill line because a man was leaned out in the open.
	{
		FFight Fight;
		const int32 Teague = LFIndex(ELFMan::Teague);

		TestTrue(TEXT("Teague leans out within ten seconds"), Fight.TickUntil(Idle, 10.0f, [&Fight, Teague]() { return Fight.Sim.Man(Teague).State == ELFManState::LeanedOut; }));
		Fight.Tick(Look(Fight.Sim.Man(Teague).Chest(), true));

		TestTrue(TEXT("the player is still, looking at a man leaned out"), Fight.Sim.Player().bStill);
		TestFalse(TEXT("the line drawn at a man in the open is straight"), Fight.Sim.Preview().bBent);
		TestEqual(TEXT("the line drawn at a man in the open would kill"), Fight.Sim.Preview().End, ELFShotEnd::Killed);
		TestEqual(TEXT("the line drawn at Teague would kill Teague"), Fight.Sim.Preview().Man, Teague);
		TestTrue(TEXT("so the breath has a kill line"), Fight.Sim.Player().bBreathHadKillLine);

		Fight.Tick(Idle);
		TestEqual(TEXT("the player let go: one held breath"), Fight.Record.BreathsHeld, 1);
		TestEqual(TEXT("with a kill line"), Fight.Record.BreathsHeldWithKillLine, 1);
		TestEqual(TEXT("and all five rounds"), Fight.Record.LiveRounds(), LFStartingRounds);
		TestEqual(TEXT("and nobody dead"), Fight.Record.MenDead(), 0);
	}

	// An empty gun has no fire to hold: a breath on a known, rattled man is held, but not with a kill line.
	{
		FFight Fight(TArray<ELFMan>({ ELFMan::Teague }));
		const FLFFightSim& Sim = Fight.Sim;
		const int32 Teague = LFIndex(ELFMan::Teague);

		// The lamp, two into the planks, the winch (which starts the rattled clock again), one more into the planks.
		for (int32 Round = 0; Round < LFStartingRounds; ++Round)
		{
			TestTrue(*FString::Printf(TEXT("empty gun: the player can go still for round %d"), Round + 1), Fight.WaitUntilStill(Hold));

			FVector Aim = FloorAim();
			if (Round == 0)
			{
				Aim = LFDeck::PropCentre(ELFProp::Lamp);
			}
			else if (Round == 3)
			{
				TestTrue(TEXT("empty gun: there is a line that meets the winch and hits nobody"), FindQuietWinchAim(Sim, Aim));
			}

			Fight.Tick(Look(Aim, true));
			Fight.Tick(Firing(Look(Aim, true)));
		}

		TestEqual(TEXT("empty gun: no live round left"), Fight.Record.LiveRounds(), 0);
		TestEqual(TEXT("empty gun: Teague, whose secret is known, is Rattled"), Sim.Man(Teague).State, ELFManState::Rattled);
		TestFalse(TEXT("empty gun: with a man to call, no restart is pending"), Sim.IsRestartPending());

		const int32 HeldBefore = Fight.Record.BreathsHeld;
		const int32 KillLinesBefore = Fight.Record.BreathsHeldWithKillLine;

		TestTrue(TEXT("empty gun: the player can go still on Teague"), Fight.WaitUntilStill(Look(Sim.Man(Teague).Chest(), true)));
		Fight.TickFrames(Look(Sim.Man(Teague).Chest(), true), 5);
		TestEqual(TEXT("empty gun: Teague is the man in the aim"), Sim.AimedMan(), Teague);
		TestTrue(TEXT("empty gun: he can be called, and a curve to him is clear"), Sim.CanCall() && Sim.CanBend());
		TestFalse(TEXT("empty gun: with no round to fire, the breath has no kill line"), Sim.Player().bBreathHadKillLine);

		Fight.Tick(Idle);
		TestEqual(TEXT("empty gun: letting go is a held breath"), Fight.Record.BreathsHeld, HeldBefore + 1);
		TestEqual(TEXT("empty gun: but not one that held fire on a kill line"), Fight.Record.BreathsHeldWithKillLine, KillLinesBefore);
		if (Fight.Log.Num() > 0)
		{
			TestEqual(TEXT("empty gun: the last thing said is LeftStill:LetGo"), EventWord(Fight.Log.Last()), FString(TEXT("LeftStill:LetGo")));
			TestFalse(TEXT("empty gun: the LeftStill event says there was no kill line"), Fight.Log.Last().bFlag);
		}
	}

	return true;
}

// --- Keys that do nothing unless the player is still ---------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFightNotStillTest, "LowFerry.Rules.Fight.NotStill", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFFightNotStillTest::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;

	FFight Fight(AllFour());
	const FVector AtTeague = Fight.Sim.Man(ELFMan::Teague).Chest();

	Fight.Tick(Firing(Look(FloorAim(), false)));
	Fight.Tick(Calling(Look(AtTeague, false)));
	Fight.Tick(Firing(Bending(Look(AtTeague, false))));

	TestEqual(TEXT("fire and call pressed while not still say nothing"), Fight.Said(), FString());
	TestEqual(TEXT("fire pressed while not still spends no round"), Fight.Record.LiveRounds(), LFStartingRounds);
	TestEqual(TEXT("fire pressed while not still files no shot"), Fight.Record.RoundsFired(), 0);
	TestEqual(TEXT("fire pressed while not still kills nobody"), Fight.Record.MenDead(), 0);
	TestEqual(TEXT("call pressed while not still backs nobody down"), Fight.Record.MenStanding(), LFManCount);
	TestEqual(TEXT("nobody is aimed at while not still"), Fight.Sim.AimedMan(), -1);
	TestFalse(TEXT("nobody can be called while not still"), Fight.Sim.CanCall());

	// The same during the wait after a breath, with the still key held.
	Fight.Tick(Look(FloorAim(), true));
	Fight.Tick(Look(FloorAim(), false));
	Fight.Tick(Firing(Look(AtTeague, true)));
	Fight.Tick(Calling(Look(AtTeague, true)));

	TestEqual(TEXT("fire and call pressed during the wait say nothing more"), Fight.Said(), FString(TEXT("WentStill LeftStill:LetGo")));
	TestFalse(TEXT("the player is not still during the wait"), Fight.Sim.Player().bStill);
	TestEqual(TEXT("fire pressed during the wait spends no round"), Fight.Record.LiveRounds(), LFStartingRounds);
	TestEqual(TEXT("call pressed during the wait backs nobody down"), Fight.Record.MenStanding(), LFManCount);

	return true;
}

// --- A bend that cannot be made ---------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFightDryFireTest, "LowFerry.Rules.Fight.DryFire", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFFightDryFireTest::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;

	FFight Fight(TArray<ELFMan>({ ELFMan::Teague }));
	const FLFFightSim& Sim = Fight.Sim;
	const int32 Teague = LFIndex(ELFMan::Teague);

	// Tucked into the gap between the wheelhouse and the saloon wall, there is no way round:
	// left, right and over all run into the wheelhouse.
	const int32 WheelhouseIndex = LFDeck::FindProp(ELFProp::Wheelhouse);
	if (!TestTrue(TEXT("the deck has a wheelhouse"), LFDeck::StaticShapes().IsValidIndex(WheelhouseIndex)))
	{
		return true;
	}
	const FLFShape& Wheelhouse = LFDeck::StaticShapes()[WheelhouseIndex];
	const double NorthFace = Wheelhouse.Center.X + Wheelhouse.HalfSize.X;
	const FVector Tucked((NorthFace + LFDeck::FloorBounds().Max.X) * 0.5, Wheelhouse.Center.Y, LFDeck::FloorZ + LFDeck::PlayerEye);
	const FVector AtTeague = Sim.Man(Teague).Chest();

	Fight.Tick(Bending(LookFrom(Tucked, AtTeague, true)));
	TestTrue(TEXT("the player is still"), Sim.Player().bStill);
	TestEqual(TEXT("Teague is the man in the aim, wheelhouse or no wheelhouse"), Sim.AimedMan(), Teague);
	TestTrue(TEXT("his secret is known, so he can be called"), Sim.CanCall());
	TestFalse(TEXT("no curve to him is clear, so CanBend() is false"), Sim.CanBend());
	TestFalse(TEXT("bend held with no clear curve: the plan is not valid"), Sim.Preview().bValid);
	TestTrue(TEXT("bend held with no clear curve: the plan is still a bent one"), Sim.Preview().bBent);
	TestEqual(TEXT("bend held with no clear curve: there is no line to draw"), Sim.Preview().Points.Num(), 0);

	Fight.Tick(Firing(Bending(LookFrom(Tucked, AtTeague, true))));
	TestEqual(TEXT("firing a bend that cannot be made says DryFire and nothing else"), Fight.Said(), FString(TEXT("WentStill DryFire")));
	TestTrue(TEXT("a dry fire does not end the stillness"), Sim.Player().bStill);
	TestEqual(TEXT("a dry fire spends no round"), Fight.Record.LiveRounds(), LFStartingRounds);
	TestEqual(TEXT("a dry fire files no shot"), Fight.Record.RoundsFired(), 0);

	// Let the bend key go and there is a straight line again, into the wheelhouse.
	Fight.Tick(LookFrom(Tucked, AtTeague, true));
	TestTrue(TEXT("without the bend key the plan is valid"), Sim.Preview().bValid);
	TestFalse(TEXT("without the bend key the plan is straight"), Sim.Preview().bBent);
	TestTrue(TEXT("the straight line stops in the wheelhouse"), Sim.Preview().Touched == TArray<ELFProp>({ ELFProp::Wheelhouse }));
	TestFalse(TEXT("CanBend() is false whether or not the bend key is held"), Sim.CanBend());

	const int32 Before = Fight.Log.Num();
	Fight.Tick(Firing(LookFrom(Tucked, AtTeague, true)));
	TestEqual(TEXT("the straight shot fires"), Fight.Said(Before), FString(TEXT("Fired LeftStill:Fired")));
	TestEqual(TEXT("the straight shot spends one round"), Fight.Record.LiveRounds(), LFStartingRounds - 1);
	if (TestEqual(TEXT("the straight shot is filed"), Fight.Record.RoundsFired(), 1))
	{
		TestTrue(TEXT("the shot filed stopped in the wheelhouse"), Fight.Record.Shots[0].Touched == TArray<ELFProp>({ ELFProp::Wheelhouse }));
		TestEqual(TEXT("the shot filed hit nobody"), Fight.Record.Shots[0].End, ELFShotEnd::Nothing);
	}

	return true;
}

// --- The lamp ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFightLampTest, "LowFerry.Rules.Fight.Lamp", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFFightLampTest::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;

	FFight Fight;
	const FLFFightSim& Sim = Fight.Sim;
	const FLFFightInput AtLamp = Look(LFDeck::PropCentre(ELFProp::Lamp), true);
	const FLFFightInput Idle = Look(FloorAim(), false);

	Fight.Tick(AtLamp);
	TestTrue(TEXT("aimed at the lamp, the line drawn goes through the lamp"), Sim.Preview().bValid && Sim.Preview().bThroughLamp);
	TestEqual(TEXT("aimed at the lamp, the line drawn would hit nobody"), Sim.Preview().End, ELFShotEnd::Nothing);

	Fight.Tick(Firing(AtLamp));
	const int32 LampFrame = Fight.Frames;
	TestEqual(TEXT("a round through the lamp: fired, lamp out, every man rattled, stillness ended"), Fight.Said(),
		FString(TEXT("WentStill Fired LampOut ManRattled:Teague ManRattled:Pike ManRattled:Marrow ManRattled:Reese LeftStill:Fired")));

	TestEqual(TEXT("one round fired"), Fight.Record.RoundsFired(), 1);
	TestEqual(TEXT("one round spent"), Fight.Record.LiveRounds(), LFStartingRounds - 1);
	TestTrue(TEXT("the record says the lamp is out"), Fight.Record.bLampOut);
	TestFalse(TEXT("the winch was not touched"), Fight.Record.bWinchTripped);
	TestEqual(TEXT("nobody is dead"), Fight.Record.MenDead(), 0);
	TestEqual(TEXT("all four are still standing"), Fight.Record.MenStanding(), LFManCount);
	if (Fight.Record.Shots.Num() == 1)
	{
		const FLFShotRecord& Shot = Fight.Record.Shots[0];
		TestEqual(TEXT("the shot came from chamber 0"), Shot.Chamber, 0);
		TestFalse(TEXT("the shot was straight"), Shot.bBent);
		TestEqual(TEXT("the shot did not bounce"), Shot.Bounces, 0);
		TestTrue(TEXT("the shot touched the lamp and nothing else"), Shot.Touched == TArray<ELFProp>({ ELFProp::Lamp }));
		TestTrue(TEXT("the shot is the one that put the lamp out"), Shot.bPutOutLamp);
		TestFalse(TEXT("the shot did not trip the winch"), Shot.bTrippedWinch);
		TestEqual(TEXT("the shot ended in nothing"), Shot.End, ELFShotEnd::Nothing);
		TestEqual(TEXT("the shot hit no man"), Shot.Man, -1);
	}

	const int32 FiredIndex = Fight.Find(ELFFightEventType::Fired);
	if (Fight.Log.IsValidIndex(FiredIndex))
	{
		TestTrue(TEXT("the Fired event carries the line that was drawn"), Fight.Log[FiredIndex].Plan.bValid && Fight.Log[FiredIndex].Plan.bThroughLamp);
		TestTrue(TEXT("the Fired event carries the shot that was filed"), Fight.Log[FiredIndex].Shot.bPutOutLamp && Fight.Log[FiredIndex].Shot.Chamber == 0);
		TestEqual(TEXT("the Fired event starts at the muzzle"), Fight.Log[FiredIndex].From, StartEye(), 0.01f);
	}

	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		const FLFManSim& Man = Sim.Man(Index);
		TestEqual(*FString::Printf(TEXT("%s is Rattled"), ManName(Index)), Man.State, ELFManState::Rattled);
		TestEqual(*FString::Printf(TEXT("%s has about RattledSeconds of it left"), ManName(Index)), Man.RattledLeft, LFTuning::RattledSeconds, 0.05f);
		TestTrue(*FString::Printf(TEXT("%s, already at his first cover, stays crouched behind it"), ManName(Index)), Man.IsCrouched() && Man.Cover == 0 && !Man.bMoving);
		TestEqual(*FString::Printf(TEXT("%s's word is \"rattled\""), ManName(Index)), Fight.Word(Index), FString(TEXT("rattled")));
		TestFalse(*FString::Printf(TEXT("%s's hand cannot be hit while he is rattled"), ManName(Index)), Fight.HandOut(Index));
	}
	TestEqual(TEXT("firing costs the wait"), Sim.Player().RecoveryLeft, LFTuning::BreathRecoverySeconds, 0.0001f);
	TestEqual(TEXT("firing is not a held breath"), Fight.Record.BreathsHeld, 0);

	// The lamp only goes out once.
	TestTrue(TEXT("the player can go still again"), Fight.WaitUntilStill(AtLamp));
	const int32 BeforeSecond = Fight.Log.Num();
	Fight.Tick(Firing(AtLamp));
	TestEqual(TEXT("a second round through the dead lamp rattles nobody and puts nothing out"), Fight.Said(BeforeSecond), FString(TEXT("Fired LeftStill:Fired")));
	if (TestEqual(TEXT("two rounds fired"), Fight.Record.RoundsFired(), 2))
	{
		TestFalse(TEXT("the second shot did not put the lamp out"), Fight.Record.Shots[1].bPutOutLamp);
		TestTrue(TEXT("the second shot still passed through the lamp"), Fight.Record.Shots[1].Touched == TArray<ELFProp>({ ELFProp::Lamp }));
	}
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		TestTrue(*FString::Printf(TEXT("%s's rattled clock was not reset by the second round"), ManName(Index)),
			Sim.Man(Index).RattledLeft < LFTuning::RattledSeconds - LFTuning::BreathRecoverySeconds + 0.1f);
	}

	// Rattled men do not shoot, and their nerve comes back after RattledSeconds on their own clocks.
	const int32 BeforeSteady = Fight.Log.Num();
	TestTrue(TEXT("every man steadies"), Fight.TickUntil(Idle, LFTuning::RattledSeconds + 1.0f, [&Fight]() { return Fight.Count(ELFFightEventType::ManSteadied) == LFManCount; }));
	TestEqual(TEXT("the four steady together, in order, and nothing else happens meanwhile"), Fight.Said(BeforeSteady),
		FString(TEXT("ManSteadied:Teague ManSteadied:Pike ManSteadied:Marrow ManSteadied:Reese")));
	TestTrue(*FString::Printf(TEXT("they steady RattledSeconds after the lamp went out (after %d frames)"), Fight.Frames - LampFrame), FramesMatch(Fight.Frames - LampFrame, LFTuning::RattledSeconds));
	TestEqual(TEXT("no man fired while rattled"), Fight.Count(ELFFightEventType::ManFired) + Fight.Count(ELFFightEventType::ManHeldFire), 0);
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		const FLFManSim& Man = Sim.Man(Index);
		TestEqual(*FString::Printf(TEXT("%s is Hiding again"), ManName(Index)), Man.State, ELFManState::Hiding);
		TestTrue(*FString::Printf(TEXT("%s has a fresh hide between HideMinSeconds and HideMaxSeconds"), ManName(Index)), IsHideTime(Man.TimeLeft));
		TestEqual(*FString::Printf(TEXT("%s's shots from this cover start again from none"), ManName(Index)), Man.ShotsFromCover, 0);
	}

	return true;
}

// --- The whole fight with two rounds and nobody dead ---------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFightTalkDownTest, "LowFerry.Rules.Fight.TalkThemAllDown", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFFightTalkDownTest::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;

	FFight Fight(AllFour());
	const FLFFightSim& Sim = Fight.Sim;
	const FLFFightInput AtLamp = Look(LFDeck::PropCentre(ELFProp::Lamp), true);
	const int32 Reese = LFIndex(ELFMan::Reese);

	// One round through the lamp: everyone is rattled for RattledSeconds.
	Fight.Tick(AtLamp);
	Fight.Tick(Firing(AtLamp));
	TestEqual(TEXT("the lamp rattles all four"), Fight.Count(ELFFightEventType::ManRattled), LFManCount);

	// Three calls fit inside that one window, each a full wait after the last.
	for (int32 Target = 0; Target < 3; ++Target)
	{
		TestTrue(*FString::Printf(TEXT("the player can go still to call %s"), ManName(Target)), Fight.WaitUntilStill(Look(Sim.Man(Target).Chest(), true)));
		TestEqual(*FString::Printf(TEXT("%s is the man in the aim"), ManName(Target)), Sim.AimedMan(), Target);
		TestTrue(*FString::Printf(TEXT("%s can be called: his secret is known"), ManName(Target)), Sim.CanCall());
		TestEqual(*FString::Printf(TEXT("%s is still Rattled when his call comes"), ManName(Target)), Sim.Man(Target).State, ELFManState::Rattled);

		const int32 Before = Fight.Log.Num();
		Fight.Tick(Calling(Look(Sim.Man(Target).Chest(), true)));

		TestEqual(*FString::Printf(TEXT("calling %s: called, backed down, stillness ended"), ManName(Target)), Fight.Said(Before),
			FString::Printf(TEXT("Called:%s ManBackedDown:%s LeftStill:Called"), ManName(Target), ManName(Target)));
		if (Fight.Log.IsValidIndex(Before))
		{
			TestTrue(*FString::Printf(TEXT("the Called event for %s says he backed down"), ManName(Target)), Fight.Log[Before].bFlag);
		}
		TestEqual(*FString::Printf(TEXT("%s's fate is BackedDown"), ManName(Target)), Fight.Record.Fate[Target], ELFManFate::BackedDown);
		TestEqual(*FString::Printf(TEXT("%s is Leaving"), ManName(Target)), Sim.Man(Target).State, ELFManState::Leaving);
		TestFalse(*FString::Printf(TEXT("%s has dropped his gun"), ManName(Target)), Sim.Man(Target).bArmed);
	}

	TestEqual(TEXT("three men backed down inside one rattled window"), Fight.Count(ELFFightEventType::ManBackedDown), 3);
	TestEqual(TEXT("still only one round fired"), Fight.Record.RoundsFired(), 1);
	TestFalse(TEXT("the fight is not won with Reese standing"), Sim.IsWon());

	// A fourth call cannot land inside the same window: what is left of it is shorter than the wait.
	TestEqual(TEXT("Reese is still Rattled just after the third call"), Sim.Man(Reese).State, ELFManState::Rattled);
	TestTrue(TEXT("Reese has some of the window left just after the third call"), Sim.Man(Reese).RattledLeft > 0.0f);
	TestTrue(TEXT("but less than BreathRecoverySeconds: the player cannot be still again in time"), Sim.Man(Reese).RattledLeft < LFTuning::BreathRecoverySeconds);

	TestTrue(TEXT("the player can go still a fourth time"), Fight.WaitUntilStill(Look(Sim.Man(Reese).Chest(), true)));
	TestTrue(TEXT("by then Reese is no longer Rattled"), Sim.Man(Reese).State != ELFManState::Rattled);
	TestEqual(TEXT("Reese steadied before the player could be still again"), Fight.Count(ELFFightEventType::ManSteadied, Reese), 1);
	TestEqual(TEXT("Reese is still standing"), Fight.Record.Fate[Reese], ELFManFate::Standing);

	// So the second round goes into the winch.
	FVector WinchAim = FVector::ZeroVector;
	if (!TestTrue(TEXT("there is a line that meets the winch and hits nobody"), FindQuietWinchAim(Sim, WinchAim)))
	{
		return true;
	}
	Fight.Tick(Look(WinchAim, true));
	TestTrue(TEXT("the line drawn meets the winch"), Sim.Player().bStill && Sim.Preview().bHitsWinch);
	TestEqual(TEXT("the line drawn hits nobody"), Sim.Preview().End, ELFShotEnd::Nothing);

	const int32 BeforeWinch = Fight.Log.Num();
	Fight.Tick(Firing(Look(WinchAim, true)));
	TestEqual(TEXT("a round into the winch: fired, winch tripped, the one man left is rattled"), Fight.Said(BeforeWinch),
		FString(TEXT("Fired WinchTripped ManRattled:Reese LeftStill:Fired")));
	TestTrue(TEXT("the record says the winch is tripped"), Fight.Record.bWinchTripped);
	TestEqual(TEXT("two rounds fired"), Fight.Record.RoundsFired(), 2);
	TestEqual(TEXT("Reese is Rattled again"), Sim.Man(Reese).State, ELFManState::Rattled);

	// And the fourth call lands in the second window.
	TestTrue(TEXT("the player can go still a fifth time"), Fight.WaitUntilStill(Look(Sim.Man(Reese).Chest(), true)));
	TestTrue(TEXT("Reese can be called"), Sim.AimedMan() == Reese && Sim.CanCall());
	const int32 BeforeLast = Fight.Log.Num();
	Fight.Tick(Calling(Look(Sim.Man(Reese).Chest(), true)));
	TestEqual(TEXT("calling Reese: called, backed down, stillness ended, won"), Fight.Said(BeforeLast),
		FString(TEXT("Called:Reese ManBackedDown:Reese LeftStill:Called Won")));

	TestTrue(TEXT("the fight is won"), Sim.IsWon());
	TestFalse(TEXT("a won fight is not about to restart"), Sim.IsRestartPending());
	TestFalse(TEXT("the player is not still once the fight is won"), Sim.Player().bStill);
	TestEqual(TEXT("exactly two rounds were fired"), Fight.Record.RoundsFired(), 2);
	TestEqual(TEXT("three rounds are left"), Fight.Record.LiveRounds(), LFStartingRounds - 2);
	TestEqual(TEXT("exactly two Fired events"), Fight.Count(ELFFightEventType::Fired), 2);
	TestEqual(TEXT("nobody is dead"), Fight.Record.MenDead(), 0);
	TestEqual(TEXT("nobody is forgotten"), Fight.Record.MenForgotten(), 0);
	TestEqual(TEXT("four men backed down"), Fight.Count(ELFFightEventType::ManBackedDown), LFManCount);
	TestEqual(TEXT("the fight was won once"), Fight.Count(ELFFightEventType::Won), 1);
	TestEqual(TEXT("it was won on the first attempt"), Sim.Attempt(), 1);
	TestEqual(TEXT("the night has moved on to Aftermath"), Fight.Record.Phase, ELFPhase::Aftermath);
	TestEqual(TEXT("the phone is ringing"), Fight.Record.Phone, ELFPhoneState::Ringing);
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		TestEqual(*FString::Printf(TEXT("%s's fate is BackedDown"), ManName(Index)), Fight.Record.Fate[Index], ELFManFate::BackedDown);
		TestTrue(*FString::Printf(TEXT("%s is in town afterwards"), ManName(Index)), Fight.Record.IsHere(LFManAt(Index)));
	}

	// The fight is won, but Reese has only just turned to go. He keeps walking, at full speed, until he is off the deck.
	TestEqual(TEXT("Reese is Leaving when the fight is won"), Sim.Man(Reese).State, ELFManState::Leaving);
	TestTrue(TEXT("IsAnyoneLeaving() is true while he walks"), Sim.IsAnyoneLeaving());
	TestEqual(TEXT("the three called earlier are already off the deck"), Fight.Count(ELFFightEventType::ManGone), 3);

	const FVector ReeseFrom = Sim.Man(Reese).Feet;
	const float WalkSeconds = static_cast<float>(FVector::Dist(ReeseFrom, LFDeck::GangwayTop()) + FVector::Dist(LFDeck::GangwayTop(), LFDeck::GangwayBottom())) / LFTuning::ManRunSpeed;
	const int32 WonFrame = Fight.Frames;
	const int32 AfterWon = Fight.Log.Num();
	const FLFFightInput Everything = Calling(Firing(Bending(Look(FloorAim(), true))));

	Fight.TickFrames(Everything, 30);
	TestFalse(TEXT("half a second after the win Reese has moved from where he stood"), Sim.Man(Reese).Feet.Equals(ReeseFrom, 1.0));
	TestEqual(TEXT("and he is still Leaving"), Sim.Man(Reese).State, ELFManState::Leaving);

	TestTrue(TEXT("Reese walks off the deck after the win"), Fight.TickUntil(Everything, WalkSeconds + 5.0f, [&Sim, Reese]() { return Sim.Man(Reese).State == ELFManState::Gone; }));
	TestTrue(*FString::Printf(TEXT("his walk takes the distance divided by ManRunSpeed (it took %d frames)"), Fight.Frames - WonFrame), FMath::Abs((Fight.Frames - WonFrame) - FramesFor(WalkSeconds)) <= FrameSlack + 2);
	TestFalse(TEXT("IsAnyoneLeaving() is false once he is gone"), Sim.IsAnyoneLeaving());

	Fight.TickFrames(Everything, 60);
	TestEqual(TEXT("after the win, with every key held, the only thing said is that Reese is gone"), Fight.Said(AfterWon), FString(TEXT("ManGone:Reese")));
	TestTrue(TEXT("the fight stays won"), Sim.IsWon());
	TestEqual(TEXT("the fight was still won only once"), Fight.Count(ELFFightEventType::Won), 1);
	TestFalse(TEXT("the player cannot go still after the win"), Sim.Player().bStill);
	TestEqual(TEXT("the walk-off fires no round"), Fight.Record.RoundsFired(), 2);
	TestEqual(TEXT("the walk-off leaves the night in Aftermath"), Fight.Record.Phase, ELFPhase::Aftermath);
	TestEqual(TEXT("the walk-off leaves the phone ringing"), Fight.Record.Phone, ELFPhoneState::Ringing);
	TestEqual(TEXT("the walk-off starts no new attempt"), Sim.Attempt(), 1);
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		TestEqual(*FString::Printf(TEXT("after the walk-off %s's fate is still BackedDown"), ManName(Index)), Fight.Record.Fate[Index], ELFManFate::BackedDown);
		TestEqual(*FString::Printf(TEXT("after the walk-off %s is Gone"), ManName(Index)), Sim.Man(Index).State, ELFManState::Gone);
	}

	return true;
}

// --- A call to a man who has not lost his nerve ---------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFightCallNotRattledTest, "LowFerry.Rules.Fight.CallNotRattled", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFFightCallNotRattledTest::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;

	FFight Fight(TArray<ELFMan>({ ELFMan::Teague }));
	const FLFFightSim& Sim = Fight.Sim;
	const int32 Teague = LFIndex(ELFMan::Teague);
	const FLFFightInput AtLamp = Look(LFDeck::PropCentre(ELFProp::Lamp), true);
	const FLFFightInput Idle = Look(FloorAim(), false);
	const FVector WhereHeHid = Sim.Man(Teague).Chest();

	Fight.Tick(Look(WhereHeHid, true));
	TestEqual(TEXT("Teague is the man in the aim, cover or no cover"), Sim.AimedMan(), Teague);
	TestTrue(TEXT("Teague can be called: the player is still, he is aimed at and his secret is known"), Sim.CanCall());
	TestEqual(TEXT("Teague is waiting, not rattled"), Fight.Word(Teague), FString(TEXT("waiting")));

	Fight.Tick(Calling(Look(WhereHeHid, true)));
	TestEqual(TEXT("calling a man who is not rattled: he hears it, and the breath is spent"), Fight.Said(), FString(TEXT("WentStill Called:Teague LeftStill:Called")));
	if (Fight.Log.Num() == 3)
	{
		TestFalse(TEXT("the Called event says he did not back down"), Fight.Log[1].bFlag);
		TestEqual(TEXT("the Called event names Teague"), Fight.Log[1].Man, Teague);
	}
	TestEqual(TEXT("Teague is still standing"), Fight.Record.Fate[Teague], ELFManFate::Standing);
	TestEqual(TEXT("Teague carries on Hiding"), Sim.Man(Teague).State, ELFManState::Hiding);
	TestTrue(TEXT("Teague still has his gun"), Sim.Man(Teague).bArmed);
	TestFalse(TEXT("the call ended the stillness"), Sim.Player().bStill);
	TestEqual(TEXT("the call costs the wait"), Sim.Player().RecoveryLeft, LFTuning::BreathRecoverySeconds, 0.0001f);
	TestEqual(TEXT("a call is not a held breath"), Fight.Record.BreathsHeld, 0);
	TestEqual(TEXT("a call costs no round"), Fight.Record.LiveRounds(), LFStartingRounds);

	// He can still be backed down later, once something has rattled him.
	TestTrue(TEXT("the player can go still again"), Fight.WaitUntilStill(AtLamp));
	Fight.Tick(Firing(AtLamp));
	TestEqual(TEXT("the lamp rattles Teague"), Sim.Man(Teague).State, ELFManState::Rattled);

	TestTrue(TEXT("the player can go still a third time"), Fight.WaitUntilStill(Look(WhereHeHid, true)));
	TestEqual(TEXT("Teague's word is now \"rattled\""), Fight.Word(Teague), FString(TEXT("rattled")));
	const int32 Before = Fight.Log.Num();
	Fight.Tick(Calling(Look(WhereHeHid, true)));
	TestEqual(TEXT("the same call to the same man, rattled: he backs down"), Fight.Said(Before), FString(TEXT("Called:Teague ManBackedDown:Teague LeftStill:Called")));
	if (Fight.Log.IsValidIndex(Before))
	{
		TestTrue(TEXT("the Called event says he backed down"), Fight.Log[Before].bFlag);
	}
	TestEqual(TEXT("Teague's fate is BackedDown"), Fight.Record.Fate[Teague], ELFManFate::BackedDown);
	TestEqual(TEXT("Teague is Leaving"), Sim.Man(Teague).State, ELFManState::Leaving);
	TestFalse(TEXT("Teague has dropped his gun"), Sim.Man(Teague).bArmed);

	// A man walking off is out of it: he cannot be aimed at, called or shot.
	TestTrue(TEXT("the player can go still a fourth time"), Fight.WaitUntilStill(Look(WhereHeHid, true)));
	TestEqual(TEXT("aimed at where Teague hid, nobody is in the aim"), Sim.AimedMan(), -1);
	TestFalse(TEXT("with nobody in the aim nobody can be called"), Sim.CanCall());
	TestEqual(TEXT("a man walking off has no word"), Fight.Word(Teague), FString());
	TestTrue(TEXT("a man walking off has no shapes in the scene"), Fight.Body(Teague) == nullptr && Fight.Hand(Teague) == nullptr);

	Fight.Tick(Look(Sim.Man(Teague).Chest(), true));
	TestEqual(TEXT("aimed straight at the man walking off, nobody is in the aim"), Sim.AimedMan(), -1);
	TestEqual(TEXT("a line drawn straight at the man walking off hits nobody"), Sim.Preview().End, ELFShotEnd::Nothing);

	const int32 BeforeIdleCall = Fight.Log.Num();
	Fight.Tick(Calling(Look(Sim.Man(Teague).Chest(), true)));
	TestEqual(TEXT("calling at the man walking off does nothing at all"), Fight.Said(BeforeIdleCall), FString());
	TestTrue(TEXT("and does not end the stillness"), Sim.Player().bStill);

	TestTrue(TEXT("Teague reaches the foot of the gangway"), Fight.TickUntil(Idle, 10.0f, [&Sim, Teague]() { return Sim.Man(Teague).State == ELFManState::Gone; }));
	TestEqual(TEXT("ManGone is said once for Teague"), Fight.Count(ELFFightEventType::ManGone, Teague), 1);
	TestEqual(TEXT("Teague ends at the foot of the gangway"), Sim.Man(Teague).Feet, LFDeck::GangwayBottom(), 0.01f);
	TestEqual(TEXT("the scene now holds the deck and three men"), Sim.Scene().Shapes.Num(), LFDeck::StaticShapes().Num() + 2 * (LFManCount - 1));
	TestFalse(TEXT("one man gone does not win the fight"), Sim.IsWon());
	TestEqual(TEXT("the record is still in the Fight phase"), Fight.Record.Phase, ELFPhase::Fight);

	return true;
}

// --- A call to a stranger ------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFightCallUnknownTest, "LowFerry.Rules.Fight.CallUnknown", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFFightCallUnknownTest::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;

	// Pike's secret is known. Teague's is not.
	FFight Fight(TArray<ELFMan>({ ELFMan::Pike }));
	const FLFFightSim& Sim = Fight.Sim;
	const int32 Teague = LFIndex(ELFMan::Teague);
	const FLFFightInput AtLamp = Look(LFDeck::PropCentre(ELFProp::Lamp), true);

	Fight.Tick(AtLamp);
	Fight.Tick(Firing(AtLamp));
	TestTrue(TEXT("the player can go still again"), Fight.WaitUntilStill(Look(Sim.Man(Teague).Chest(), true)));

	TestEqual(TEXT("Teague is the man in the aim"), Sim.AimedMan(), Teague);
	TestEqual(TEXT("Teague is Rattled: a call would land if there were anything to call"), Sim.Man(Teague).State, ELFManState::Rattled);
	TestFalse(TEXT("CanCall() is false for a man whose secret is not known"), Sim.CanCall());
	TestFalse(TEXT("CanBend() is false for a man whose secret is not known"), Sim.CanBend());

	const int32 Before = Fight.Log.Num();
	Fight.Tick(Calling(Look(Sim.Man(Teague).Chest(), true)));
	TestEqual(TEXT("the call key at a stranger says nothing"), Fight.Said(Before), FString());
	TestTrue(TEXT("the call key at a stranger does not end the stillness"), Sim.Player().bStill);
	TestEqual(TEXT("Teague is still standing"), Fight.Record.Fate[Teague], ELFManFate::Standing);
	TestEqual(TEXT("Teague is still Rattled, behind his cover"), Sim.Man(Teague).State, ELFManState::Rattled);
	TestEqual(TEXT("nobody backed down"), Fight.Count(ELFFightEventType::ManBackedDown), 0);

	return true;
}

// --- A bent round ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFightBendTest, "LowFerry.Rules.Fight.Bend", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFFightBendTest::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;

	const int32 Teague = LFIndex(ELFMan::Teague);
	const int32 Pike = LFIndex(ELFMan::Pike);

	// With Teague's secret.
	{
		FFight Fight(TArray<ELFMan>({ ELFMan::Teague }));
		const FLFFightSim& Sim = Fight.Sim;
		const FVector AtTeague = Sim.Man(Teague).Chest();

		Fight.Tick(Bending(Look(AtTeague, true)));
		TestEqual(TEXT("Teague, hiding, is the man in the aim"), Sim.AimedMan(), Teague);
		TestEqual(TEXT("Teague is Hiding behind his cover"), Sim.Man(Teague).State, ELFManState::Hiding);
		TestTrue(TEXT("CanBend() is true: his secret is known and a curve is clear"), Sim.CanBend());
		TestTrue(TEXT("bend held: the line drawn is valid"), Sim.Preview().bValid);
		TestTrue(TEXT("bend held: the line drawn is bent"), Sim.Preview().bBent);
		TestEqual(TEXT("bend held: the line drawn ends by killing"), Sim.Preview().End, ELFShotEnd::Killed);
		TestEqual(TEXT("bend held: the man it kills is Teague"), Sim.Preview().Man, Teague);
		TestTrue(TEXT("bend held: the line drawn is a curve of many points"), Sim.Preview().Points.Num() > 3);

		// Without the bend key the same aim is a straight line into his cover.
		Fight.Tick(Look(AtTeague, true));
		TestFalse(TEXT("bend not held: the line drawn is straight"), Sim.Preview().bBent);
		TestEqual(TEXT("bend not held: the line drawn hits nobody"), Sim.Preview().End, ELFShotEnd::Nothing);
		TestTrue(TEXT("bend not held: the line drawn stops in cover"), Sim.Preview().Touched == TArray<ELFProp>({ ELFProp::Cover }));
		TestTrue(TEXT("bend not held: CanBend() is still true, so the game can offer it"), Sim.CanBend());

		Fight.Tick(Firing(Bending(Look(AtTeague, true))));
		TestEqual(TEXT("the bent round: fired, Teague killed, stillness ended, and nothing else"), Fight.Said(),
			FString(TEXT("WentStill Fired:Teague ManKilled:Teague LeftStill:Fired")));

		TestEqual(TEXT("Teague's fate is Dead"), Fight.Record.Fate[Teague], ELFManFate::Dead);
		TestTrue(TEXT("Teague is dead in the record"), Fight.Record.IsDead(ELFMan::Teague));
		TestEqual(TEXT("one man is dead"), Fight.Record.MenDead(), 1);
		TestEqual(TEXT("Teague is Down"), Sim.Man(Teague).State, ELFManState::Down);
		TestEqual(TEXT("a dead man has no word"), Fight.Word(Teague), FString());
		TestTrue(TEXT("a dead man has no shapes in the scene"), Fight.Body(Teague) == nullptr && Fight.Hand(Teague) == nullptr);
		TestEqual(TEXT("one round spent"), Fight.Record.LiveRounds(), LFStartingRounds - 1);
		if (TestEqual(TEXT("one shot filed"), Fight.Record.RoundsFired(), 1))
		{
			const FLFShotRecord& Shot = Fight.Record.Shots[0];
			TestTrue(TEXT("the shot filed was bent"), Shot.bBent);
			TestEqual(TEXT("the shot filed came from chamber 0"), Shot.Chamber, 0);
			TestEqual(TEXT("the shot filed ended with Killed"), Shot.End, ELFShotEnd::Killed);
			TestEqual(TEXT("the shot filed killed Teague"), Shot.Man, Teague);
			TestEqual(TEXT("a bent shot does not bounce"), Shot.Bounces, 0);
		}
		TestEqual(TEXT("the casing in chamber 0 carries Teague's name"), Fight.Record.CasingMan[0], Teague);
		TestEqual(TEXT("chamber 0 is Spent"), Fight.Record.Chambers[0], ELFChamber::Spent);

		const int32 FiredIndex = Fight.Find(ELFFightEventType::Fired);
		if (Fight.Log.IsValidIndex(FiredIndex))
		{
			TestTrue(TEXT("the Fired event carries the bent line"), Fight.Log[FiredIndex].Plan.bBent && Fight.Log[FiredIndex].Plan.bValid);
			TestTrue(TEXT("the Fired event carries the bent shot"), Fight.Log[FiredIndex].Shot.bBent);
		}

		// A quiet kill: the others have not lost their nerve.
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			if (Index != Teague)
			{
				TestEqual(*FString::Printf(TEXT("%s is not rattled by a bent round that killed another man"), ManName(Index)), Sim.Man(Index).State, ELFManState::Hiding);
				TestEqual(*FString::Printf(TEXT("%s is still standing"), ManName(Index)), Fight.Record.Fate[Index], ELFManFate::Standing);
			}
		}
		TestEqual(TEXT("nobody was rattled"), Fight.Count(ELFFightEventType::ManRattled), 0);
		TestFalse(TEXT("the lamp is still lit"), Fight.Record.bLampOut);
		TestFalse(TEXT("the winch is not tripped"), Fight.Record.bWinchTripped);

		// Pike is a stranger: holding bend at him gives the straight line.
		TestTrue(TEXT("the player can go still again"), Fight.WaitUntilStill(Bending(Look(Sim.Man(Pike).Chest(), true))));
		TestEqual(TEXT("Pike is the man in the aim"), Sim.AimedMan(), Pike);
		TestFalse(TEXT("Pike's secret is not known: CanBend() is false"), Sim.CanBend());
		TestTrue(TEXT("bend held at a stranger: the line drawn is the straight one, and valid"), Sim.Preview().bValid && !Sim.Preview().bBent);
		TestEqual(TEXT("bend held at a stranger: the line drawn hits nobody"), Sim.Preview().End, ELFShotEnd::Nothing);
	}

	// The same keys without the secret.
	{
		FFight Fight;
		const FLFFightSim& Sim = Fight.Sim;
		const FVector AtTeague = Sim.Man(Teague).Chest();

		Fight.Tick(Bending(Look(AtTeague, true)));
		TestEqual(TEXT("no secret: Teague is still the man in the aim"), Sim.AimedMan(), Teague);
		TestFalse(TEXT("no secret: CanBend() is false"), Sim.CanBend());
		TestFalse(TEXT("no secret: CanCall() is false"), Sim.CanCall());
		TestTrue(TEXT("no secret, bend held: the line drawn is valid"), Sim.Preview().bValid);
		TestFalse(TEXT("no secret, bend held: the line drawn is straight"), Sim.Preview().bBent);
		TestEqual(TEXT("no secret, bend held: the line drawn hits nobody"), Sim.Preview().End, ELFShotEnd::Nothing);
		TestFalse(TEXT("no secret: the breath has no kill line"), Sim.Player().bBreathHadKillLine);

		Fight.Tick(Firing(Bending(Look(AtTeague, true))));
		TestEqual(TEXT("no secret: the round is fired straight and kills nobody"), Fight.Said(), FString(TEXT("WentStill Fired LeftStill:Fired")));
		TestEqual(TEXT("no secret: nobody is dead"), Fight.Record.MenDead(), 0);
		TestEqual(TEXT("no secret: Teague is still standing"), Fight.Record.Fate[Teague], ELFManFate::Standing);
		TestEqual(TEXT("no secret: Teague carries on Hiding"), Sim.Man(Teague).State, ELFManState::Hiding);
		TestEqual(TEXT("no secret: the round is spent all the same"), Fight.Record.LiveRounds(), LFStartingRounds - 1);
		TestEqual(TEXT("no secret: the casing carries no name"), Fight.Record.CasingMan[0], -1);
		if (TestEqual(TEXT("no secret: one shot filed"), Fight.Record.RoundsFired(), 1))
		{
			TestFalse(TEXT("no secret: the shot filed was straight"), Fight.Record.Shots[0].bBent);
			TestTrue(TEXT("no secret: the shot filed stopped in cover"), Fight.Record.Shots[0].Touched == TArray<ELFProp>({ ELFProp::Cover }));
		}
	}

	return true;
}

// --- A round into a drawing hand -------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFightDisarmTest, "LowFerry.Rules.Fight.Disarm", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFFightDisarmTest::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;

	const FLFFightInput Hold = Look(FloorAim(), true);
	const FLFFightInput Idle = Look(FloorAim(), false);

	// Reese, on the anchor chain's side: a quiet disarm.
	{
		FFight Fight;
		const FLFFightSim& Sim = Fight.Sim;
		const int32 Reese = LFIndex(ELFMan::Reese);

		TestTrue(TEXT("Reese starts to draw"), Fight.TickUntil(Idle, 10.0f, [&Sim, Reese]() { return Sim.Man(Reese).State == ELFManState::Telegraphing && Sim.Man(Reese).Intent == ELFManIntent::Shoot; }));
		TestTrue(*FString::Printf(TEXT("the first draw comes HideMaxSeconds into the fight (frame %d)"), Fight.Frames), FramesMatch(Fight.Frames, LFTuning::HideMaxSeconds));
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			TestTrue(*FString::Printf(TEXT("%s's hand can be hit while he draws"), ManName(Index)), Fight.HandOut(Index));
			TestEqual(*FString::Printf(TEXT("%s's word is \"drawing\""), ManName(Index)), Fight.Word(Index), FString(TEXT("drawing")));
		}

		// Go still, and look for the line in the sim's own table of shapes.
		Fight.Tick(Hold);
		FVector Aim = FVector::ZeroVector;
		const bool bFound = LFShotSolver::FindAim(Sim.Scene(), StartEye(),
			[Reese](const FLFShotPlan& Plan) { return Plan.End == ELFShotEnd::Disarmed && Plan.Man == Reese && Plan.Bounces >= 1; },
			Aim);
		if (!TestTrue(TEXT("there is a bounce line into Reese's drawing hand"), bFound))
		{
			return true;
		}

		Fight.Tick(Look(Aim, true));
		TestEqual(TEXT("the line drawn ends in a gun hand"), Sim.Preview().End, ELFShotEnd::Disarmed);
		TestEqual(TEXT("the hand is Reese's"), Sim.Preview().Man, Reese);
		TestEqual(TEXT("Reese is still drawing: the men's clocks have hardly moved"), Sim.Man(Reese).State, ELFManState::Telegraphing);

		const int32 Before = Fight.Log.Num();
		Fight.Tick(Firing(Look(Aim, true)));
		TestEqual(TEXT("the round into his hand: fired, Reese disarmed, stillness ended, and nothing else"), Fight.Said(Before),
			FString(TEXT("Fired:Reese ManDisarmed:Reese LeftStill:Fired")));

		TestEqual(TEXT("Reese's fate is Disarmed"), Fight.Record.Fate[Reese], ELFManFate::Disarmed);
		TestEqual(TEXT("Reese is Leaving"), Sim.Man(Reese).State, ELFManState::Leaving);
		TestFalse(TEXT("Reese has no gun"), Sim.Man(Reese).bArmed);
		TestTrue(TEXT("a man walking off has no shapes in the scene"), Fight.Body(Reese) == nullptr && Fight.Hand(Reese) == nullptr);
		TestEqual(TEXT("nobody is dead"), Fight.Record.MenDead(), 0);
		TestEqual(TEXT("nobody is forgotten"), Fight.Record.MenForgotten(), 0);
		TestEqual(TEXT("one round spent"), Fight.Record.LiveRounds(), LFStartingRounds - 1);
		if (TestEqual(TEXT("one shot filed"), Fight.Record.RoundsFired(), 1))
		{
			TestEqual(TEXT("the shot filed ended with Disarmed"), Fight.Record.Shots[0].End, ELFShotEnd::Disarmed);
			TestEqual(TEXT("the shot filed disarmed Reese"), Fight.Record.Shots[0].Man, Reese);
			TestTrue(TEXT("the shot filed bounced"), Fight.Record.Shots[0].Bounces >= 1);
			TestEqual(TEXT("no casing carries a name"), Fight.Record.CasingMan[Fight.Record.Shots[0].Chamber], -1);
		}
		TestEqual(TEXT("off the chain nobody is rattled"), Fight.Count(ELFFightEventType::ManRattled), 0);
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			if (Index != Reese)
			{
				TestEqual(*FString::Printf(TEXT("%s carries on drawing"), ManName(Index)), Sim.Man(Index).State, ELFManState::Telegraphing);
			}
		}

		TestTrue(TEXT("Reese walks off the deck"), Fight.TickUntil(Idle, 15.0f, [&Sim, Reese]() { return Sim.Man(Reese).State == ELFManState::Gone; }));
		TestEqual(TEXT("ManGone is said once for Reese"), Fight.Count(ELFFightEventType::ManGone, Reese), 1);
		TestEqual(TEXT("Reese never fired"), Fight.Count(ELFFightEventType::ManFired, Reese), 0);
		TestEqual(TEXT("the other three are still standing"), Fight.Record.MenStanding(), LFManCount - 1);
		TestFalse(TEXT("the fight goes on"), Sim.IsWon());
	}

	// Teague, on the winch's side: the same shot comes off the winch, so it is not quiet.
	{
		FFight Fight;
		const FLFFightSim& Sim = Fight.Sim;
		const int32 Teague = LFIndex(ELFMan::Teague);

		TestTrue(TEXT("Teague starts to draw"), Fight.TickUntil(Idle, 10.0f, [&Sim, Teague]() { return Sim.Man(Teague).State == ELFManState::Telegraphing; }));
		Fight.Tick(Hold);

		FVector Aim = FVector::ZeroVector;
		const bool bFound = LFShotSolver::FindAim(Sim.Scene(), StartEye(),
			[Teague](const FLFShotPlan& Plan) { return Plan.End == ELFShotEnd::Disarmed && Plan.Man == Teague && Plan.bHitsWinch; },
			Aim);
		if (!TestTrue(TEXT("there is a line off the winch into Teague's drawing hand"), bFound))
		{
			return true;
		}

		Fight.Tick(Look(Aim, true));
		const int32 Before = Fight.Log.Num();
		Fight.Tick(Firing(Look(Aim, true)));
		TestEqual(TEXT("off the winch: fired, winch tripped, Teague disarmed, then the other three rattled"), Fight.Said(Before),
			FString(TEXT("Fired:Teague WinchTripped ManDisarmed:Teague ManRattled:Pike ManRattled:Marrow ManRattled:Reese LeftStill:Fired")));
		TestTrue(TEXT("the record says the winch is tripped"), Fight.Record.bWinchTripped);
		TestEqual(TEXT("Teague's fate is Disarmed"), Fight.Record.Fate[Teague], ELFManFate::Disarmed);
		TestEqual(TEXT("Teague is Leaving, not Rattled"), Sim.Man(Teague).State, ELFManState::Leaving);
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			if (Index != Teague)
			{
				TestEqual(*FString::Printf(TEXT("%s is Rattled by the winch"), ManName(Index)), Sim.Man(Index).State, ELFManState::Rattled);
			}
		}
	}

	return true;
}

// --- Wick Marrow has never fired that gun -----------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFightWickTest, "LowFerry.Rules.Fight.WickHoldsFire", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFFightWickTest::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;

	FFight Fight;
	const FLFFightSim& Sim = Fight.Sim;
	const FLFFightInput Idle = Look(FloorAim(), false);
	const int32 Marrow = LFIndex(ELFMan::Marrow);
	const int32 LastCover = LFTuning::CoversPerLane - 1;

	// Two minutes with the player stood at the start doing nothing. The men press all the way
	// up, the player is hit from the flank, and the fight starts over more than once.
	int32 FurthestCover[LFManCount] = { 0, 0, 0, 0 };
	bool bHitsOnlyFromLastCover = true;
	int32 Seen = 0;
	const int32 FrameCount = FramesFor(120.0f);
	for (int32 Frame = 0; Frame < FrameCount; ++Frame)
	{
		Fight.Tick(Idle);

		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			FurthestCover[Index] = FMath::Max(FurthestCover[Index], Sim.Man(Index).Cover);
		}
		for (; Seen < Fight.Log.Num(); ++Seen)
		{
			const FLFFightEvent& Event = Fight.Log[Seen];
			if (Event.Type == ELFFightEventType::ManFired && Event.bFlag && LFIsManIndex(Event.Man) && Sim.Man(Event.Man).Cover != LastCover)
			{
				bHitsOnlyFromLastCover = false;
			}
		}
	}

	TestEqual(TEXT("Wick Marrow never fires: no ManFired names him"), Fight.Count(ELFFightEventType::ManFired, Marrow), 0);
	TestEqual(TEXT("Wick Marrow never hits the player"), Fight.Count(ELFFightEventType::PlayerHit, Marrow), 0);
	TestTrue(TEXT("Wick Marrow leans out, aims and holds his fire, again and again"), Fight.Count(ELFFightEventType::ManHeldFire, Marrow) >= 3);
	TestEqual(TEXT("Wick's aiming counts as his shots from a cover: he presses up to his last cover like the rest"), FurthestCover[Marrow], LastCover);

	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		if (Index != Marrow)
		{
			TestTrue(*FString::Printf(TEXT("%s fires, again and again"), ManName(Index)), Fight.Count(ELFFightEventType::ManFired, Index) >= 3);
			TestEqual(*FString::Printf(TEXT("%s never holds his fire"), ManName(Index)), Fight.Count(ELFFightEventType::ManHeldFire, Index), 0);
			TestEqual(*FString::Printf(TEXT("%s presses up to his last cover"), ManName(Index)), FurthestCover[Index], LastCover);
		}
	}

	// Behind the crate the player can only be hit from a flank.
	TestTrue(TEXT("left alone for two minutes, the player is hit"), Fight.Count(ELFFightEventType::PlayerHit) >= 1);
	TestTrue(TEXT("every shot that hit the player behind the crate came from a man at his last cover"), bHitsOnlyFromLastCover);
	TestTrue(TEXT("left alone for two minutes, the fight starts over"), Fight.Count(ELFFightEventType::Restarted) >= 1);

	return true;
}

// --- The third hit -------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFightThirdHitTest, "LowFerry.Rules.Fight.ThirdHit", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFFightThirdHitTest::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;

	FFight Fight(TArray<ELFMan>({ ELFMan::Pike }));
	const FLFFightSim& Sim = Fight.Sim;

	// Spend one round first, so that the restart can be seen to give it back.
	Fight.Tick(Look(FloorAim(), true));
	Fight.Tick(Firing(Look(FloorAim(), true)));
	TestEqual(TEXT("one round spent before the trouble starts"), Fight.Record.LiveRounds(), LFStartingRounds - 1);

	// Then stand out on the bare planks and do nothing.
	const FLFFightInput OutInTheOpen = Exposed(Look(FloorAim(), false));
	TestTrue(TEXT("stood in the open, the player takes a third hit within two minutes"), Fight.TickUntil(OutInTheOpen, 120.0f, [&Sim]() { return Sim.IsRestartPending(); }));

	TestEqual(TEXT("one hit more than HitsSurvived was taken"), Fight.Record.HitsTaken, LFTuning::HitsSurvived + 1);
	TestEqual(TEXT("one PlayerHit event for each hit"), Fight.Count(ELFFightEventType::PlayerHit), LFTuning::HitsSurvived + 1);
	{
		int32 Expected = 1;
		bool bCounted = true;
		int32 HitsFromShots = 0;
		for (const FLFFightEvent& Event : Fight.Log)
		{
			if (Event.Type == ELFFightEventType::PlayerHit)
			{
				bCounted = bCounted && Event.Count == Expected;
				++Expected;
			}
			else if (Event.Type == ELFFightEventType::ManFired && Event.bFlag)
			{
				++HitsFromShots;
			}
		}
		TestTrue(TEXT("the PlayerHit events count up from 1"), bCounted);
		TestEqual(TEXT("each hit came from a ManFired event flagged as a hit"), HitsFromShots, LFTuning::HitsSurvived + 1);
	}
	if (Fight.Log.Num() >= 2)
	{
		const FLFFightEvent& Last = Fight.Log.Last();
		TestEqual(TEXT("the last thing said is RestartPending"), Last.Type, ELFFightEventType::RestartPending);
		TestEqual(TEXT("RestartPending gives reason 0: the third hit"), Last.Count, 0);
		TestEqual(TEXT("RestartPending comes straight after the third PlayerHit"), Fight.Log[Fight.Log.Num() - 2].Type, ELFFightEventType::PlayerHit);
	}
	TestEqual(TEXT("RestartPending is said once"), Fight.Count(ELFFightEventType::RestartPending), 1);
	TestEqual(TEXT("the record is not restarted yet"), Fight.Record.FightAttempts, 1);

	// During the beat nothing the player presses does anything.
	const int32 PendingFrame = Fight.Frames;
	const int32 BeforeBeat = Fight.Log.Num();
	const FLFFightInput Pressing = Exposed(Calling(Firing(Look(FloorAim(), true))));
	bool bHeldOff = true;
	for (int32 Frame = 0; Frame < FramesFor(LFTuning::StuckRestartSeconds) - 5; ++Frame)
	{
		Fight.Tick(Pressing);
		bHeldOff = bHeldOff && Sim.IsRestartPending() && !Sim.Player().bStill;
	}
	TestTrue(TEXT("the restart stays pending, and the player is never still, for nearly StuckRestartSeconds"), bHeldOff);
	TestEqual(TEXT("still, fire and call held through the beat say nothing"), Fight.Said(BeforeBeat), FString());
	TestEqual(TEXT("fire held through the beat spends no round"), Fight.Record.LiveRounds(), LFStartingRounds - 1);

	// Then the fight starts over.
	TestTrue(TEXT("the fight starts over"), Fight.TickUntil(Pressing, 1.0f, [&Fight]() { return Fight.Count(ELFFightEventType::Restarted) == 1; }));
	TestTrue(*FString::Printf(TEXT("the beat lasts StuckRestartSeconds of real time (it lasted %d frames)"), Fight.Frames - PendingFrame), FramesMatch(Fight.Frames - PendingFrame, LFTuning::StuckRestartSeconds));
	TestEqual(TEXT("through the beat, only Restarted is said"), Fight.Said(BeforeBeat), FString(TEXT("Restarted")));

	TestFalse(TEXT("after the restart nothing is pending"), Sim.IsRestartPending());
	TestFalse(TEXT("after the restart the fight is not won"), Sim.IsWon());
	TestEqual(TEXT("five live rounds again"), Fight.Record.LiveRounds(), LFStartingRounds);
	TestEqual(TEXT("no shots on file"), Fight.Record.RoundsFired(), 0);
	TestEqual(TEXT("no hits taken"), Fight.Record.HitsTaken, 0);
	TestEqual(TEXT("the record counts a second attempt"), Fight.Record.FightAttempts, 2);
	TestEqual(TEXT("Attempt() is 2"), Sim.Attempt(), 2);
	TestEqual(TEXT("the record is still in the Fight phase"), Fight.Record.Phase, ELFPhase::Fight);
	TestTrue(TEXT("Pike's secret is kept"), Fight.Record.bSecretKnown[LFIndex(ELFMan::Pike)]);
	TestFalse(TEXT("nobody else's secret appeared"), Fight.Record.bSecretKnown[LFIndex(ELFMan::Teague)] || Fight.Record.bSecretKnown[LFIndex(ELFMan::Marrow)] || Fight.Record.bSecretKnown[LFIndex(ELFMan::Reese)]);
	TestFalse(TEXT("the player is not still on the frame of the restart"), Sim.Player().bStill);
	TestEqual(TEXT("the player has no wait after the restart"), Sim.Player().RecoveryLeft, 0.0f, 0.0001f);
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		const FLFManSim& Man = Sim.Man(Index);
		TestEqual(*FString::Printf(TEXT("after the restart %s is Hiding"), ManName(Index)), Man.State, ELFManState::Hiding);
		TestEqual(*FString::Printf(TEXT("after the restart %s is back at cover 0"), ManName(Index)), Man.Cover, 0);
		TestEqual(*FString::Printf(TEXT("after the restart %s's feet are at cover 0"), ManName(Index)), Man.Feet, LFDeck::Lane(LFManAt(Index)).Covers[0].Feet, 0.01f);
		TestEqual(*FString::Printf(TEXT("after the restart %s has the full HideMaxSeconds to wait"), ManName(Index)), Man.TimeLeft, LFTuning::HideMaxSeconds, 0.0001f);
		TestTrue(*FString::Printf(TEXT("after the restart %s is armed, with no shots from his cover"), ManName(Index)), Man.bArmed && Man.ShotsFromCover == 0);
	}

	// And the keys work again.
	Fight.Tick(Pressing);
	TestEqual(TEXT("on the next frame the held keys go still and fire"), Fight.Said(BeforeBeat), FString(TEXT("Restarted WentStill Fired LeftStill:Fired")));

	return true;
}

// --- Empty and stuck ------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFightEmptyAndStuckTest, "LowFerry.Rules.Fight.EmptyAndStuck", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFFightEmptyAndStuckTest::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;

	const FLFFightInput Hold = Look(FloorAim(), true);
	const FLFFightInput Idle = Look(FloorAim(), false);

	// Five rounds into the planks, knowing nobody's secret.
	{
		FFight Fight;
		const FLFFightSim& Sim = Fight.Sim;

		for (int32 Round = 0; Round < LFStartingRounds; ++Round)
		{
			TestTrue(*FString::Printf(TEXT("the player can go still for round %d"), Round + 1), Fight.WaitUntilStill(Hold));
			TestFalse(*FString::Printf(TEXT("nothing is pending before round %d"), Round + 1), Sim.IsRestartPending());
			Fight.Tick(Firing(Hold));
		}

		TestEqual(TEXT("five rounds fired"), Fight.Count(ELFFightEventType::Fired), LFStartingRounds);
		TestEqual(TEXT("no live round left"), Fight.Record.LiveRounds(), 0);
		TestEqual(TEXT("nobody was hit by any of it"), Fight.Record.MenStanding(), LFManCount);
		TestEqual(TEXT("the player, behind the crate, was not hit"), Fight.Record.HitsTaken, 0);
		TestTrue(TEXT("empty with nobody to call: the restart is pending at once"), Sim.IsRestartPending());
		TestEqual(TEXT("RestartPending is said once"), Fight.Count(ELFFightEventType::RestartPending), 1);
		if (Fight.Log.Num() >= 3)
		{
			TestEqual(TEXT("the last thing said is RestartPending"), Fight.Log.Last().Type, ELFFightEventType::RestartPending);
			TestEqual(TEXT("RestartPending gives reason 1: empty and stuck"), Fight.Log.Last().Count, 1);
			TestEqual(TEXT("it comes straight after the last round's stillness ends"), EventWord(Fight.Log[Fight.Log.Num() - 2]), FString(TEXT("LeftStill:Fired")));
		}

		const int32 PendingFrame = Fight.Frames;
		const int32 BeforeBeat = Fight.Log.Num();
		TestTrue(TEXT("the fight starts over"), Fight.TickUntil(Firing(Hold), LFTuning::StuckRestartSeconds + 1.0f, [&Fight]() { return Fight.Count(ELFFightEventType::Restarted) == 1; }));
		TestTrue(*FString::Printf(TEXT("the beat lasts StuckRestartSeconds of real time (it lasted %d frames)"), Fight.Frames - PendingFrame), FramesMatch(Fight.Frames - PendingFrame, LFTuning::StuckRestartSeconds));
		TestEqual(TEXT("through the beat, with the keys held, only Restarted is said"), Fight.Said(BeforeBeat), FString(TEXT("Restarted")));
		TestEqual(TEXT("five live rounds again"), Fight.Record.LiveRounds(), LFStartingRounds);
		TestEqual(TEXT("no shots on file"), Fight.Record.RoundsFired(), 0);
		TestEqual(TEXT("Attempt() is 2"), Sim.Attempt(), 2);
		if (Fight.Log.Num() > 0)
		{
			TestEqual(TEXT("the Restarted event carries the new attempt number"), Fight.Log.Last().Count, 2);
		}
	}

	// Empty, but not stuck: a man whose secret is known is rattled, so a call can still end it.
	{
		FFight Fight(TArray<ELFMan>({ ELFMan::Teague }));
		const FLFFightSim& Sim = Fight.Sim;
		const int32 Teague = LFIndex(ELFMan::Teague);

		// The lamp, two into the planks, the winch (which starts the rattled clock again), one more into the planks.
		for (int32 Round = 0; Round < LFStartingRounds; ++Round)
		{
			TestTrue(*FString::Printf(TEXT("the player can go still for round %d"), Round + 1), Fight.WaitUntilStill(Hold));

			FVector Aim = FloorAim();
			if (Round == 0)
			{
				Aim = LFDeck::PropCentre(ELFProp::Lamp);
			}
			else if (Round == 3)
			{
				TestTrue(TEXT("there is a line that meets the winch and hits nobody"), FindQuietWinchAim(Sim, Aim));
			}

			Fight.Tick(Look(Aim, true));
			Fight.Tick(Firing(Look(Aim, true)));
		}

		TestEqual(TEXT("no live round left"), Fight.Record.LiveRounds(), 0);
		TestTrue(TEXT("the lamp is out and the winch is tripped"), Fight.Record.bLampOut && Fight.Record.bWinchTripped);
		TestEqual(TEXT("Teague, whose secret is known, is Rattled"), Sim.Man(Teague).State, ELFManState::Rattled);
		TestFalse(TEXT("empty, but there is still a man to call: no restart is pending"), Sim.IsRestartPending());
		TestEqual(TEXT("RestartPending has not been said"), Fight.Count(ELFFightEventType::RestartPending), 0);

		// The fire key with an empty gun is a click.
		TestTrue(TEXT("the player can go still with an empty gun"), Fight.WaitUntilStill(Hold));
		const int32 BeforeClick = Fight.Log.Num();
		Fight.Tick(Firing(Hold));
		TestEqual(TEXT("firing an empty gun says DryFire and nothing else"), Fight.Said(BeforeClick), FString(TEXT("DryFire")));
		TestTrue(TEXT("a click does not end the stillness"), Sim.Player().bStill);
		TestEqual(TEXT("a click files no shot"), Fight.Record.RoundsFired(), LFStartingRounds);

		// Once his nerve comes back there is nobody to call, and the fight is stuck.
		TestTrue(TEXT("when the men steady, the restart becomes pending"), Fight.TickUntil(Idle, LFTuning::RattledSeconds + 1.0f, [&Sim]() { return Sim.IsRestartPending(); }));
		TestEqual(TEXT("Teague steadied first"), Fight.Count(ELFFightEventType::ManSteadied, Teague), 1);
		if (Fight.Log.Num() > 0)
		{
			TestEqual(TEXT("the last thing said is RestartPending"), Fight.Log.Last().Type, ELFFightEventType::RestartPending);
			TestEqual(TEXT("with reason 1: empty and stuck"), Fight.Log.Last().Count, 1);
		}
	}

	// Empty with every man rattled, but none of them known: there is still nobody to call.
	{
		FFight Fight;
		const FLFFightSim& Sim = Fight.Sim;
		const FLFFightInput AtLamp = Look(LFDeck::PropCentre(ELFProp::Lamp), true);

		// Four rounds into the planks, then the last one through the lamp.
		for (int32 Round = 0; Round < LFStartingRounds - 1; ++Round)
		{
			TestTrue(*FString::Printf(TEXT("strangers: the player can go still for round %d"), Round + 1), Fight.WaitUntilStill(Hold));
			Fight.Tick(Firing(Hold));
		}
		TestEqual(TEXT("strangers: one live round left"), Fight.Record.LiveRounds(), 1);
		TestFalse(TEXT("strangers: with a round left nothing is pending"), Sim.IsRestartPending());
		TestTrue(TEXT("strangers: the player can go still for the last round"), Fight.WaitUntilStill(Hold));

		const int32 Before = Fight.Log.Num();
		Fight.Tick(Firing(AtLamp));
		TestEqual(TEXT("strangers: the last round rattles all four and the restart is pending on the same tick"), Fight.Said(Before),
			FString(TEXT("Fired LampOut ManRattled:Teague ManRattled:Pike ManRattled:Marrow ManRattled:Reese LeftStill:Fired RestartPending")));
		TestEqual(TEXT("strangers: no live round left"), Fight.Record.LiveRounds(), 0);
		TestEqual(TEXT("strangers: four ManRattled events"), Fight.Count(ELFFightEventType::ManRattled), LFManCount);
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			TestEqual(*FString::Printf(TEXT("strangers: %s is Rattled"), ManName(Index)), Sim.Man(Index).State, ELFManState::Rattled);
			TestFalse(*FString::Printf(TEXT("strangers: %s's secret is not known"), ManName(Index)), Fight.Record.bSecretKnown[Index]);
		}
		TestTrue(TEXT("strangers: rattled men nobody knows are nobody to call, so the restart is pending at once"), Sim.IsRestartPending());
		if (Fight.Log.Num() > 0)
		{
			TestEqual(TEXT("strangers: RestartPending gives reason 1: empty and stuck"), Fight.Log.Last().Count, 1);
			TestTrue(TEXT("strangers: RestartPending's flag says empty and stuck"), Fight.Log.Last().bFlag);
		}

		const int32 PendingFrame = Fight.Frames;
		TestTrue(TEXT("strangers: the fight starts over"), Fight.TickUntil(Idle, LFTuning::StuckRestartSeconds + 1.0f, [&Fight]() { return Fight.Count(ELFFightEventType::Restarted) == 1; }));
		TestTrue(*FString::Printf(TEXT("strangers: the beat lasts StuckRestartSeconds of real time (it lasted %d frames)"), Fight.Frames - PendingFrame), FramesMatch(Fight.Frames - PendingFrame, LFTuning::StuckRestartSeconds));
		TestEqual(TEXT("strangers: five live rounds again"), Fight.Record.LiveRounds(), LFStartingRounds);
		TestFalse(TEXT("strangers: the lamp is lit again"), Fight.Record.bLampOut);
	}

	return true;
}

// --- The same fight every time ---------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFightDeterminismTest, "LowFerry.Rules.Fight.Determinism", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFFightDeterminismTest::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;

	const TArray<ELFMan> Known({ ELFMan::Teague, ELFMan::Reese });
	const int32 FrameCount = FramesFor(40.0f);

	FFight First(Known, 7);
	FFight Again(Known, 7);
	FFight Other(Known, 8);
	PlayScript(First, FrameCount);
	PlayScript(Again, FrameCount);
	PlayScript(Other, FrameCount);

	TestTrue(TEXT("the scripted fight says a good deal"), First.Log.Num() > 10);
	TestTrue(TEXT("the same seed and the same keys give exactly the same events on exactly the same frames"), SameStory(First, Again));
	TestEqual(TEXT("the same seed and the same keys tell the same story"), Again.Said(), First.Said());
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		const FLFManSim& A = First.Sim.Man(Index);
		const FLFManSim& B = Again.Sim.Man(Index);
		TestTrue(*FString::Printf(TEXT("the same seed leaves %s in exactly the same place and state"), ManName(Index)),
			A.State == B.State && A.Intent == B.Intent && A.Cover == B.Cover && A.Feet == B.Feet && A.TimeLeft == B.TimeLeft && A.ShotsFromCover == B.ShotsFromCover);
	}
	TestEqual(TEXT("the same seed leaves the same rounds"), Again.Record.LiveRounds(), First.Record.LiveRounds());
	TestEqual(TEXT("the same seed leaves the same held breaths"), Again.Record.BreathsHeld, First.Record.BreathsHeld);

	TestFalse(TEXT("a different seed with the same keys does not give the same events on the same frames"), SameStory(First, Other));

	// What the seed changes is how long the men hide. The opening is the same for every seed.
	const FLFFightInput Idle = Look(FloorAim(), false);
	FFight SeedSeven(NoSecrets(), 7);
	FFight SeedEight(NoSecrets(), 8);
	int32 FirstDraw[2] = { 0, 0 };
	int32 FirstHideAgain[2] = { 0, 0 };
	FFight* Both[2] = { &SeedSeven, &SeedEight };
	for (int32 Which = 0; Which < 2; ++Which)
	{
		FFight& Fight = *Both[Which];
		TestTrue(TEXT("Teague shows himself"), Fight.TickUntil(Idle, 10.0f, [&Fight]() { return Fight.Sim.Man(ELFMan::Teague).State == ELFManState::Telegraphing; }));
		FirstDraw[Which] = Fight.Frames;
		TestTrue(TEXT("Teague hides again"), Fight.TickUntil(Idle, 10.0f, [&Fight]() { return Fight.Sim.Man(ELFMan::Teague).State == ELFManState::Hiding; }));
		FirstHideAgain[Which] = Fight.Frames;
	}
	TestEqual(TEXT("the first hide is the same length whatever the seed"), FirstDraw[1], FirstDraw[0]);
	TestTrue(*FString::Printf(TEXT("the first hide of an attempt is HideMaxSeconds (it ended on frame %d)"), FirstDraw[0]), FramesMatch(FirstDraw[0], LFTuning::HideMaxSeconds));
	TestEqual(TEXT("the first lean ends on the same frame whatever the seed"), FirstHideAgain[1], FirstHideAgain[0]);

	TSet<int32> SeenHides;
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		const float HideSeven = SeedSeven.Sim.Man(Index).TimeLeft;
		const float HideEight = SeedEight.Sim.Man(Index).TimeLeft;
		TestEqual(*FString::Printf(TEXT("seed 7: %s is Hiding again"), ManName(Index)), SeedSeven.Sim.Man(Index).State, ELFManState::Hiding);
		TestTrue(*FString::Printf(TEXT("seed 7: %s's second hide is between HideMinSeconds and HideMaxSeconds"), ManName(Index)), IsHideTime(HideSeven));
		TestTrue(*FString::Printf(TEXT("seed 8: %s's second hide is between HideMinSeconds and HideMaxSeconds"), ManName(Index)), IsHideTime(HideEight));
		TestTrue(*FString::Printf(TEXT("%s's second hide is a different length with a different seed"), ManName(Index)), FMath::Abs(HideSeven - HideEight) > 0.0001f);
		SeenHides.Add(FMath::RoundToInt32(HideSeven * 10000.0f));
	}
	TestEqual(TEXT("with one seed each man rolls his own hide: four different lengths"), SeenHides.Num(), LFManCount);

	return true;
}

// --- Nothing happens after the end ------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFightAfterWonTest, "LowFerry.Rules.Fight.AfterWon", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFFightAfterWonTest::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;

	// The other way to win: four bent rounds, one for each man.
	FFight Fight(AllFour());
	const FLFFightSim& Sim = Fight.Sim;

	for (int32 Target = 0; Target < LFManCount; ++Target)
	{
		TestTrue(*FString::Printf(TEXT("the player can go still for %s"), ManName(Target)), Fight.WaitUntilStill(Bending(Look(Sim.Man(Target).Chest(), true))));
		Fight.Tick(Bending(Look(Sim.Man(Target).Chest(), true)));
		TestTrue(*FString::Printf(TEXT("a bend to %s is clear"), ManName(Target)), Sim.Preview().bValid && Sim.Preview().bBent && Sim.Preview().Man == Target);
		Fight.Tick(Firing(Bending(Look(Sim.Man(Target).Chest(), true))));
		TestEqual(*FString::Printf(TEXT("%s's fate is Dead"), ManName(Target)), Fight.Record.Fate[Target], ELFManFate::Dead);
		TestEqual(*FString::Printf(TEXT("the casing in chamber %d carries %s's name"), Target, ManName(Target)), Fight.Record.CasingMan[Target], Target);
	}

	TestTrue(TEXT("with all four dead the fight is won"), Sim.IsWon());
	TestEqual(TEXT("Won is said once"), Fight.Count(ELFFightEventType::Won), 1);
	if (Fight.Log.Num() > 0)
	{
		TestEqual(TEXT("Won is the last thing said"), Fight.Log.Last().Type, ELFFightEventType::Won);
	}
	TestEqual(TEXT("four men killed"), Fight.Count(ELFFightEventType::ManKilled), LFManCount);
	TestEqual(TEXT("four men dead in the record"), Fight.Record.MenDead(), LFManCount);
	TestEqual(TEXT("four rounds fired"), Fight.Record.RoundsFired(), LFManCount);
	TestEqual(TEXT("one round left"), Fight.Record.LiveRounds(), LFStartingRounds - LFManCount);
	TestEqual(TEXT("the night has moved on to Aftermath"), Fight.Record.Phase, ELFPhase::Aftermath);
	TestEqual(TEXT("the phone is ringing"), Fight.Record.Phone, ELFPhoneState::Ringing);
	TestFalse(TEXT("the player is not still once the fight is won"), Sim.Player().bStill);
	TestFalse(TEXT("a won fight is not about to restart"), Sim.IsRestartPending());
	TestEqual(TEXT("behind the crate the player was never hit"), Fight.Record.HitsTaken, 0);

	// From here no key does anything, and with nobody walking off nothing moves.
	TestFalse(TEXT("with all four dead nobody is walking off"), Sim.IsAnyoneLeaving());
	const int32 Before = Fight.Log.Num();
	const FLFFightInput Everything = Calling(Firing(Bending(Look(LFDeck::PropCentre(ELFProp::Lamp), true))));
	for (int32 Frame = 0; Frame < 120; ++Frame)
	{
		Fight.Tick(Everything);
	}
	TestEqual(TEXT("after the fight is won, two seconds of every key say nothing"), Fight.Said(Before), FString());
	TestFalse(TEXT("after the fight is won the player cannot go still"), Sim.Player().bStill);
	TestEqual(TEXT("after the fight is won time reads full speed"), Sim.TimeScale(), 1.0f, 0.0001f);
	TestEqual(TEXT("after the fight is won no more rounds are fired"), Fight.Record.RoundsFired(), LFManCount);
	TestEqual(TEXT("after the fight is won the last round is still live"), Fight.Record.LiveRounds(), LFStartingRounds - LFManCount);
	TestFalse(TEXT("after the fight is won the lamp cannot be shot out"), Fight.Record.bLampOut);
	TestEqual(TEXT("after the fight is won the record stays in Aftermath"), Fight.Record.Phase, ELFPhase::Aftermath);
	TestTrue(TEXT("the fight stays won"), Sim.IsWon());
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		TestEqual(*FString::Printf(TEXT("%s stays Down"), ManName(Index)), Sim.Man(Index).State, ELFManState::Down);
	}

	return true;
}

// --- What one man does, and when --------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFightManCycleTest, "LowFerry.Rules.Fight.ManCycle", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFFightManCycleTest::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;

	FFight Fight;
	const FLFFightSim& Sim = Fight.Sim;
	const FLFFightInput Idle = Look(FloorAim(), false);
	const int32 Teague = LFIndex(ELFMan::Teague);
	const FLFManSim& Man = Sim.Man(Teague);
	const FLFManLane& Lane = LFDeck::Lane(ELFMan::Teague);

	// He waits out the first hide, then shows that he means to shoot.
	TestTrue(TEXT("Teague shows himself"), Fight.TickUntil(Idle, 10.0f, [&Man]() { return Man.State == ELFManState::Telegraphing; }));
	TestTrue(*FString::Printf(TEXT("he shows himself HideMaxSeconds in (frame %d)"), Fight.Frames), FramesMatch(Fight.Frames, LFTuning::HideMaxSeconds));
	TestEqual(TEXT("with no shots yet from this cover he means to shoot"), Man.Intent, ELFManIntent::Shoot);
	TestEqual(TEXT("his word is \"drawing\""), Fight.Word(Teague), FString(TEXT("drawing")));
	TestTrue(TEXT("while he draws his hand can be hit"), Fight.HandOut(Teague));
	TestTrue(TEXT("while he draws he is still crouched behind his cover"), Man.IsCrouched() && Man.Feet.Equals(Lane.Covers[0].Feet, 0.01));
	TestEqual(TEXT("while he draws his body in the scene is the crouched size"), Fight.BodyHeight(Teague), LFDeck::BodyCrouched.Z, 0.01);
	TestEqual(TEXT("he draws for TelegraphSeconds"), Man.TimeLeft, LFTuning::TelegraphSeconds, 0.05f);

	// Then he steps out.
	TestTrue(TEXT("Teague leans out"), Fight.TickUntil(Idle, 5.0f, [&Man]() { return Man.State == ELFManState::LeanedOut; }));
	TestTrue(*FString::Printf(TEXT("he leans out TelegraphSeconds after he showed himself (frame %d)"), Fight.Frames), FramesMatch(Fight.Frames, LFTuning::HideMaxSeconds + LFTuning::TelegraphSeconds));
	TestEqual(TEXT("leaned out, his feet are at LeanFeet at once"), Man.Feet, Lane.Covers[0].LeanFeet, 0.01f);
	TestFalse(TEXT("leaned out, he is standing"), Man.IsCrouched());
	TestEqual(TEXT("leaned out, his body in the scene is the standing size"), Fight.BodyHeight(Teague), LFDeck::BodyStanding.Z, 0.01);
	TestFalse(TEXT("leaned out, his hand is no longer a target"), Fight.HandOut(Teague));
	TestEqual(TEXT("leaned out, his word is \"aiming\", not \"drawing\""), Fight.Word(Teague), FString(TEXT("aiming")));
	TestEqual(TEXT("he has not fired the moment he steps out"), Fight.Count(ELFFightEventType::ManFired, Teague), 0);

	// He fires LeanFireAt into the lean. The player's crate takes it.
	TestTrue(TEXT("Teague fires"), Fight.TickUntil(Idle, 5.0f, [&Fight, Teague]() { return Fight.Count(ELFFightEventType::ManFired, Teague) == 1; }));
	TestTrue(*FString::Printf(TEXT("he fires LeanFireAt after stepping out (frame %d)"), Fight.Frames), FramesMatch(Fight.Frames, LFTuning::HideMaxSeconds + LFTuning::TelegraphSeconds + LFTuning::LeanFireAt));
	TestEqual(TEXT("he is still leaned out when he fires"), Man.State, ELFManState::LeanedOut);
	TestEqual(TEXT("that is one shot from this cover"), Man.ShotsFromCover, 1);
	{
		const int32 ShotIndex = Fight.Find(ELFFightEventType::ManFired, Teague);
		if (Fight.Log.IsValidIndex(ShotIndex))
		{
			const FLFFightEvent& Shot = Fight.Log[ShotIndex];
			TestEqual(TEXT("his shot starts at his gun: LeanFeet plus GunHeight"), Shot.From, Lane.Covers[0].LeanFeet + FVector(0.0, 0.0, LFDeck::GunHeight), 0.01f);
			TestFalse(TEXT("from his first cover the player's crate stops it: a miss"), Shot.bFlag);
			TestTrue(TEXT("his shot is aimed at the player's chest: where it ends is on that line"), FMath::PointDistToSegment(Shot.To, Shot.From, StartChest()) < 0.1f);
			TestTrue(TEXT("a stopped shot ends short of the player's chest"), FVector::Dist(Shot.From, Shot.To) < FVector::Dist(Shot.From, StartChest()) - 1.0);
			TestTrue(TEXT("a stopped shot ends on the far side of the player's crate, not inside the player"), Shot.To.X < LFDeck::PlayerStartFeet().X - 1.0);
			{
				FLFShotScene Deck;
				Deck.Shapes = LFDeck::StaticShapes();
				const FVector JustShort = Shot.To + (Shot.From - Shot.To).GetSafeNormal() * 1.0;
				TestFalse(TEXT("nothing stops the shot before the point it is said to end at"), Deck.IsBlocked(Shot.From, JustShort));
				TestTrue(TEXT("and the rest of the way to the chest is blocked"), Deck.IsBlocked(JustShort, StartChest()));
			}
		}
	}

	// And he is back behind cover LeanSeconds after stepping out, with a fresh hide.
	TestTrue(TEXT("Teague hides again"), Fight.TickUntil(Idle, 5.0f, [&Man]() { return Man.State == ELFManState::Hiding; }));
	TestTrue(*FString::Printf(TEXT("he is out for LeanSeconds (back on frame %d)"), Fight.Frames), FramesMatch(Fight.Frames, LFTuning::HideMaxSeconds + LFTuning::TelegraphSeconds + LFTuning::LeanSeconds));
	TestEqual(TEXT("he is back at the cover's hiding place"), Man.Feet, Lane.Covers[0].Feet, 0.01f);
	TestTrue(TEXT("his next hide is between HideMinSeconds and HideMaxSeconds"), IsHideTime(Man.TimeLeft));
	TestEqual(TEXT("his word is \"waiting\" again"), Fight.Word(Teague), FString(TEXT("waiting")));

	// A second shot from the same cover, and then he means to move.
	TestTrue(TEXT("Teague fires a second time"), Fight.TickUntil(Idle, 10.0f, [&Fight, Teague]() { return Fight.Count(ELFFightEventType::ManFired, Teague) == 2; }));
	TestEqual(TEXT("that is ShotsPerCover shots from this cover"), Man.ShotsFromCover, LFTuning::ShotsPerCover);
	TestEqual(TEXT("he is still at cover 0"), Man.Cover, 0);

	TestTrue(TEXT("Teague hides after his second shot"), Fight.TickUntil(Idle, 5.0f, [&Man]() { return Man.State == ELFManState::Hiding; }));
	TestTrue(TEXT("Teague shows himself a third time"), Fight.TickUntil(Idle, 10.0f, [&Man]() { return Man.State == ELFManState::Telegraphing; }));
	TestEqual(TEXT("after ShotsPerCover shots he means to run"), Man.Intent, ELFManIntent::Run);
	TestEqual(TEXT("his word is \"eyeing the rail\""), Fight.Word(Teague), FString(TEXT("eyeing the rail")));
	TestFalse(TEXT("a man about to run is not drawing: his hand is not a target"), Fight.HandOut(Teague));
	TestEqual(TEXT("he has not left cover 0 yet"), Man.Cover, 0);

	TestTrue(TEXT("Teague runs"), Fight.TickUntil(Idle, 5.0f, [&Man]() { return Man.State == ELFManState::Running; }));
	const int32 RunFrame = Fight.Frames;
	TestEqual(TEXT("running, he is headed for cover 1"), Man.Cover, 1);
	TestEqual(TEXT("running, MoveTo is the next cover's hiding place"), Man.MoveTo, Lane.Covers[1].Feet, 0.01f);
	TestTrue(TEXT("running, he is moving and standing"), Man.bMoving && !Man.IsCrouched());
	TestEqual(TEXT("running, his body in the scene is the standing size"), Fight.BodyHeight(Teague), LFDeck::BodyStanding.Z, 0.01);

	TestTrue(TEXT("Teague reaches his next cover"), Fight.TickUntil(Idle, 10.0f, [&Man]() { return Man.State == ELFManState::Hiding; }));
	const float RunSeconds = static_cast<float>(FVector::Dist(Lane.Covers[0].Feet, Lane.Covers[1].Feet)) / LFTuning::ManRunSpeed;
	TestTrue(*FString::Printf(TEXT("the run takes the distance divided by ManRunSpeed (it took %d frames)"), Fight.Frames - RunFrame), FMath::Abs((Fight.Frames - RunFrame) - FramesFor(RunSeconds)) <= FrameSlack + 1);
	TestEqual(TEXT("he arrives at cover 1's hiding place"), Man.Feet, Lane.Covers[1].Feet, 0.01f);
	TestEqual(TEXT("at a new cover his shots start again from none"), Man.ShotsFromCover, 0);
	TestTrue(TEXT("at the new cover he is crouched and not moving"), Man.IsCrouched() && !Man.bMoving);
	TestTrue(TEXT("at the new cover he has a fresh hide"), IsHideTime(Man.TimeLeft));

	TestEqual(TEXT("in all that, Teague fired exactly twice"), Fight.Count(ELFFightEventType::ManFired, Teague), 2);
	TestEqual(TEXT("behind the crate the player was not hit by men at their first covers"), Fight.Count(ELFFightEventType::PlayerHit), 0);

	return true;
}

// --- A rattled man falls back --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFightFallBackTest, "LowFerry.Rules.Fight.RattledFallBack", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFFightFallBackTest::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;

	const FLFFightInput Idle = Look(FloorAim(), false);
	const FLFFightInput Hold = Look(FloorAim(), true);
	const FLFFightInput AtLamp = Look(LFDeck::PropCentre(ELFProp::Lamp), true);

	// Let Teague press up to his second cover, then put the lamp out.
	{
		FFight Fight;
		const FLFFightSim& Sim = Fight.Sim;
		const int32 Teague = LFIndex(ELFMan::Teague);
		const FLFManSim& Man = Sim.Man(Teague);
		const FLFManLane& Lane = LFDeck::Lane(ELFMan::Teague);

		TestTrue(TEXT("Teague reaches his second cover"), Fight.TickUntil(Idle, 40.0f, [&Man]() { return Man.State == ELFManState::Hiding && Man.Cover == 1; }));
		TestTrue(TEXT("the player can go still"), Fight.WaitUntilStill(AtLamp));

		const int32 Before = Fight.Log.Num();
		Fight.Tick(Firing(AtLamp));
		const int32 LampFrame = Fight.Frames;
		TestEqual(TEXT("the lamp rattles all four"), Fight.Said(Before),
			FString(TEXT("Fired LampOut ManRattled:Teague ManRattled:Pike ManRattled:Marrow ManRattled:Reese LeftStill:Fired")));

		TestEqual(TEXT("Teague is Rattled"), Man.State, ELFManState::Rattled);
		TestEqual(TEXT("rattled at cover 1, he drops back to cover 0"), Man.Cover, 0);
		TestTrue(TEXT("he is on the move"), Man.bMoving);
		TestEqual(TEXT("MoveTo is cover 0's hiding place"), Man.MoveTo, Lane.Covers[0].Feet, 0.01f);
		TestFalse(TEXT("on the move he is standing, in the open"), Man.IsCrouched());
		TestEqual(TEXT("on the move his body in the scene is the standing size"), Fight.BodyHeight(Teague), LFDeck::BodyStanding.Z, 0.01);
		TestEqual(TEXT("his word is \"rattled\""), Fight.Word(Teague), FString(TEXT("rattled")));
		TestEqual(TEXT("he has RattledSeconds of it"), Man.RattledLeft, LFTuning::RattledSeconds, 0.05f);

		TestTrue(TEXT("Teague gets back to cover 0"), Fight.TickUntil(Idle, 10.0f, [&Man]() { return !Man.bMoving; }));
		const float RunSeconds = static_cast<float>(FVector::Dist(Lane.Covers[0].Feet, Lane.Covers[1].Feet)) / LFTuning::ManRunSpeed;
		TestTrue(*FString::Printf(TEXT("the run back takes the distance divided by ManRunSpeed (it took %d frames)"), Fight.Frames - LampFrame), FMath::Abs((Fight.Frames - LampFrame) - FramesFor(RunSeconds)) <= FrameSlack + 1);
		TestEqual(TEXT("he is at cover 0's hiding place"), Man.Feet, Lane.Covers[0].Feet, 0.01f);
		TestEqual(TEXT("he is still Rattled when he gets there"), Man.State, ELFManState::Rattled);
		TestTrue(TEXT("there he crouches"), Man.IsCrouched());
		TestEqual(TEXT("crouched, his body in the scene is the crouched size"), Fight.BodyHeight(Teague), LFDeck::BodyCrouched.Z, 0.01);

		TestTrue(TEXT("Teague's nerve comes back"), Fight.TickUntil(Idle, LFTuning::RattledSeconds + 1.0f, [&Man]() { return Man.State != ELFManState::Rattled; }));
		TestTrue(*FString::Printf(TEXT("it comes back RattledSeconds after the lamp went out (after %d frames)"), Fight.Frames - LampFrame), FramesMatch(Fight.Frames - LampFrame, LFTuning::RattledSeconds));
		TestEqual(TEXT("ManSteadied is said once for Teague"), Fight.Count(ELFFightEventType::ManSteadied, Teague), 1);
		TestEqual(TEXT("steadied, he is Hiding"), Man.State, ELFManState::Hiding);
		TestTrue(TEXT("steadied, he has a fresh hide"), IsHideTime(Man.TimeLeft));
		TestEqual(TEXT("steadied, his shots from this cover start again from none"), Man.ShotsFromCover, 0);
		TestEqual(TEXT("steadied, he stays at cover 0"), Man.Cover, 0);

		bool bQuiet = true;
		for (int32 Index = Before; Index < Fight.Log.Num(); ++Index)
		{
			bQuiet = bQuiet && Fight.Log[Index].Type != ELFFightEventType::ManFired && Fight.Log[Index].Type != ELFFightEventType::ManHeldFire;
		}
		TestTrue(TEXT("no man fired or aimed while they were rattled"), bQuiet);
	}

	// A second warning while already rattled starts the clock again and does nothing else.
	{
		FFight Fight;
		const FLFFightSim& Sim = Fight.Sim;

		Fight.Tick(AtLamp);
		Fight.Tick(Firing(AtLamp));
		TestTrue(TEXT("the player can go still again"), Fight.WaitUntilStill(Hold));

		FVector WinchAim = FVector::ZeroVector;
		if (!TestTrue(TEXT("there is a line that meets the winch and hits nobody"), FindQuietWinchAim(Sim, WinchAim)))
		{
			return true;
		}
		Fight.Tick(Look(WinchAim, true));
		TestTrue(TEXT("a full wait into the window, the rattled clocks have run down"), Sim.Man(ELFMan::Pike).RattledLeft < LFTuning::RattledSeconds - 2.0f);

		const int32 Before = Fight.Log.Num();
		Fight.Tick(Firing(Look(WinchAim, true)));
		TestEqual(TEXT("the winch, with everyone already rattled: tripped, and nobody is rattled a second time"), Fight.Said(Before), FString(TEXT("Fired WinchTripped LeftStill:Fired")));
		TestEqual(TEXT("ManRattled was said four times in all"), Fight.Count(ELFFightEventType::ManRattled), LFManCount);
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			TestEqual(*FString::Printf(TEXT("%s is still Rattled"), ManName(Index)), Sim.Man(Index).State, ELFManState::Rattled);
			TestEqual(*FString::Printf(TEXT("%s's rattled clock starts again from RattledSeconds"), ManName(Index)), Sim.Man(Index).RattledLeft, LFTuning::RattledSeconds, 0.05f);
			TestEqual(*FString::Printf(TEXT("%s does not fall back a second time"), ManName(Index)), Sim.Man(Index).Cover, 0);
		}
	}

	// The same, for a man with somewhere to fall back to: the first man to reach his last cover.
	// Nobody has fired from a last cover yet, so the player behind the crate has not been hit.
	{
		FFight Fight;
		const FLFFightSim& Sim = Fight.Sim;
		const int32 LastCover = LFTuning::CoversPerLane - 1;

		int32 First = -1;
		Fight.TickUntil(Idle, 90.0f, [&Sim, &First, LastCover]()
		{
			for (int32 Index = 0; Index < LFManCount; ++Index)
			{
				if (Sim.Man(Index).State == ELFManState::Hiding && Sim.Man(Index).Cover == LastCover)
				{
					First = Index;
					return true;
				}
			}
			return false;
		});
		if (!TestTrue(TEXT("pressed: a man reaches his last cover"), LFIsManIndex(First)))
		{
			return true;
		}
		TestEqual(TEXT("pressed: the player has not been hit on the way"), Fight.Record.HitsTaken, 0);
		const FLFManSim& Man = Sim.Man(First);
		const FLFManLane& Lane = LFDeck::Lane(LFManAt(First));

		Fight.Tick(AtLamp);
		Fight.Tick(Firing(AtLamp));
		TestTrue(TEXT("pressed: the lamp is out"), Fight.Record.bLampOut);
		TestEqual(TEXT("pressed: the lamp rattles all four"), Fight.Count(ELFFightEventType::ManRattled), LFManCount);
		TestEqual(TEXT("pressed: the man at his last cover is Rattled"), Man.State, ELFManState::Rattled);
		TestEqual(TEXT("pressed: he falls back one cover"), Man.Cover, LastCover - 1);
		TestEqual(TEXT("pressed: MoveTo is that cover's hiding place"), Man.MoveTo, Lane.Covers[LastCover - 1].Feet, 0.01f);
		TestTrue(TEXT("pressed: he is on the move"), Man.bMoving);

		TestTrue(TEXT("pressed: the player can go still again"), Fight.WaitUntilStill(Hold));
		TestEqual(TEXT("pressed: he is still Rattled a full wait later"), Man.State, ELFManState::Rattled);

		FVector WinchAim = FVector::ZeroVector;
		if (!TestTrue(TEXT("pressed: there is a line that meets the winch and hits nobody"), FindQuietWinchAim(Sim, WinchAim)))
		{
			return true;
		}
		Fight.Tick(Look(WinchAim, true));

		const int32 Before = Fight.Log.Num();
		Fight.Tick(Firing(Look(WinchAim, true)));
		TestEqual(TEXT("pressed: the winch, with everyone already rattled, rattles nobody a second time"), Fight.Said(Before), FString(TEXT("Fired WinchTripped LeftStill:Fired")));
		TestEqual(TEXT("pressed: he is still Rattled"), Man.State, ELFManState::Rattled);
		TestEqual(TEXT("pressed: his rattled clock starts again from RattledSeconds"), Man.RattledLeft, LFTuning::RattledSeconds, 0.05f);
		TestEqual(TEXT("pressed: with a cover behind him to go to, he still does not fall back a second time"), Man.Cover, LastCover - 1);
		TestEqual(TEXT("pressed: he is still headed for, or at, the cover he fell back to"), Man.MoveTo, Lane.Covers[LastCover - 1].Feet, 0.01f);
	}

	// Rattled while leaned out at his first cover: there is nowhere further back, so he drops behind it at once.
	{
		FFight Fight;
		const FLFFightSim& Sim = Fight.Sim;
		const int32 Teague = LFIndex(ELFMan::Teague);
		const FLFManSim& Man = Sim.Man(Teague);
		const FLFManLane& Lane = LFDeck::Lane(ELFMan::Teague);

		TestTrue(TEXT("mid-lean: Teague leans out"), Fight.TickUntil(Idle, 10.0f, [&Man]() { return Man.State == ELFManState::LeanedOut; }));
		Fight.Tick(AtLamp);
		TestEqual(TEXT("mid-lean: he is still leaned out, at LeanFeet, when the player goes still"), Man.State, ELFManState::LeanedOut);
		TestEqual(TEXT("mid-lean: his feet are at LeanFeet"), Man.Feet, Lane.Covers[0].LeanFeet, 0.01f);

		Fight.Tick(Firing(AtLamp));
		TestEqual(TEXT("mid-lean: the lamp rattles him"), Man.State, ELFManState::Rattled);
		TestEqual(TEXT("mid-lean: he stays at cover 0"), Man.Cover, 0);
		TestEqual(TEXT("mid-lean: his feet are behind the cover in one step"), Man.Feet, Lane.Covers[0].Feet, 0.01f);
		TestEqual(TEXT("mid-lean: MoveTo is where he already is"), Man.MoveTo, Lane.Covers[0].Feet, 0.01f);
		TestFalse(TEXT("mid-lean: he is not on the move"), Man.bMoving);
		TestTrue(TEXT("mid-lean: he is crouched"), Man.IsCrouched());
		TestEqual(TEXT("mid-lean: his body in the scene is the crouched size"), Fight.BodyHeight(Teague), LFDeck::BodyCrouched.Z, 0.01);
		TestEqual(TEXT("mid-lean: his word is \"rattled\""), Fight.Word(Teague), FString(TEXT("rattled")));

		Fight.TickFor(Idle, 2.0f);
		TestEqual(TEXT("mid-lean: the shot he leaned out for is never fired"), Fight.Count(ELFFightEventType::ManFired, Teague), 0);
		TestEqual(TEXT("mid-lean: two seconds on he has not moved"), Man.Feet, Lane.Covers[0].Feet, 0.01f);
	}

	// Rattled while running up to his second cover: he turns round and runs back to the one he left.
	{
		FFight Fight;
		const FLFFightSim& Sim = Fight.Sim;
		const int32 Teague = LFIndex(ELFMan::Teague);
		const FLFManSim& Man = Sim.Man(Teague);
		const FLFManLane& Lane = LFDeck::Lane(ELFMan::Teague);

		TestTrue(TEXT("mid-run: Teague runs for his second cover"), Fight.TickUntil(Idle, 40.0f, [&Man]() { return Man.State == ELFManState::Running; }));
		Fight.TickFrames(Idle, 30);
		TestEqual(TEXT("mid-run: half a second on he is still Running"), Man.State, ELFManState::Running);
		TestEqual(TEXT("mid-run: he is headed for cover 1"), Man.Cover, 1);

		Fight.Tick(AtLamp);
		Fight.Tick(Firing(AtLamp));
		TestEqual(TEXT("mid-run: the lamp rattles him"), Man.State, ELFManState::Rattled);
		TestEqual(TEXT("mid-run: he goes back to the cover he had just left"), Man.Cover, 0);
		TestEqual(TEXT("mid-run: MoveTo is cover 0's hiding place"), Man.MoveTo, Lane.Covers[0].Feet, 0.01f);
		TestTrue(TEXT("mid-run: he is on the move"), Man.bMoving);
		TestFalse(TEXT("mid-run: on the move he is standing"), Man.IsCrouched());
		TestTrue(TEXT("mid-run: he is out between the two covers"), FVector::Dist(Man.Feet, Lane.Covers[0].Feet) > 50.0 && FVector::Dist(Man.Feet, Lane.Covers[1].Feet) > 50.0);

		TestTrue(TEXT("mid-run: he gets back to cover 0"), Fight.TickUntil(Idle, 10.0f, [&Man]() { return !Man.bMoving; }));
		TestEqual(TEXT("mid-run: he is at cover 0's hiding place"), Man.Feet, Lane.Covers[0].Feet, 0.01f);
		TestEqual(TEXT("mid-run: he is still Rattled when he gets there"), Man.State, ELFManState::Rattled);
		TestTrue(TEXT("mid-run: there he crouches"), Man.IsCrouched());
		TestEqual(TEXT("mid-run: he never reached cover 1, so he stays at cover 0"), Man.Cover, 0);
	}

	return true;
}

// --- The word over a man's head and the hand that can be hit -------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFightWordAndHandTest, "LowFerry.Rules.Fight.DrawingMeansHand", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFFightWordAndHandTest::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;

	// A whole trip up the lane for every man: hide, draw, lean, hide, draw, lean, hide, eye the rail, run.
	// On every frame "drawing" is over a man's head exactly when his gun hand can be hit.
	FFight Fight;
	const FLFFightSim& Sim = Fight.Sim;
	const FLFFightInput Idle = Look(FloorAim(), false);
	const int32 Teague = LFIndex(ELFMan::Teague);

	int32 Disagreements = 0;
	int32 DrawingFrames = 0;
	int32 AimingFrames = 0;
	int32 LeanNotAiming = 0;
	int32 RunFrames = 0;
	FString FirstDisagreement;

	const int32 Limit = FramesFor(40.0f);
	for (int32 Frame = 0; Frame < Limit && !(Sim.Man(Teague).State == ELFManState::Hiding && Sim.Man(Teague).Cover == 1); ++Frame)
	{
		Fight.Tick(Idle);
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			const FString Word = Fight.Word(Index);
			const bool bDrawing = Word == TEXT("drawing");
			if (bDrawing != Fight.HandOut(Index))
			{
				if (Disagreements == 0)
				{
					FirstDisagreement = FString::Printf(TEXT("frame %d, %s, word \"%s\""), Fight.Frames, ManName(Index), *Word);
				}
				++Disagreements;
			}

			DrawingFrames += bDrawing ? 1 : 0;
			if (Sim.Man(Index).State == ELFManState::LeanedOut)
			{
				++AimingFrames;
				LeanNotAiming += (Word == TEXT("aiming")) ? 0 : 1;
			}
			RunFrames += (Sim.Man(Index).State == ELFManState::Running) ? 1 : 0;
		}
	}

	TestTrue(TEXT("Teague went the whole way to his second cover"), Sim.Man(Teague).State == ELFManState::Hiding && Sim.Man(Teague).Cover == 1);
	TestTrue(TEXT("the men were seen drawing"), DrawingFrames > 0);
	TestTrue(TEXT("the men were seen leaned out"), AimingFrames > 0);
	TestTrue(TEXT("a man was seen running"), RunFrames > 0);
	TestEqual(*FString::Printf(TEXT("\"drawing\" is shown exactly when the gun hand can be hit (first disagreement: %s)"), *FirstDisagreement), Disagreements, 0);
	TestEqual(TEXT("a man leaned out always reads \"aiming\""), LeanNotAiming, 0);

	return true;
}

// --- The round flies the line that was drawn, even at a man on the move ---------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFightDrawnLineTest, "LowFerry.Rules.Fight.FiredLineIsDrawnLine", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFFightDrawnLineTest::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;

	FFight Fight;
	const FLFFightSim& Sim = Fight.Sim;
	const FLFFightInput Idle = Look(FloorAim(), false);
	const int32 Teague = LFIndex(ELFMan::Teague);
	const FLFManSim& Man = Sim.Man(Teague);

	TestTrue(TEXT("Teague runs for his second cover"), Fight.TickUntil(Idle, 40.0f, [&Man]() { return Man.State == ELFManState::Running; }));
	Fight.TickFrames(Idle, 20);
	if (!TestEqual(TEXT("a third of a second on he is still Running"), Man.State, ELFManState::Running))
	{
		return true;
	}

	// Frame N: go still, looking at him. The line drawn is worked out after he has taken this frame's step.
	const FVector Aim = Man.Chest();
	const FVector FeetBefore = Man.Feet;
	Fight.Tick(Look(Aim, true));
	TestTrue(TEXT("the player is still"), Sim.Player().bStill);
	TestEqual(TEXT("he is still Running on the frame the line is drawn"), Man.State, ELFManState::Running);
	TestFalse(TEXT("he moved on that frame, if slowly"), Man.Feet.Equals(FeetBefore, 0.01));
	const FLFShotPlan Drawn = Sim.Preview();
	TestTrue(TEXT("a straight line is drawn"), Drawn.bValid && !Drawn.bBent && Drawn.Points.Num() >= 2);

	// Frame N+1: the same aim, and the fire key.
	const int32 Before = Fight.Log.Num();
	Fight.Tick(Firing(Look(Aim, true)));
	const int32 FiredIndex = Fight.Find(ELFFightEventType::Fired, AnyMan, Before);
	if (!TestTrue(TEXT("the round is fired"), Fight.Log.IsValidIndex(FiredIndex)))
	{
		return true;
	}

	const FLFShotPlan& Flown = Fight.Log[FiredIndex].Plan;
	TestEqual(TEXT("the round ends the way the drawn line ended"), Flown.End, Drawn.End);
	TestEqual(TEXT("the round ends in the man the drawn line ended in"), Flown.Man, Drawn.Man);
	TestEqual(TEXT("the round bounces as often as the drawn line"), Flown.Bounces, Drawn.Bounces);
	if (TestEqual(TEXT("the round's line has as many points as the drawn line"), Flown.Points.Num(), Drawn.Points.Num()))
	{
		bool bSamePoints = true;
		for (int32 Index = 0; Index < Drawn.Points.Num(); ++Index)
		{
			bSamePoints = bSamePoints && Flown.Points[Index] == Drawn.Points[Index];
		}
		TestTrue(TEXT("every point of the round's line is the drawn line's point, exactly"), bSamePoints);
	}
	TestEqual(TEXT("what is filed in the record ends the same way"), Fight.Log[FiredIndex].Shot.End, Drawn.End);
	if (Drawn.End == ELFShotEnd::Killed && LFIsManIndex(Drawn.Man))
	{
		TestEqual(TEXT("a drawn line that ended in a man killed that man"), Fight.Record.Fate[Drawn.Man], ELFManFate::Dead);
		TestEqual(TEXT("and he is Down"), Sim.Man(Drawn.Man).State, ELFManState::Down);
	}

	return true;
}

// --- Holding the fight: a tick of no time -----------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFightHeldTest, "LowFerry.Rules.Fight.ZeroTickHolds", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFFightHeldTest::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;

	FFight Fight;
	const FLFFightInput Idle = Look(FloorAim(), false);

	// A second in, hold the fight for what would be five seconds of frames.
	Fight.TickFor(Idle, 1.0f);
	float TimeLeftBefore[LFManCount];
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		TimeLeftBefore[Index] = Fight.Sim.Man(Index).TimeLeft;
	}

	for (int32 Frame = 0; Frame < 300; ++Frame)
	{
		Fight.Sim.Tick(0.0f, Idle);
	}
	TestEqual(TEXT("ticks of no time say nothing"), Fight.Sim.DrainEvents().Num(), 0);
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		TestEqual(*FString::Printf(TEXT("%s is still Hiding after the hold"), ManName(Index)), Fight.Sim.Man(Index).State, ELFManState::Hiding);
		TestEqual(*FString::Printf(TEXT("%s's clock did not move during the hold"), ManName(Index)), Fight.Sim.Man(Index).TimeLeft, TimeLeftBefore[Index], 0.0001f);
	}

	// The fight carries on from where it was held: the first draw still comes HideMaxSeconds of ticked time in.
	const int32 Teague = LFIndex(ELFMan::Teague);
	TestTrue(TEXT("after the hold Teague shows himself"), Fight.TickUntil(Idle, 10.0f, [&Fight, Teague]() { return Fight.Sim.Man(Teague).State == ELFManState::Telegraphing; }));
	TestTrue(*FString::Printf(TEXT("he shows himself HideMaxSeconds of ticked time in (frame %d)"), Fight.Frames), FramesMatch(Fight.Frames, LFTuning::HideMaxSeconds));

	// The restart beat is held too.
	{
		FFight Stuck;
		const FLFFightInput Hold = Look(FloorAim(), true);
		for (int32 Round = 0; Round < LFStartingRounds; ++Round)
		{
			Stuck.WaitUntilStill(Hold);
			Stuck.Tick(Firing(Hold));
		}
		if (TestTrue(TEXT("five rounds into the planks: the restart is pending"), Stuck.Sim.IsRestartPending()))
		{
			for (int32 Frame = 0; Frame < 300; ++Frame)
			{
				Stuck.Sim.Tick(0.0f, Idle);
			}
			TestTrue(TEXT("ticks of no time do not run the restart beat down"), Stuck.Sim.IsRestartPending());
			TestEqual(TEXT("and say nothing"), Stuck.Sim.DrainEvents().Num(), 0);
		}
	}

	return true;
}

// --- The dark ---------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFightDarkTest, "LowFerry.Rules.Fight.Dark", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFFightDarkTest::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;

	const float LitChance = LFTuning::HitChance;
	const float DarkChance = LFTuning::HitChance * LFTuning::DarkHitScale;
	/** Keep the rolls this far from either chance, so the test never turns on the last bit of a float. */
	const float Clear = 0.02f;

	if (!TestTrue(TEXT("the dark chance is below the lit chance by more than the test's margins"), DarkChance + Clear < LitChance - Clear && DarkChance - Clear > 0.0f && LitChance + Clear < 1.0f))
	{
		return true;
	}

	FLFShotScene Deck;
	Deck.Shapes = LFDeck::StaticShapes();
	const FLFFightInput OutInTheOpen = Exposed(Look(FloorAim(), false));
	const int32 Teague = LFIndex(ELFMan::Teague);
	const int32 Marrow = LFIndex(ELFMan::Marrow);

	// In the light. Nothing is rolled before the first shots, and Teague's comes first, so his
	// shot is the stream's first roll. A roll between the two chances is a hit.
	{
		int32 BetweenSeed = -1;
		int32 OverSeed = -1;
		for (int32 Seed = 1; Seed <= 2000 && (BetweenSeed < 0 || OverSeed < 0); ++Seed)
		{
			const FRandomStream Mirror(Seed);
			const float Roll = Mirror.FRand();
			if (BetweenSeed < 0 && Roll >= DarkChance + Clear && Roll < LitChance - Clear)
			{
				BetweenSeed = Seed;
			}
			if (OverSeed < 0 && Roll >= LitChance + Clear)
			{
				OverSeed = Seed;
			}
		}
		TestTrue(TEXT("there is a seed whose first roll is between the dark chance and the lit chance"), BetweenSeed > 0);
		TestTrue(TEXT("there is a seed whose first roll is over the lit chance"), OverSeed > 0);

		const int32 Seeds[2] = { BetweenSeed, OverSeed };
		const bool bExpectHit[2] = { true, false };
		for (int32 Which = 0; Which < 2; ++Which)
		{
			if (Seeds[Which] <= 0)
			{
				continue;
			}

			FFight Fight(NoSecrets(), Seeds[Which]);
			TestTrue(TEXT("lit: somebody fires"), Fight.TickUntil(OutInTheOpen, 30.0f, [&Fight]() { return Fight.Count(ELFFightEventType::ManFired) >= 1; }));
			const int32 ShotIndex = Fight.Find(ELFFightEventType::ManFired);
			if (!Fight.Log.IsValidIndex(ShotIndex))
			{
				continue;
			}

			const FLFFightEvent& Shot = Fight.Log[ShotIndex];
			TestEqual(TEXT("lit: the first shot of the fight is Teague's"), Shot.Man, Teague);
			TestEqual(TEXT("lit: it is aimed at the chest out in the open"), Shot.To, OpenChest(), 0.01f);
			TestFalse(TEXT("lit: nothing stands between his gun and a chest out in the open"), Deck.IsBlocked(Shot.From, Shot.To));
			if (bExpectHit[Which])
			{
				TestTrue(TEXT("lit: a roll between the dark chance and the lit chance is a hit"), Shot.bFlag);
				TestTrue(TEXT("lit: the hit is counted in the record"), Fight.Record.HitsTaken >= 1);
			}
			else
			{
				TestFalse(TEXT("lit: a roll over the lit chance is a miss"), Shot.bFlag);
			}
		}
	}

	// In the dark. The lamp goes out on the second frame, so nobody fires until the men steady.
	// Then each rolls a fresh hide, in the men's order: four rolls. The man with the shortest
	// hide leans out first, and his shot is the fifth roll.
	{
		int32 BetweenSeed = -1;
		int32 UnderSeed = -1;
		int32 BetweenShooter = -1;
		int32 UnderShooter = -1;
		for (int32 Seed = 1; Seed <= 2000 && (BetweenSeed < 0 || UnderSeed < 0); ++Seed)
		{
			const FRandomStream Mirror(Seed);
			float Hides[LFManCount];
			for (int32 Index = 0; Index < LFManCount; ++Index)
			{
				Hides[Index] = LFTuning::HideMinSeconds + (LFTuning::HideMaxSeconds - LFTuning::HideMinSeconds) * Mirror.FRand();
			}
			const float Roll = Mirror.FRand();

			// Only seeds where one man is clearly first out, and he is not Wick, who never fires.
			int32 Shortest = 0;
			for (int32 Index = 1; Index < LFManCount; ++Index)
			{
				if (Hides[Index] < Hides[Shortest])
				{
					Shortest = Index;
				}
			}
			bool bClearlyFirst = Shortest != Marrow;
			for (int32 Index = 0; Index < LFManCount; ++Index)
			{
				if (Index != Shortest && Hides[Index] - Hides[Shortest] < 0.25f)
				{
					bClearlyFirst = false;
				}
			}
			if (!bClearlyFirst)
			{
				continue;
			}

			if (BetweenSeed < 0 && Roll >= DarkChance + Clear && Roll < LitChance - Clear)
			{
				BetweenSeed = Seed;
				BetweenShooter = Shortest;
			}
			if (UnderSeed < 0 && Roll < DarkChance - Clear)
			{
				UnderSeed = Seed;
				UnderShooter = Shortest;
			}
		}
		TestTrue(TEXT("there is a seed whose fifth roll is between the dark chance and the lit chance"), BetweenSeed > 0);
		TestTrue(TEXT("there is a seed whose fifth roll is under the dark chance"), UnderSeed > 0);

		const int32 Seeds[2] = { BetweenSeed, UnderSeed };
		const int32 Shooters[2] = { BetweenShooter, UnderShooter };
		const bool bExpectHit[2] = { false, true };
		const FLFFightInput AtLamp = Exposed(Look(LFDeck::PropCentre(ELFProp::Lamp), true));
		for (int32 Which = 0; Which < 2; ++Which)
		{
			if (Seeds[Which] <= 0)
			{
				continue;
			}

			FFight Fight(NoSecrets(), Seeds[Which]);
			Fight.Tick(AtLamp);
			Fight.Tick(Firing(AtLamp));
			TestTrue(TEXT("dark: the lamp is out"), Fight.Record.bLampOut);

			TestTrue(TEXT("dark: somebody fires once the men have steadied"), Fight.TickUntil(OutInTheOpen, 30.0f, [&Fight]() { return Fight.Count(ELFFightEventType::ManFired) >= 1; }));
			const int32 ShotIndex = Fight.Find(ELFFightEventType::ManFired);
			if (!Fight.Log.IsValidIndex(ShotIndex))
			{
				continue;
			}

			const FLFFightEvent& Shot = Fight.Log[ShotIndex];
			TestEqual(TEXT("dark: the first man to fire is the one who rolled the shortest hide"), Shot.Man, Shooters[Which]);
			TestFalse(TEXT("dark: nothing stands between his gun and a chest out in the open"), Deck.IsBlocked(Shot.From, Shot.To));
			if (bExpectHit[Which])
			{
				TestTrue(TEXT("dark: a roll under the dark chance is still a hit"), Shot.bFlag);
			}
			else
			{
				TestFalse(TEXT("dark: a roll between the dark chance and the lit chance, a hit in the light, is a miss"), Shot.bFlag);
				TestEqual(TEXT("dark: a miss is not counted as a hit"), Fight.Record.HitsTaken, 0);
			}
		}
	}

	return true;
}

// --- Playable trial. These exercise decisions across multiple breaths on the real deck. ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFTrialWindow, "LowFerry.Rules.Fight.TrialWarning", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFTrialWindow::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;
	for (const bool bLong : { true, false })
	{
		FLFCombatSettings Settings;
		Settings.bLongWarning = bLong;
		FFight Fight(AllFour(), TestSeed, Settings);
		const FLFFightSim& Sim = Fight.Sim;
		Fight.Tick(Firing(Look(LFDeck::PropCentre(ELFProp::Lamp), true)));
		TestTrue(TEXT("warning applied"), Fight.Record.bLampOut);
		TestEqual(TEXT("the trial recovers sooner after firing"), Sim.Player().RecoveryLeft, LFTuning::FireRecovery);
		TestEqual(TEXT("selected warning duration"), Sim.Man(0).RattledLeft, Settings.Rattled() - Step, 0.001f);
		const FLFFightInput First = Look(Sim.Man(0).Chest(), true);
		Fight.Tick(Calling(First));
		TestEqual(TEXT("a press in recovery is recorded"), Fight.Log.Last().Reason, ELFRefusal::Recovering);
		Fight.WaitUntilStill(First);
		Fight.Tick(Calling(Look(Sim.Man(1).Chest(), true)));
		TestTrue(TEXT("a late change of listener keeps the breath"), Sim.Player().bStill && Fight.Log.Last().Reason == ELFRefusal::ListenerChanged);
		Fight.Tick(First);
		for (int32 Target = 0; Target < 3; ++Target)
		{
			const FLFFightInput AtMan = Look(Sim.Man(Target).Chest(), true);
			if (!TestTrue(TEXT("a fresh breath"), Fight.WaitUntilStill(AtMan))) return false;
			Fight.Tick(Calling(AtMan));
			TestEqual(TEXT("surrender"), Fight.Record.Fate[Target], ELFManFate::BackedDown);
		}
		const int32 Last = LFIndex(ELFMan::Reese);
		TestEqual(TEXT("Reese visibly steadies"), Fight.Count(ELFFightEventType::ManSteadied, Last), 1);
		const FLFFightInput AtReese = Look(Sim.Man(Last).Chest(), true);
		Fight.WaitUntilStill(AtReese);
		Fight.Tick(Calling(AtReese));
		TestFalse(TEXT("intact secret cannot secure the fourth surrender alone"), Sim.IsWon());
		TestEqual(TEXT("steady call still spends a breath"), Sim.Player().RecoveryLeft, LFTuning::BreathRecoverySeconds);
		FVector Winch;
		if (!TestTrue(TEXT("the second warning is still possible"), FindQuietWinchAim(Sim, Winch))) return false;
		Fight.WaitUntilStill(Look(Winch, true));
		Fight.Tick(Firing(Look(Winch, true)));
		Fight.WaitUntilStill(AtReese);
		Fight.Tick(Calling(AtReese));
		TestTrue(TEXT("two warnings resolve the night"), Sim.IsWon());
		TestEqual(TEXT("three live rounds"), Fight.Record.LiveRounds(), 3);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFTrialBank, "LowFerry.Rules.Fight.TrialBank", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFTrialBank::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;
	const FVector Point = LFDeck::PropCentre(ELFProp::Winch) + FVector(0, 127, 0);
	FLFFightInput Bank = LookFrom(LFDeck::PlayerStartFeet() + FVector(-10, -1, 160), Point, true);
	Bank.Muzzle = LFDeck::PlayerStartFeet() + FVector(-30, -3, 160);
	for (int32 Scenario = 0; Scenario < 3; ++Scenario)
	{
		FFight Fight(AllFour(), TestSeed, FLFCombatSettings());
		const FLFFightSim& Sim = Fight.Sim;
		if (Scenario == 1)
		{
			Fight.TickFor(Look(FloorAim(), false), LFTuning::FirstDrawSeconds - 0.05f);
		}
		Fight.Tick(Bank);
		if (!TestTrue(TEXT("a loose winch aim picks the drawing hand"), Sim.IsAssisted() && Sim.Preview().End == ELFShotEnd::Disarmed)) return false;
		if (Scenario == 1)
		{
			Fight.TickFor(Bank, 4.0f);
			TestTrue(TEXT("hand withdrawn, previous selection lost"), Sim.LostSelection() && !Sim.Preview().bValid);
			Fight.Tick(Firing(Bank));
			TestEqual(TEXT("the stale shot cannot fire"), Fight.Record.LiveRounds(), 5);
			Fight.Tick(Firing(Look(FloorAim(), true)));
			TestEqual(TEXT("reacquiring and clicking at once cannot fire"), Fight.Record.LiveRounds(), 5);
			TestTrue(TEXT("a fresh aim restores a preview"), !Sim.LostSelection() && Sim.Preview().bValid);
			continue;
		}
		if (Scenario == 2)
		{
			Fight.Tick(Firing(Look(FloorAim(), true)));
			TestTrue(TEXT("retarget and fire on the same frame spends nothing"), Sim.LostSelection() && Fight.Record.LiveRounds() == 5);
			continue;
		}
		const FLFShotPlan Preview = Sim.Preview();
		Fight.Tick(Firing(Bank));
		const int32 Fired = Fight.Find(ELFFightEventType::Fired);
		if (!TestTrue(TEXT("assisted line fired"), Fired >= 0)) return false;
		const FLFFightEvent& Event = Fight.Log[Fired];
		TestTrue(TEXT("contacts and endpoint are identical"), Event.Plan.Points == Preview.Points && Event.Plan.Touched == Preview.Touched
			&& Event.Plan.End == Preview.End && Event.Plan.Man == Preview.Man && Event.Trace.bAssisted);
		TestEqual(TEXT("disarm first, rattle three"), Fight.Count(ELFFightEventType::ManRattled), 3);
		for (int32 Index = 1; Index < LFManCount; ++Index)
		{
			const FLFFightInput Aim = Look(Sim.Man(Index).Chest(), true);
			Fight.WaitUntilStill(Aim);
			Fight.Tick(Calling(Aim));
		}
		TestTrue(TEXT("one round, no kills"), Sim.IsWon() && Fight.Record.LiveRounds() == 4 && Fight.Record.MenDead() == 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFTrialBreath, "LowFerry.Rules.Fight.TrialBreath", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFTrialBreath::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;
	FLFCombatSettings Options;
	Options.bToggle = true;
	FFight Fight(AllFour(), TestSeed, Options);
	FLFFightSim& Sim = Fight.Sim;
	const FVector Target = Sim.Man(ELFMan::Teague).Chest();
	const FLFFightInput Tap = Look(Target, true);
	const FLFFightInput Up = Look(Target, false);
	Fight.Tick(Tap);
	Fight.TickFor(Up, 1.0f);
	TestTrue(TEXT("toggle holds without a button"), Sim.Player().bStill);
	TestEqual(TEXT("enemies slow to two percent"), Sim.TimeScale(), LFTuning::TrialTimeScale);
	TestTrue(TEXT("a ghost is available but unselected"), Sim.BendHint().bValid && !Sim.Preview().bBent);
	const float Fraction = Sim.Player().BreathLeft / Sim.Settings().Breath();
	Sim.SetAccessibility(true, true);
	TestEqual(TEXT("extended setting keeps the elapsed fraction"), Sim.Player().BreathLeft, LFTuning::ExtendedBreath * Fraction, 0.001f);
	Fight.Tick(Tap);
	TestEqual(TEXT("second tap is a quick cancel"), Sim.Player().RecoveryLeft, LFTuning::CancelRecovery);
	TestFalse(TEXT("no unselected bend counted as an active lethal preview"), Fight.Log.Last().Trace.End == ELFShotEnd::Killed);
	Fight.TickFor(Up, 0.4f);
	Fight.Tick(Tap);
	Fight.Tick(Bending(Up));
	TestTrue(TEXT("curve explicitly selected"), Sim.Preview().bBent && Sim.Preview().bValid);
	Fight.Tick(Walking(Bending(Up)));
	TestFalse(TEXT("movement cancels toggle"), Sim.Player().bStill);
	Fight.TickFor(Up, 1.0f);
	TestFalse(TEXT("cancel does not restart itself"), Sim.Player().bStill);
	Fight.Tick(Tap);
	Fight.Tick(Firing(Bending(Up)));
	TestEqual(TEXT("adding Shift on the firing frame shows the bend before committing it"), Fight.Record.LiveRounds(), 5);
	Fight.Tick(Bending(Up));
	Fight.Tick(Firing(Bending(Up)));
	TestEqual(TEXT("one round fired on the selected curve"), Fight.Record.LiveRounds(), 4);
	TestTrue(TEXT("shot has separate bend availability and selection"), Fight.Log.Last().Trace.bBendSelected && Fight.Log.Last().Trace.bBendAvailable);
	Fight.TickFor(Up, 2.0f);
	TestFalse(TEXT("no auto re-entry after firing"), Sim.Player().bStill);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFTrialRefresh, "LowFerry.Rules.Fight.TrialFreshWarning", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFTrialRefresh::RunTest(const FString& Parameters)
{
	using namespace LFFightSimTestPrivate;
	FFight Fight(AllFour(), TestSeed, FLFCombatSettings());
	const FLFFightSim& Sim = Fight.Sim;
	const FLFFightInput Lamp = Look(LFDeck::PropCentre(ELFProp::Lamp), true);
	Fight.Tick(Lamp);
	Fight.Tick(Firing(Lamp));
	const FLFFightInput First = Look(Sim.Man(0).Chest(), true);
	Fight.WaitUntilStill(First);
	Fight.Tick(Calling(First));
	FVector Contact;
	if (!TestTrue(TEXT("another warning is available"), FindQuietWinchAim(Sim, Contact))) return false;
	const FLFFightInput Winch = Look(Contact, true);
	Fight.WaitUntilStill(Winch);
	if (!TestTrue(TEXT("the first warning is still active"), Sim.Man(1).State == ELFManState::Rattled)) return false;
	Fight.Tick(Firing(Winch));
	TestTrue(TEXT("new winch warning even when already rattled"), Fight.Record.bWinchTripped);
	TestEqual(TEXT("no duplicate rattle events"), Fight.Count(ELFFightEventType::ManRattled), 4);
	for (int32 Index = 1; Index < LFManCount; ++Index)
	{
		const FLFFightInput AtMan = Look(Sim.Man(Index).Chest(), true);
		Fight.WaitUntilStill(AtMan);
		Fight.Tick(Calling(AtMan));
	}
	TestTrue(TEXT("fresh warning restores all three calls"), Sim.IsWon() && Fight.Record.LiveRounds() == 3);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
