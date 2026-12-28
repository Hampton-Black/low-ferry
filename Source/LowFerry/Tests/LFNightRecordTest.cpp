#include "Misc/AutomationTest.h"
#include "Rules/LFNightRecord.h"
#include "Rules/LFTuning.h"
#include "Rules/LFTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Helpers for this file only. The build merges .cpp files together, so they live in a
 * namespace named after the file.
 */
namespace LFNightRecordTestPrivate
{
	/** The missing sixth: the chamber that is empty with no casing. */
	inline constexpr int32 SixthChamber = LFChamberCount - 1;

	/** A night that has reached the deck: the job taken and the fight begun. */
	FLFNightRecord NightInFight()
	{
		FLFNightRecord Rec;
		Rec.TakeJob();
		Rec.BeginFight();
		return Rec;
	}

	/** Fires the next round and files what it did. Returns the chamber it came from. */
	int32 Shoot(FLFNightRecord& Rec, ELFShotEnd End, int32 ManIndex)
	{
		FLFShotRecord Shot;
		Shot.Chamber = Rec.FireRound();
		Shot.End = End;
		Shot.Man = ManIndex;
		Rec.RecordShot(Shot);
		return Shot.Chamber;
	}

	int32 Kill(FLFNightRecord& Rec, ELFMan Who)
	{
		return Shoot(Rec, ELFShotEnd::Killed, LFIndex(Who));
	}

	int32 Disarm(FLFNightRecord& Rec, ELFMan Who)
	{
		return Shoot(Rec, ELFShotEnd::Disarmed, LFIndex(Who));
	}

	/** A round that ends in nothing. */
	int32 Miss(FLFNightRecord& Rec)
	{
		return Shoot(Rec, ELFShotEnd::Nothing, -1);
	}

	/** Talks down every man still standing (anyone else refuses), then ends the fight. */
	void TalkDownTheRest(FLFNightRecord& Rec)
	{
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			Rec.BackDown(LFManAt(Index));
		}
		Rec.EndFightIfOver();
	}

	/** The three ways a man's fight can end, numbered 0 to 2. */
	ELFManFate EndingFate(int32 Digit)
	{
		if (Digit == 0)
		{
			return ELFManFate::BackedDown;
		}
		if (Digit == 1)
		{
			return ELFManFate::Disarmed;
		}
		return ELFManFate::Dead;
	}

	/**
	 * Plays a fight through to the given ending, one fate per man, and ends it.
	 * With bEmptyTheGun, every round the ending does not need is fired at nothing first,
	 * so the night reaches the phone with no live round.
	 */
	FLFNightRecord FightEndedAs(const ELFManFate* Wanted, bool bEmptyTheGun)
	{
		FLFNightRecord Rec = NightInFight();

		if (bEmptyTheGun)
		{
			int32 Needed = 0;
			for (int32 Index = 0; Index < LFManCount; ++Index)
			{
				if (Wanted[Index] != ELFManFate::BackedDown)
				{
					++Needed;
				}
			}
			for (int32 Pull = 0; Pull < LFChamberCount && Rec.LiveRounds() > Needed; ++Pull)
			{
				Miss(Rec);
			}
		}

		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			if (Wanted[Index] == ELFManFate::Dead)
			{
				Kill(Rec, LFManAt(Index));
			}
			else if (Wanted[Index] == ELFManFate::Disarmed)
			{
				Disarm(Rec, LFManAt(Index));
			}
			else
			{
				Rec.BackDown(LFManAt(Index));
			}
		}

		Rec.EndFightIfOver();
		return Rec;
	}

	int32 CountChambers(const FLFNightRecord& Rec, ELFChamber Kind)
	{
		int32 Count = 0;
		for (int32 Index = 0; Index < LFChamberCount; ++Index)
		{
			if (Rec.Chambers[Index] == Kind)
			{
				++Count;
			}
		}
		return Count;
	}

	/** True if the two records hold the same facts. Shots and call lines are compared by count. */
	bool SameFacts(const FLFNightRecord& A, const FLFNightRecord& B)
	{
		if (A.Night != B.Night || A.Phase != B.Phase)
		{
			return false;
		}
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			if (A.bSecretKnown[Index] != B.bSecretKnown[Index] || A.Fate[Index] != B.Fate[Index])
			{
				return false;
			}
		}
		for (int32 Index = 0; Index < LFChamberCount; ++Index)
		{
			if (A.Chambers[Index] != B.Chambers[Index] || A.CasingMan[Index] != B.CasingMan[Index])
			{
				return false;
			}
		}
		return A.Shots.Num() == B.Shots.Num()
			&& A.bLampOut == B.bLampOut
			&& A.bWinchTripped == B.bWinchTripped
			&& A.HitsTaken == B.HitsTaken
			&& A.FightAttempts == B.FightAttempts
			&& A.BreathsHeld == B.BreathsHeld
			&& A.BreathsHeldWithKillLine == B.BreathsHeldWithKillLine
			&& A.Phone == B.Phone
			&& A.CallEnding == B.CallEnding
			&& A.Returned == B.Returned
			&& A.bOfferMade == B.bOfferMade
			&& A.Call.Num() == B.Call.Num();
	}
}

// --- A fresh night -------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFNightRecordFreshNightTest, "LowFerry.Rules.Record.FreshNight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFNightRecordFreshNightTest::RunTest(const FString& Parameters)
{
	namespace Rig = LFNightRecordTestPrivate;

	FLFNightRecord Rec;

	TestEqual(TEXT("a fresh night is night 1"), Rec.Night, 1);
	TestTrue(TEXT("a fresh night starts in the Arrive phase"), Rec.Phase == ELFPhase::Arrive);

	TestEqual(TEXT("a fresh night has five live rounds"), Rec.LiveRounds(), LFStartingRounds);
	TestEqual(TEXT("a fresh night has fired no rounds"), Rec.RoundsFired(), 0);
	for (int32 Index = 0; Index < LFStartingRounds; ++Index)
	{
		TestTrue(FString::Printf(TEXT("chamber %d starts Live"), Index), Rec.Chambers[Index] == ELFChamber::Live);
	}
	TestTrue(TEXT("chamber 5, the missing sixth, starts Empty"), Rec.Chambers[Rig::SixthChamber] == ELFChamber::Empty);
	for (int32 Index = 0; Index < LFChamberCount; ++Index)
	{
		TestEqual(FString::Printf(TEXT("chamber %d starts with no name on a casing"), Index), Rec.CasingMan[Index], -1);
	}

	TestEqual(TEXT("the sign starts at the starting population"), Rec.Population(), LFTuning::StartingPopulation);
	TestEqual(TEXT("four men are Standing before the fight"), Rec.MenStanding(), LFManCount);
	TestEqual(TEXT("nobody is dead on a fresh night"), Rec.MenDead(), 0);
	TestEqual(TEXT("nobody is forgotten on a fresh night"), Rec.MenForgotten(), 0);
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		const ELFMan Who = LFManAt(Index);
		TestFalse(FString::Printf(TEXT("man %d: no secret is known on a fresh night"), Index), Rec.bSecretKnown[Index]);
		TestTrue(FString::Printf(TEXT("man %d: Standing on a fresh night"), Index), Rec.Fate[Index] == ELFManFate::Standing);
		TestFalse(FString::Printf(TEXT("man %d: not dead on a fresh night"), Index), Rec.IsDead(Who));
		TestFalse(FString::Printf(TEXT("man %d: not returned on a fresh night"), Index), Rec.IsReturned(Who));
		TestFalse(FString::Printf(TEXT("man %d: not forgotten on a fresh night"), Index), Rec.IsForgotten(Who));
		TestFalse(FString::Printf(TEXT("man %d: not in town before the fight"), Index), Rec.IsHere(Who));
	}

	TestTrue(TEXT("the phone is Silent on a fresh night"), Rec.Phone == ELFPhoneState::Silent);
	TestTrue(TEXT("the call ending starts as NeverAnswered"), Rec.CallEnding == ELFCallEnding::NeverAnswered);
	TestTrue(TEXT("nobody has been returned on a fresh night"), Rec.Returned == ELFReturned::Nobody);
	TestFalse(TEXT("the other line is not taken on a fresh night"), Rec.OtherLineTaken());
	TestFalse(TEXT("no offer has been made on a fresh night"), Rec.bOfferMade);
	TestEqual(TEXT("the call has no lines on a fresh night"), Rec.Call.Num(), 0);

	TestEqual(TEXT("no shots are filed on a fresh night"), Rec.Shots.Num(), 0);
	TestFalse(TEXT("the lamp is lit on a fresh night"), Rec.bLampOut);
	TestFalse(TEXT("the winch is untripped on a fresh night"), Rec.bWinchTripped);
	TestEqual(TEXT("no hits are taken on a fresh night"), Rec.HitsTaken, 0);
	TestEqual(TEXT("FightAttempts is 0 before the fight"), Rec.FightAttempts, 0);
	TestEqual(TEXT("no breaths are held on a fresh night"), Rec.BreathsHeld, 0);
	TestEqual(TEXT("no breaths with a kill line on a fresh night"), Rec.BreathsHeldWithKillLine, 0);

	TestFalse(TEXT("FightOver is false before the fight"), Rec.FightOver());
	TestFalse(TEXT("the doors are shut before the fight"), Rec.DoorsOpen());
	TestFalse(TEXT("nothing can be traded before the fight"), Rec.CanTrade());
	TestEqual(TEXT("there are no trade options before the fight"), Rec.TradeOptions().Num(), 0);

	return true;
}

// --- StartNight ----------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFNightRecordStartNightTest, "LowFerry.Rules.Record.StartNight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFNightRecordStartNightTest::RunTest(const FString& Parameters)
{
	namespace Rig = LFNightRecordTestPrivate;

	// A whole night, played to its end, with as much changed as can be.
	FLFNightRecord Rec;
	Rec.LearnSecret(ELFMan::Teague);
	Rec.TakeJob();
	Rec.LearnSecret(ELFMan::Reese);
	Rec.BeginFight();
	Rec.TakeHit();
	Rec.NoteHeldBreath(true);
	Rig::Kill(Rec, ELFMan::Teague);
	FLFShotRecord Warning;
	Warning.Chamber = Rec.FireRound();
	Warning.bPutOutLamp = true;
	Warning.bTrippedWinch = true;
	Rec.RecordShot(Warning);
	Rig::TalkDownTheRest(Rec);
	Rec.PickUpPhone();
	Rec.bOfferMade = true;
	FLFCallLine Line;
	Line.Text = TEXT("Low Ferry exchange.");
	Rec.Call.Add(Line);
	TestTrue(TEXT("the night being reset ended in a trade"), Rec.Trade(ELFReturned::Teague));

	Rec.StartNight(3);

	FLFNightRecord Fresh;
	Fresh.Night = 3;
	TestEqual(TEXT("StartNight keeps the night number it is given"), Rec.Night, 3);
	TestTrue(TEXT("StartNight resets everything else to the start of a night"), Rig::SameFacts(Fresh, Rec));
	TestTrue(TEXT("StartNight returns to the Arrive phase"), Rec.Phase == ELFPhase::Arrive);
	TestEqual(TEXT("StartNight restores five live rounds"), Rec.LiveRounds(), LFStartingRounds);
	TestTrue(TEXT("StartNight leaves the sixth chamber Empty"), Rec.Chambers[Rig::SixthChamber] == ELFChamber::Empty);
	TestEqual(TEXT("StartNight restores the starting population"), Rec.Population(), LFTuning::StartingPopulation);
	TestFalse(TEXT("StartNight forgets the secrets"), Rec.bSecretKnown[LFIndex(ELFMan::Teague)] || Rec.bSecretKnown[LFIndex(ELFMan::Reese)]);
	TestTrue(TEXT("StartNight silences the phone"), Rec.Phone == ELFPhoneState::Silent);
	TestTrue(TEXT("StartNight returns nobody"), Rec.Returned == ELFReturned::Nobody);
	TestEqual(TEXT("StartNight clears the shots"), Rec.Shots.Num(), 0);
	TestEqual(TEXT("StartNight clears the call"), Rec.Call.Num(), 0);
	TestEqual(TEXT("StartNight clears the held breaths"), Rec.BreathsHeld, 0);
	TestEqual(TEXT("StartNight clears FightAttempts"), Rec.FightAttempts, 0);
	TestFalse(TEXT("StartNight shuts the doors"), Rec.DoorsOpen());

	return true;
}

// --- Phase guards --------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFNightRecordPhaseGuardsTest, "LowFerry.Rules.Record.PhaseGuards",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFNightRecordPhaseGuardsTest::RunTest(const FString& Parameters)
{
	namespace Rig = LFNightRecordTestPrivate;

	FLFShotRecord Stray;
	Stray.Chamber = 0;
	Stray.End = ELFShotEnd::Killed;
	Stray.Man = LFIndex(ELFMan::Teague);
	Stray.bPutOutLamp = true;
	Stray.bTrippedWinch = true;

	FLFNightRecord Rec;

	// Arrive.
	TestFalse(TEXT("BeginFight is refused from Arrive"), Rec.BeginFight());
	TestTrue(TEXT("a refused BeginFight leaves the phase at Arrive"), Rec.Phase == ELFPhase::Arrive);
	TestEqual(TEXT("a refused BeginFight leaves FightAttempts at 0"), Rec.FightAttempts, 0);
	TestEqual(TEXT("FireRound returns -1 in Arrive"), Rec.FireRound(), -1);
	TestEqual(TEXT("a refused FireRound leaves five live rounds"), Rec.LiveRounds(), LFStartingRounds);
	TestFalse(TEXT("RestartFight is refused in Arrive"), Rec.RestartFight());
	TestFalse(TEXT("BackDown is refused in Arrive"), Rec.BackDown(ELFMan::Teague));
	TestFalse(TEXT("EndFightIfOver does nothing in Arrive"), Rec.EndFightIfOver());
	TestFalse(TEXT("PickUpPhone is refused in Arrive"), Rec.PickUpPhone());
	TestFalse(TEXT("PutDownPhone is refused in Arrive"), Rec.PutDownPhone());
	TestFalse(TEXT("Trade is refused in Arrive"), Rec.Trade(ELFReturned::OtherLine));
	TestFalse(TEXT("KeepRounds is refused in Arrive"), Rec.KeepRounds());
	TestFalse(TEXT("EndCallNoRounds is refused in Arrive"), Rec.EndCallNoRounds());
	TestEqual(TEXT("TakeHit counts nothing in Arrive"), Rec.TakeHit(), 0);
	Rec.NoteHeldBreath(true);
	Rec.RecordShot(Stray);
	TestEqual(TEXT("RecordShot files nothing in Arrive"), Rec.Shots.Num(), 0);
	FLFNightRecord Fresh;
	TestTrue(TEXT("changes refused in Arrive change nothing"), Rig::SameFacts(Fresh, Rec));

	TestTrue(TEXT("LearnSecret works in Arrive"), Rec.LearnSecret(ELFMan::Teague));
	TestTrue(TEXT("a learned secret is known"), Rec.bSecretKnown[LFIndex(ELFMan::Teague)]);
	TestFalse(TEXT("LearnSecret returns false for a secret already known"), Rec.LearnSecret(ELFMan::Teague));
	TestTrue(TEXT("a secret learned twice is still known"), Rec.bSecretKnown[LFIndex(ELFMan::Teague)]);

	// AskAround.
	TestTrue(TEXT("TakeJob works in Arrive"), Rec.TakeJob());
	TestTrue(TEXT("TakeJob moves the night to AskAround"), Rec.Phase == ELFPhase::AskAround);
	TestFalse(TEXT("TakeJob is refused a second time"), Rec.TakeJob());
	TestTrue(TEXT("LearnSecret works in AskAround"), Rec.LearnSecret(ELFMan::Pike));
	TestTrue(TEXT("a secret learned in AskAround is known"), Rec.bSecretKnown[LFIndex(ELFMan::Pike)]);
	TestEqual(TEXT("FireRound returns -1 in AskAround"), Rec.FireRound(), -1);
	TestFalse(TEXT("RestartFight is refused in AskAround"), Rec.RestartFight());
	TestFalse(TEXT("BackDown is refused in AskAround"), Rec.BackDown(ELFMan::Teague));
	TestFalse(TEXT("EndFightIfOver does nothing in AskAround"), Rec.EndFightIfOver());
	TestFalse(TEXT("PickUpPhone is refused in AskAround"), Rec.PickUpPhone());
	Rec.RecordShot(Stray);
	TestEqual(TEXT("RecordShot files nothing in AskAround"), Rec.Shots.Num(), 0);
	TestEqual(TEXT("four men are still Standing in AskAround"), Rec.MenStanding(), LFManCount);
	TestEqual(TEXT("five rounds are still live in AskAround"), Rec.LiveRounds(), LFStartingRounds);
	TestFalse(TEXT("the lamp is still lit in AskAround"), Rec.bLampOut);

	// Fight.
	TestTrue(TEXT("BeginFight works from AskAround"), Rec.BeginFight());
	TestTrue(TEXT("BeginFight moves the night to Fight"), Rec.Phase == ELFPhase::Fight);
	TestEqual(TEXT("the first try is FightAttempts 1"), Rec.FightAttempts, 1);
	TestFalse(TEXT("BeginFight is refused in Fight"), Rec.BeginFight());
	TestEqual(TEXT("a refused BeginFight leaves FightAttempts at 1"), Rec.FightAttempts, 1);
	TestFalse(TEXT("LearnSecret is refused in Fight"), Rec.LearnSecret(ELFMan::Marrow));
	TestFalse(TEXT("a secret refused in Fight is not known"), Rec.bSecretKnown[LFIndex(ELFMan::Marrow)]);
	TestFalse(TEXT("TakeJob is refused in Fight"), Rec.TakeJob());
	TestFalse(TEXT("PickUpPhone is refused in Fight"), Rec.PickUpPhone());
	TestFalse(TEXT("PutDownPhone is refused in Fight"), Rec.PutDownPhone());
	TestFalse(TEXT("Trade is refused in Fight"), Rec.Trade(ELFReturned::OtherLine));
	TestFalse(TEXT("KeepRounds is refused in Fight"), Rec.KeepRounds());
	TestFalse(TEXT("EndCallNoRounds is refused in Fight"), Rec.EndCallNoRounds());
	TestTrue(TEXT("refused call changes leave the phase at Fight"), Rec.Phase == ELFPhase::Fight);
	TestTrue(TEXT("refused call changes leave the phone Silent"), Rec.Phone == ELFPhoneState::Silent);
	TestEqual(TEXT("FireRound works in Fight"), Rec.FireRound(), 0);

	// Aftermath.
	Rig::TalkDownTheRest(Rec);
	TestTrue(TEXT("the fight ended and the night is in Aftermath"), Rec.Phase == ELFPhase::Aftermath);
	const FLFNightRecord After = Rec;
	TestEqual(TEXT("FireRound returns -1 in Aftermath"), Rec.FireRound(), -1);
	TestFalse(TEXT("LearnSecret is refused in Aftermath"), Rec.LearnSecret(ELFMan::Marrow));
	TestFalse(TEXT("BackDown is refused in Aftermath"), Rec.BackDown(ELFMan::Teague));
	TestFalse(TEXT("RestartFight is refused in Aftermath"), Rec.RestartFight());
	TestFalse(TEXT("BeginFight is refused in Aftermath"), Rec.BeginFight());
	TestFalse(TEXT("TakeJob is refused in Aftermath"), Rec.TakeJob());
	TestFalse(TEXT("EndFightIfOver does not end the fight twice"), Rec.EndFightIfOver());
	TestFalse(TEXT("Trade is refused before the phone is picked up"), Rec.Trade(ELFReturned::OtherLine));
	TestFalse(TEXT("KeepRounds is refused before the phone is picked up"), Rec.KeepRounds());
	TestFalse(TEXT("EndCallNoRounds is refused before the phone is picked up"), Rec.EndCallNoRounds());
	TestEqual(TEXT("TakeHit counts nothing in Aftermath"), Rec.TakeHit(), After.HitsTaken);
	Rec.NoteHeldBreath(true);
	TestFalse(TEXT("PutDownPhone is refused before the phone is picked up"), Rec.PutDownPhone());
	Rec.RecordShot(Stray);
	TestTrue(TEXT("changes refused in Aftermath change nothing"), Rig::SameFacts(After, Rec));

	// Call.
	TestTrue(TEXT("PickUpPhone works in Aftermath"), Rec.PickUpPhone());
	const FLFNightRecord OnThePhone = Rec;
	TestFalse(TEXT("PickUpPhone is refused while already in the call"), Rec.PickUpPhone());
	TestEqual(TEXT("FireRound returns -1 in Call"), Rec.FireRound(), -1);
	TestFalse(TEXT("LearnSecret is refused in Call"), Rec.LearnSecret(ELFMan::Marrow));
	TestFalse(TEXT("RestartFight is refused in Call"), Rec.RestartFight());
	TestFalse(TEXT("BackDown is refused in Call"), Rec.BackDown(ELFMan::Teague));
	Rec.RecordShot(Stray);
	TestEqual(TEXT("TakeHit counts nothing in Call"), Rec.TakeHit(), OnThePhone.HitsTaken);
	Rec.NoteHeldBreath(true);
	// Before she has made the offer there is nothing to buy, nothing to turn down, and
	// (with rounds in the gun) no saying there was nothing to trade.
	TestTrue(TEXT("a round is live in the call"), Rec.LiveRounds() > 0);
	TestFalse(TEXT("Trade is refused before the offer is made"), Rec.Trade(ELFReturned::OtherLine));
	TestFalse(TEXT("KeepRounds is refused before the offer is made"), Rec.KeepRounds());
	TestFalse(TEXT("EndCallNoRounds is refused with a live round"), Rec.EndCallNoRounds());
	TestTrue(TEXT("changes refused in Call change nothing"), Rig::SameFacts(OnThePhone, Rec));

	// WalkHome.
	Rec.bOfferMade = true;
	TestTrue(TEXT("KeepRounds works in the call once the offer is made"), Rec.KeepRounds());
	TestTrue(TEXT("the call is over and the night is in WalkHome"), Rec.Phase == ELFPhase::WalkHome);
	const FLFNightRecord Home = Rec;
	TestEqual(TEXT("FireRound returns -1 in WalkHome"), Rec.FireRound(), -1);
	TestFalse(TEXT("LearnSecret is refused in WalkHome"), Rec.LearnSecret(ELFMan::Marrow));
	TestFalse(TEXT("TakeJob is refused in WalkHome"), Rec.TakeJob());
	TestFalse(TEXT("BeginFight is refused in WalkHome"), Rec.BeginFight());
	TestFalse(TEXT("RestartFight is refused in WalkHome"), Rec.RestartFight());
	TestFalse(TEXT("BackDown is refused in WalkHome"), Rec.BackDown(ELFMan::Teague));
	TestFalse(TEXT("PickUpPhone is refused once the line is dead"), Rec.PickUpPhone());
	TestFalse(TEXT("PutDownPhone is refused once the line is dead"), Rec.PutDownPhone());
	TestFalse(TEXT("Trade is refused once the line is dead"), Rec.Trade(ELFReturned::OtherLine));
	TestFalse(TEXT("KeepRounds is refused once the line is dead"), Rec.KeepRounds());
	TestFalse(TEXT("EndCallNoRounds is refused once the line is dead"), Rec.EndCallNoRounds());
	TestEqual(TEXT("TakeHit counts nothing in WalkHome"), Rec.TakeHit(), Home.HitsTaken);
	Rec.NoteHeldBreath(true);
	Rec.RecordShot(Stray);
	TestTrue(TEXT("changes refused in WalkHome change nothing"), Rig::SameFacts(Home, Rec));

	return true;
}

// --- FireRound -----------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFNightRecordFireRoundTest, "LowFerry.Rules.Record.FireRound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFNightRecordFireRoundTest::RunTest(const FString& Parameters)
{
	namespace Rig = LFNightRecordTestPrivate;

	FLFNightRecord Rec = Rig::NightInFight();

	for (int32 Index = 0; Index < LFStartingRounds; ++Index)
	{
		const int32 Fired = Rec.FireRound();
		TestEqual(FString::Printf(TEXT("pull %d fires chamber %d"), Index + 1, Index), Fired, Index);
		TestTrue(FString::Printf(TEXT("chamber %d is Spent once fired"), Index), Rec.Chambers[Index] == ELFChamber::Spent);
		TestEqual(FString::Printf(TEXT("live rounds after pull %d"), Index + 1), Rec.LiveRounds(), LFStartingRounds - Index - 1);
		TestEqual(FString::Printf(TEXT("rounds fired after pull %d"), Index + 1), Rec.RoundsFired(), Index + 1);
		TestEqual(FString::Printf(TEXT("chamber %d has no name on its casing until a kill is filed"), Index), Rec.CasingMan[Index], -1);
	}

	const FLFNightRecord Emptied = Rec;
	TestEqual(TEXT("the sixth pull returns -1"), Rec.FireRound(), -1);
	TestTrue(TEXT("the sixth pull changes nothing"), Rig::SameFacts(Emptied, Rec));
	TestTrue(TEXT("the sixth chamber is still Empty after six pulls"), Rec.Chambers[Rig::SixthChamber] == ELFChamber::Empty);
	TestEqual(TEXT("no live rounds are left after five pulls"), Rec.LiveRounds(), 0);
	TestEqual(TEXT("five rounds were fired"), Rec.RoundsFired(), LFStartingRounds);
	TestEqual(TEXT("five chambers are Spent"), Rig::CountChambers(Rec, ELFChamber::Spent), LFStartingRounds);

	return true;
}

// --- RecordShot ----------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFNightRecordShotTest, "LowFerry.Rules.Record.RecordShot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFNightRecordShotTest::RunTest(const FString& Parameters)
{
	namespace Rig = LFNightRecordTestPrivate;

	const int32 Teague = LFIndex(ELFMan::Teague);
	const int32 Pike = LFIndex(ELFMan::Pike);
	const int32 Marrow = LFIndex(ELFMan::Marrow);
	const int32 Reese = LFIndex(ELFMan::Reese);

	FLFNightRecord Rec = Rig::NightInFight();

	// A kill.
	const int32 First = Rig::Kill(Rec, ELFMan::Teague);
	TestEqual(TEXT("the first round comes from chamber 0"), First, 0);
	TestTrue(TEXT("a kill sets the man's fate to Dead"), Rec.Fate[Teague] == ELFManFate::Dead);
	TestEqual(TEXT("a kill writes the man's index on the casing"), Rec.CasingMan[0], Teague);
	TestTrue(TEXT("a killed man is dead"), Rec.IsDead(ELFMan::Teague));
	TestTrue(TEXT("a killed man is forgotten"), Rec.IsForgotten(ELFMan::Teague));
	TestFalse(TEXT("a killed man is not returned"), Rec.IsReturned(ELFMan::Teague));
	TestFalse(TEXT("a killed man is not here"), Rec.IsHere(ELFMan::Teague));
	TestEqual(TEXT("one man forgotten: the population drops by one"), Rec.Population(), LFTuning::StartingPopulation - 1);
	TestEqual(TEXT("one man dead"), Rec.MenDead(), 1);
	TestEqual(TEXT("one man forgotten"), Rec.MenForgotten(), 1);
	TestEqual(TEXT("three men Standing after one kill"), Rec.MenStanding(), 3);
	TestEqual(TEXT("one shot filed"), Rec.Shots.Num(), 1);

	// A second kill.
	const int32 Second = Rig::Kill(Rec, ELFMan::Marrow);
	TestEqual(TEXT("the second round comes from chamber 1"), Second, 1);
	TestTrue(TEXT("the second kill sets Marrow's fate to Dead"), Rec.Fate[Marrow] == ELFManFate::Dead);
	TestEqual(TEXT("the second casing carries Marrow's index"), Rec.CasingMan[1], Marrow);
	TestEqual(TEXT("the first casing still carries Teague's index"), Rec.CasingMan[0], Teague);
	TestEqual(TEXT("two men forgotten: the population drops by two"), Rec.Population(), LFTuning::StartingPopulation - 2);
	TestEqual(TEXT("two men forgotten"), Rec.MenForgotten(), 2);

	// A disarm.
	const int32 Third = Rig::Disarm(Rec, ELFMan::Pike);
	TestEqual(TEXT("the third round comes from chamber 2"), Third, 2);
	TestTrue(TEXT("a disarm sets the man's fate to Disarmed"), Rec.Fate[Pike] == ELFManFate::Disarmed);
	TestEqual(TEXT("a disarm writes no name on the casing"), Rec.CasingMan[2], -1);
	TestFalse(TEXT("a disarmed man is not dead"), Rec.IsDead(ELFMan::Pike));
	TestFalse(TEXT("a disarmed man is not forgotten"), Rec.IsForgotten(ELFMan::Pike));
	TestEqual(TEXT("a disarm forgets nobody"), Rec.MenForgotten(), 2);
	TestEqual(TEXT("a disarm leaves the population alone"), Rec.Population(), LFTuning::StartingPopulation - 2);

	// The lamp, by way of the bell.
	FLFShotRecord LampShot;
	LampShot.Chamber = Rec.FireRound();
	LampShot.Bounces = 1;
	LampShot.Touched.Add(ELFProp::Bell);
	LampShot.Touched.Add(ELFProp::Lamp);
	LampShot.bPutOutLamp = true;
	TestFalse(TEXT("the lamp is lit until a round puts it out"), Rec.bLampOut);
	Rec.RecordShot(LampShot);
	TestTrue(TEXT("bPutOutLamp puts the lamp out"), Rec.bLampOut);
	TestFalse(TEXT("the lamp shot does not trip the winch"), Rec.bWinchTripped);

	// The winch.
	FLFShotRecord WinchShot;
	WinchShot.Chamber = Rec.FireRound();
	WinchShot.Bounces = 1;
	WinchShot.Touched.Add(ELFProp::Winch);
	WinchShot.bTrippedWinch = true;
	Rec.RecordShot(WinchShot);
	TestTrue(TEXT("bTrippedWinch trips the winch"), Rec.bWinchTripped);
	TestTrue(TEXT("the lamp stays out after a later shot"), Rec.bLampOut);
	TestEqual(TEXT("warning shots forget nobody"), Rec.MenForgotten(), 2);
	TestEqual(TEXT("warning shots leave the population alone"), Rec.Population(), LFTuning::StartingPopulation - 2);
	TestTrue(TEXT("warning shots leave Reese Standing"), Rec.Fate[Reese] == ELFManFate::Standing);

	// The shots are kept oldest first, as they were filed.
	TestEqual(TEXT("five shots filed"), Rec.Shots.Num(), LFStartingRounds);
	if (Rec.Shots.Num() == LFStartingRounds)
	{
		for (int32 Index = 0; Index < LFStartingRounds; ++Index)
		{
			TestEqual(FString::Printf(TEXT("shot %d came from chamber %d"), Index, Index), Rec.Shots[Index].Chamber, Index);
		}
		TestTrue(TEXT("shot 0 is filed as a kill"), Rec.Shots[0].End == ELFShotEnd::Killed);
		TestEqual(TEXT("shot 0 is filed against Teague"), Rec.Shots[0].Man, Teague);
		TestTrue(TEXT("shot 2 is filed as a disarm"), Rec.Shots[2].End == ELFShotEnd::Disarmed);
		TestEqual(TEXT("shot 2 is filed against Pike"), Rec.Shots[2].Man, Pike);
		TestTrue(TEXT("shot 3 is filed as the lamp shot"), Rec.Shots[3].bPutOutLamp);
		TestEqual(TEXT("shot 3 keeps its bounce count"), Rec.Shots[3].Bounces, 1);
		TestEqual(TEXT("shot 3 keeps the props it touched"), Rec.Shots[3].Touched.Num(), 2);
		TestTrue(TEXT("shot 4 is filed as the winch shot"), Rec.Shots[4].bTrippedWinch);
	}

	// A man who is not Standing is left as he is, and the shot is still filed.
	FLFNightRecord Late = Rig::NightInFight();
	Rig::Disarm(Late, ELFMan::Pike);
	const int32 AtDisarmed = Rig::Kill(Late, ELFMan::Pike);
	TestTrue(TEXT("a kill filed against a disarmed man leaves him Disarmed"), Late.Fate[Pike] == ELFManFate::Disarmed);
	TestEqual(TEXT("a kill filed against a disarmed man names no casing"), Late.CasingMan[AtDisarmed], -1);
	TestEqual(TEXT("a shot at a man who is not Standing is still filed"), Late.Shots.Num(), 2);
	TestEqual(TEXT("a kill filed against a disarmed man forgets nobody"), Late.Population(), LFTuning::StartingPopulation);

	TestTrue(TEXT("Reese backs down"), Late.BackDown(ELFMan::Reese));
	Rig::Kill(Late, ELFMan::Reese);
	TestTrue(TEXT("a kill filed against a man who backed down leaves him BackedDown"), Late.Fate[Reese] == ELFManFate::BackedDown);

	const int32 Killing = Rig::Kill(Late, ELFMan::Teague);
	const int32 AtDead = Rig::Disarm(Late, ELFMan::Teague);
	TestTrue(TEXT("a disarm filed against a dead man leaves him Dead"), Late.Fate[Teague] == ELFManFate::Dead);
	TestEqual(TEXT("the killing casing keeps the dead man's index"), Late.CasingMan[Killing], Teague);
	TestEqual(TEXT("the later casing carries no name"), Late.CasingMan[AtDead], -1);
	TestEqual(TEXT("every shot was filed"), Late.Shots.Num(), LFStartingRounds);
	TestEqual(TEXT("only the one kill is forgotten"), Late.Population(), LFTuning::StartingPopulation - 1);

	// One round can put out the lamp and trip the winch.
	FLFNightRecord Both = Rig::NightInFight();
	FLFShotRecord BothShot;
	BothShot.Chamber = Both.FireRound();
	BothShot.bPutOutLamp = true;
	BothShot.bTrippedWinch = true;
	Both.RecordShot(BothShot);
	TestTrue(TEXT("one round can put the lamp out"), Both.bLampOut);
	TestTrue(TEXT("and trip the winch"), Both.bWinchTripped);
	TestEqual(TEXT("a warning round leaves four men Standing"), Both.MenStanding(), LFManCount);

	// A kill or disarm with no man named changes nobody.
	Rig::Shoot(Both, ELFShotEnd::Killed, -1);
	Rig::Shoot(Both, ELFShotEnd::Disarmed, LFManCount);
	TestEqual(TEXT("a shot that names no man leaves four men Standing"), Both.MenStanding(), LFManCount);
	TestEqual(TEXT("a shot that names no man is still filed"), Both.Shots.Num(), 3);

	return true;
}

// --- BackDown, hits and held breaths --------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFNightRecordBackDownTest, "LowFerry.Rules.Record.BackDown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFNightRecordBackDownTest::RunTest(const FString& Parameters)
{
	namespace Rig = LFNightRecordTestPrivate;

	FLFNightRecord Rec = Rig::NightInFight();

	TestTrue(TEXT("a Standing man backs down"), Rec.BackDown(ELFMan::Marrow));
	TestTrue(TEXT("BackDown sets his fate to BackedDown"), Rec.Fate[LFIndex(ELFMan::Marrow)] == ELFManFate::BackedDown);
	TestFalse(TEXT("a man cannot back down twice"), Rec.BackDown(ELFMan::Marrow));
	TestFalse(TEXT("a man who backed down is not dead"), Rec.IsDead(ELFMan::Marrow));
	TestFalse(TEXT("a man who backed down is not forgotten"), Rec.IsForgotten(ELFMan::Marrow));
	TestFalse(TEXT("a man who backed down is not here until the fight is over"), Rec.IsHere(ELFMan::Marrow));
	TestEqual(TEXT("backing down forgets nobody"), Rec.Population(), LFTuning::StartingPopulation);
	TestEqual(TEXT("backing down costs no round"), Rec.LiveRounds(), LFStartingRounds);
	TestEqual(TEXT("three men Standing after one backs down"), Rec.MenStanding(), 3);

	Rig::Kill(Rec, ELFMan::Teague);
	TestFalse(TEXT("a dead man cannot back down"), Rec.BackDown(ELFMan::Teague));
	TestTrue(TEXT("a refused BackDown leaves a dead man Dead"), Rec.Fate[LFIndex(ELFMan::Teague)] == ELFManFate::Dead);

	Rig::Disarm(Rec, ELFMan::Pike);
	TestFalse(TEXT("a disarmed man cannot back down"), Rec.BackDown(ELFMan::Pike));
	TestTrue(TEXT("a refused BackDown leaves a disarmed man Disarmed"), Rec.Fate[LFIndex(ELFMan::Pike)] == ELFManFate::Disarmed);

	// Hits and held breaths are plain counts. What a third hit means is the fight's business.
	TestEqual(TEXT("the first hit returns 1"), Rec.TakeHit(), 1);
	TestEqual(TEXT("the second hit returns 2"), Rec.TakeHit(), 2);
	TestEqual(TEXT("the third hit returns 3"), Rec.TakeHit(), 3);
	TestEqual(TEXT("HitsTaken holds the count"), Rec.HitsTaken, 3);
	TestEqual(TEXT("taking hits forgets nobody"), Rec.Population(), LFTuning::StartingPopulation - 1);

	Rec.NoteHeldBreath(false);
	TestEqual(TEXT("a held breath is counted"), Rec.BreathsHeld, 1);
	TestEqual(TEXT("a held breath with no kill line is not counted as one with"), Rec.BreathsHeldWithKillLine, 0);
	Rec.NoteHeldBreath(true);
	TestEqual(TEXT("a second held breath is counted"), Rec.BreathsHeld, 2);
	TestEqual(TEXT("a held breath with a kill line is counted as one with"), Rec.BreathsHeldWithKillLine, 1);
	TestEqual(TEXT("holding a breath costs no round"), Rec.LiveRounds(), LFStartingRounds - 2);

	return true;
}

// --- RestartFight --------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFNightRecordRestartFightTest, "LowFerry.Rules.Record.RestartFight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFNightRecordRestartFightTest::RunTest(const FString& Parameters)
{
	namespace Rig = LFNightRecordTestPrivate;

	FLFNightRecord Rec;
	Rec.StartNight(2);
	Rec.LearnSecret(ELFMan::Teague);
	Rec.TakeJob();
	Rec.LearnSecret(ELFMan::Reese);
	Rec.BeginFight();
	TestEqual(TEXT("the first try is FightAttempts 1"), Rec.FightAttempts, 1);

	// A try that goes badly, with everything a restart must undo.
	Rig::Kill(Rec, ELFMan::Teague);
	Rig::Disarm(Rec, ELFMan::Pike);
	Rec.BackDown(ELFMan::Reese);
	FLFShotRecord Warning;
	Warning.Chamber = Rec.FireRound();
	Warning.bPutOutLamp = true;
	Warning.bTrippedWinch = true;
	Rec.RecordShot(Warning);
	Rec.TakeHit();
	Rec.TakeHit();
	Rec.NoteHeldBreath(true);
	Rec.NoteHeldBreath(false);
	Rec.NoteHeldBreath(false);

	TestEqual(TEXT("before the restart two rounds are live"), Rec.LiveRounds(), 2);
	TestEqual(TEXT("before the restart one man is Standing"), Rec.MenStanding(), 1);
	TestTrue(TEXT("before the restart the lamp is out and the winch tripped"), Rec.bLampOut && Rec.bWinchTripped);

	TestTrue(TEXT("RestartFight works in the Fight phase"), Rec.RestartFight());

	TestEqual(TEXT("a restart restores five live rounds"), Rec.LiveRounds(), LFStartingRounds);
	TestEqual(TEXT("a restart leaves no rounds fired"), Rec.RoundsFired(), 0);
	for (int32 Index = 0; Index < LFStartingRounds; ++Index)
	{
		TestTrue(FString::Printf(TEXT("chamber %d is Live after a restart"), Index), Rec.Chambers[Index] == ELFChamber::Live);
	}
	TestTrue(TEXT("the sixth chamber is still Empty after a restart"), Rec.Chambers[Rig::SixthChamber] == ELFChamber::Empty);
	for (int32 Index = 0; Index < LFChamberCount; ++Index)
	{
		TestEqual(FString::Printf(TEXT("chamber %d has no name on a casing after a restart"), Index), Rec.CasingMan[Index], -1);
	}
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		TestTrue(FString::Printf(TEXT("man %d is Standing after a restart"), Index), Rec.Fate[Index] == ELFManFate::Standing);
	}
	TestEqual(TEXT("four men are Standing after a restart"), Rec.MenStanding(), LFManCount);
	TestEqual(TEXT("nobody is dead after a restart"), Rec.MenDead(), 0);
	TestEqual(TEXT("the population is back to the start after a restart"), Rec.Population(), LFTuning::StartingPopulation);
	TestFalse(TEXT("the lamp is lit after a restart"), Rec.bLampOut);
	TestFalse(TEXT("the winch is untripped after a restart"), Rec.bWinchTripped);
	TestEqual(TEXT("no shots are filed after a restart"), Rec.Shots.Num(), 0);
	TestEqual(TEXT("hits are 0 after a restart"), Rec.HitsTaken, 0);

	TestTrue(TEXT("a restart keeps Teague's secret"), Rec.bSecretKnown[LFIndex(ELFMan::Teague)]);
	TestTrue(TEXT("a restart keeps Reese's secret"), Rec.bSecretKnown[LFIndex(ELFMan::Reese)]);
	TestFalse(TEXT("a restart does not teach Pike's secret"), Rec.bSecretKnown[LFIndex(ELFMan::Pike)]);
	TestFalse(TEXT("a restart does not teach Marrow's secret"), Rec.bSecretKnown[LFIndex(ELFMan::Marrow)]);
	TestEqual(TEXT("a restart keeps the held-breath count"), Rec.BreathsHeld, 3);
	TestEqual(TEXT("a restart keeps the held-breath-with-kill-line count"), Rec.BreathsHeldWithKillLine, 1);
	TestEqual(TEXT("a restart keeps the night number"), Rec.Night, 2);
	TestTrue(TEXT("a restart stays in the Fight phase"), Rec.Phase == ELFPhase::Fight);
	TestTrue(TEXT("a restart leaves the phone Silent"), Rec.Phone == ELFPhoneState::Silent);
	TestEqual(TEXT("a restart adds one to FightAttempts"), Rec.FightAttempts, 2);

	TestEqual(TEXT("after a restart the first round comes from chamber 0 again"), Rec.FireRound(), 0);
	TestTrue(TEXT("a second restart works"), Rec.RestartFight());
	TestEqual(TEXT("a second restart adds one more to FightAttempts"), Rec.FightAttempts, 3);
	TestEqual(TEXT("a second restart restores five live rounds"), Rec.LiveRounds(), LFStartingRounds);

	return true;
}

// --- EndFightIfOver ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFNightRecordEndFightTest, "LowFerry.Rules.Record.EndFightIfOver",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFNightRecordEndFightTest::RunTest(const FString& Parameters)
{
	namespace Rig = LFNightRecordTestPrivate;

	FLFNightRecord Rec = Rig::NightInFight();

	TestFalse(TEXT("with four men Standing the fight does not end"), Rec.EndFightIfOver());
	TestFalse(TEXT("with four men Standing the fight is not over"), Rec.FightOver());

	Rig::Kill(Rec, ELFMan::Teague);
	Rig::Disarm(Rec, ELFMan::Pike);
	Rec.BackDown(ELFMan::Marrow);

	TestEqual(TEXT("one man is still Standing"), Rec.MenStanding(), 1);
	TestFalse(TEXT("with one man Standing the fight is not over"), Rec.FightOver());
	TestFalse(TEXT("with one man Standing the fight does not end"), Rec.EndFightIfOver());
	TestTrue(TEXT("the phase stays Fight while a man is Standing"), Rec.Phase == ELFPhase::Fight);
	TestTrue(TEXT("the phone stays Silent while a man is Standing"), Rec.Phone == ELFPhoneState::Silent);
	TestFalse(TEXT("the doors stay shut while a man is Standing"), Rec.DoorsOpen());
	TestFalse(TEXT("nothing can be traded while a man is Standing"), Rec.CanTrade());
	TestFalse(TEXT("a man who backed down is not here while the fight goes on"), Rec.IsHere(ELFMan::Marrow));

	Rec.BackDown(ELFMan::Reese);

	TestEqual(TEXT("nobody is Standing"), Rec.MenStanding(), 0);
	TestTrue(TEXT("with nobody Standing the fight is over"), Rec.FightOver());
	TestTrue(TEXT("with nobody Standing EndFightIfOver ends the fight"), Rec.EndFightIfOver());
	TestTrue(TEXT("ending the fight moves the night to Aftermath"), Rec.Phase == ELFPhase::Aftermath);
	TestTrue(TEXT("ending the fight starts the phone ringing"), Rec.Phone == ELFPhoneState::Ringing);
	TestTrue(TEXT("ending the fight opens the doors"), Rec.DoorsOpen());
	TestTrue(TEXT("the fight is still over in Aftermath"), Rec.FightOver());
	TestTrue(TEXT("with a live round and the fight over, a trade is possible"), Rec.CanTrade());
	TestFalse(TEXT("EndFightIfOver returns false once the fight has already ended"), Rec.EndFightIfOver());
	TestTrue(TEXT("the phone is still Ringing after a second EndFightIfOver"), Rec.Phone == ELFPhoneState::Ringing);
	TestEqual(TEXT("ending the fight leaves FightAttempts alone"), Rec.FightAttempts, 1);

	TestFalse(TEXT("the dead man is not here"), Rec.IsHere(ELFMan::Teague));
	TestTrue(TEXT("the disarmed man is here"), Rec.IsHere(ELFMan::Pike));
	TestTrue(TEXT("a man who backed down is here"), Rec.IsHere(ELFMan::Marrow));
	TestTrue(TEXT("the other man who backed down is here"), Rec.IsHere(ELFMan::Reese));

	return true;
}

// --- TradeOptions --------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFNightRecordTradeOptionsTest, "LowFerry.Rules.Record.TradeOptions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFNightRecordTradeOptionsTest::RunTest(const FString& Parameters)
{
	namespace Rig = LFNightRecordTestPrivate;

	// Killed out of order: the options still come in ELFMan order, then the other line.
	FLFNightRecord Rec = Rig::NightInFight();
	Rig::Kill(Rec, ELFMan::Reese);
	Rig::Kill(Rec, ELFMan::Teague);
	TestEqual(TEXT("there are no trade options while the fight goes on"), Rec.TradeOptions().Num(), 0);
	Rig::TalkDownTheRest(Rec);
	{
		const TArray<ELFReturned> Expected = { ELFReturned::Teague, ELFReturned::Reese, ELFReturned::OtherLine };
		TestTrue(TEXT("options are the dead men in ELFMan order, then OtherLine"), Rec.TradeOptions() == Expected);
	}

	// The options do not wait for the phone, and are the same once it is picked up.
	Rec.PickUpPhone();
	{
		const TArray<ELFReturned> Expected = { ELFReturned::Teague, ELFReturned::Reese, ELFReturned::OtherLine };
		TestTrue(TEXT("the options are the same in the call"), Rec.TradeOptions() == Expected);
	}

	// Nobody dead: only the other line.
	FLFNightRecord Quiet = Rig::NightInFight();
	Rig::TalkDownTheRest(Quiet);
	{
		const TArray<ELFReturned> Expected = { ELFReturned::OtherLine };
		TestTrue(TEXT("with nobody dead the only option is OtherLine"), Quiet.TradeOptions() == Expected);
	}

	// Everybody dead, one round left.
	FLFNightRecord Grim = Rig::NightInFight();
	Rig::Kill(Grim, ELFMan::Marrow);
	Rig::Kill(Grim, ELFMan::Reese);
	Rig::Kill(Grim, ELFMan::Pike);
	Rig::Kill(Grim, ELFMan::Teague);
	Grim.EndFightIfOver();
	{
		const TArray<ELFReturned> Expected = { ELFReturned::Teague, ELFReturned::Pike, ELFReturned::Marrow, ELFReturned::Reese, ELFReturned::OtherLine };
		TestTrue(TEXT("with four dead the options are all four men in ELFMan order, then OtherLine"), Grim.TradeOptions() == Expected);
	}
	TestEqual(TEXT("with four dead one round is still live"), Grim.LiveRounds(), 1);

	// No live round: nothing to choose.
	FLFNightRecord Dry = Rig::NightInFight();
	Rig::Miss(Dry);
	Rig::Kill(Dry, ELFMan::Teague);
	Rig::Kill(Dry, ELFMan::Pike);
	Rig::Kill(Dry, ELFMan::Marrow);
	Rig::Kill(Dry, ELFMan::Reese);
	TestTrue(TEXT("the fight with no round left still ends"), Dry.EndFightIfOver());
	TestEqual(TEXT("no round is live"), Dry.LiveRounds(), 0);
	TestFalse(TEXT("with no live round nothing can be traded"), Dry.CanTrade());
	TestEqual(TEXT("with no live round there are no trade options"), Dry.TradeOptions().Num(), 0);
	TestTrue(TEXT("the phone still rings with no live round"), Dry.PickUpPhone());
	TestFalse(TEXT("with no live round a dead man cannot be bought back"), Dry.Trade(ELFReturned::Teague));
	TestFalse(TEXT("with no live round the other line cannot be taken"), Dry.Trade(ELFReturned::OtherLine));
	TestTrue(TEXT("a refused trade leaves the call open"), Dry.Phone == ELFPhoneState::InCall);
	TestEqual(TEXT("with no live round all four stay forgotten"), Dry.Population(), LFTuning::StartingPopulation - LFManCount);

	return true;
}

// --- Trade: a man --------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFNightRecordTradeManTest, "LowFerry.Rules.Record.TradeForAMan",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFNightRecordTradeManTest::RunTest(const FString& Parameters)
{
	namespace Rig = LFNightRecordTestPrivate;

	const int32 Teague = LFIndex(ELFMan::Teague);

	FLFNightRecord Rec = Rig::NightInFight();
	const int32 Killing = Rig::Kill(Rec, ELFMan::Teague);
	Rig::Disarm(Rec, ELFMan::Pike);
	Rig::TalkDownTheRest(Rec);

	TestEqual(TEXT("the killing round came from chamber 0"), Killing, 0);
	TestEqual(TEXT("three rounds are live before the trade"), Rec.LiveRounds(), 3);
	TestEqual(TEXT("one man forgotten before the trade"), Rec.Population(), LFTuning::StartingPopulation - 1);
	TestTrue(TEXT("Teague is forgotten before the trade"), Rec.IsForgotten(ELFMan::Teague));

	TestTrue(TEXT("the phone is picked up"), Rec.PickUpPhone());

	// Refused: anything at all before she has made the offer.
	const FLFNightRecord BeforeTheOffer = Rec;
	TestFalse(TEXT("a trade for a dead man is refused before the offer"), Rec.Trade(ELFReturned::Teague));
	TestTrue(TEXT("a trade refused before the offer changes nothing"), Rig::SameFacts(BeforeTheOffer, Rec));
	Rec.bOfferMade = true;

	// Refused: men who are not dead, and no choice at all.
	const FLFNightRecord OnThePhone = Rec;
	TestFalse(TEXT("a trade for a man who was disarmed is refused"), Rec.Trade(ELFReturned::Pike));
	TestFalse(TEXT("a trade for a man who backed down is refused"), Rec.Trade(ELFReturned::Marrow));
	TestFalse(TEXT("a trade for Nobody is refused"), Rec.Trade(ELFReturned::Nobody));
	TestTrue(TEXT("a refused trade changes nothing"), Rig::SameFacts(OnThePhone, Rec));

	// The trade.
	TestTrue(TEXT("a trade for a dead man is allowed"), Rec.Trade(ELFReturned::Teague));

	TestEqual(TEXT("the trade spends one live round"), Rec.LiveRounds(), 2);
	TestEqual(TEXT("exactly one more chamber is Empty: the sixth and the traded one"), Rig::CountChambers(Rec, ELFChamber::Empty), 2);
	TestEqual(TEXT("the spent casings stay in the gun"), Rig::CountChambers(Rec, ELFChamber::Spent), 2);
	TestTrue(TEXT("the lowest live chamber, chamber 2, is the one that becomes Empty"), Rec.Chambers[2] == ELFChamber::Empty);
	TestEqual(TEXT("the traded chamber has no casing name"), Rec.CasingMan[2], -1);
	TestTrue(TEXT("chamber 3 is still Live"), Rec.Chambers[3] == ELFChamber::Live);
	TestTrue(TEXT("chamber 4 is still Live"), Rec.Chambers[4] == ELFChamber::Live);
	TestTrue(TEXT("the sixth chamber never changes"), Rec.Chambers[Rig::SixthChamber] == ELFChamber::Empty);

	TestTrue(TEXT("the returned man's casing stays Spent"), Rec.Chambers[Killing] == ELFChamber::Spent);
	TestEqual(TEXT("the returned man's casing loses its name"), Rec.CasingMan[Killing], -1);

	TestTrue(TEXT("Returned names the man"), Rec.Returned == ELFReturned::Teague);
	TestTrue(TEXT("a returned man was still killed tonight"), Rec.IsDead(ELFMan::Teague));
	TestTrue(TEXT("his fate is still Dead"), Rec.Fate[Teague] == ELFManFate::Dead);
	TestFalse(TEXT("a returned man is not forgotten"), Rec.IsForgotten(ELFMan::Teague));
	TestTrue(TEXT("a returned man is returned"), Rec.IsReturned(ELFMan::Teague));
	TestTrue(TEXT("a returned man is here"), Rec.IsHere(ELFMan::Teague));
	TestFalse(TEXT("nobody else is returned"), Rec.IsReturned(ELFMan::Pike) || Rec.IsReturned(ELFMan::Marrow) || Rec.IsReturned(ELFMan::Reese));
	TestFalse(TEXT("the other line was not taken"), Rec.OtherLineTaken());
	TestEqual(TEXT("one man was killed tonight"), Rec.MenDead(), 1);
	TestEqual(TEXT("nobody is forgotten after the trade"), Rec.MenForgotten(), 0);
	TestEqual(TEXT("the population is back up"), Rec.Population(), LFTuning::StartingPopulation);

	TestTrue(TEXT("the trade moves the night to WalkHome"), Rec.Phase == ELFPhase::WalkHome);
	TestTrue(TEXT("the trade leaves the phone Dead"), Rec.Phone == ELFPhoneState::Dead);
	TestTrue(TEXT("the call ending is Traded"), Rec.CallEnding == ELFCallEnding::Traded);
	TestTrue(TEXT("the doors stay open after the call"), Rec.DoorsOpen());

	// One trade a night.
	const FLFNightRecord Home = Rec;
	TestFalse(TEXT("nothing more can be traded"), Rec.CanTrade());
	TestEqual(TEXT("there are no trade options after a trade"), Rec.TradeOptions().Num(), 0);
	TestFalse(TEXT("a second trade for the other line is refused"), Rec.Trade(ELFReturned::OtherLine));
	TestFalse(TEXT("a second trade for the same man is refused"), Rec.Trade(ELFReturned::Teague));
	TestFalse(TEXT("the phone cannot be picked up again"), Rec.PickUpPhone());
	TestTrue(TEXT("a refused second trade changes nothing"), Rig::SameFacts(Home, Rec));

	// Two dead, one bought back: the other stays forgotten and keeps his casing.
	FLFNightRecord Two = Rig::NightInFight();
	const int32 TeagueCasing = Rig::Kill(Two, ELFMan::Teague);
	const int32 PikeCasing = Rig::Kill(Two, ELFMan::Pike);
	Rig::TalkDownTheRest(Two);
	Two.PickUpPhone();
	Two.bOfferMade = true;
	TestTrue(TEXT("with two dead, a trade for the second is allowed"), Two.Trade(ELFReturned::Pike));
	TestTrue(TEXT("with two dead, the one bought back is returned"), Two.IsReturned(ELFMan::Pike));
	TestTrue(TEXT("with two dead, the other stays forgotten"), Two.IsForgotten(ELFMan::Teague));
	TestFalse(TEXT("with two dead, the forgotten one is not here"), Two.IsHere(ELFMan::Teague));
	TestEqual(TEXT("with two dead, the forgotten man's casing keeps his name"), Two.CasingMan[TeagueCasing], Teague);
	TestEqual(TEXT("with two dead, the returned man's casing loses its name"), Two.CasingMan[PikeCasing], -1);
	TestTrue(TEXT("with two dead, both casings stay Spent"), Two.Chambers[TeagueCasing] == ELFChamber::Spent && Two.Chambers[PikeCasing] == ELFChamber::Spent);
	TestEqual(TEXT("with two dead and one bought back, the population is one short"), Two.Population(), LFTuning::StartingPopulation - 1);

	return true;
}

// --- Trade: the other line -----------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFNightRecordTradeOtherLineTest, "LowFerry.Rules.Record.TradeForTheOtherLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFNightRecordTradeOtherLineTest::RunTest(const FString& Parameters)
{
	namespace Rig = LFNightRecordTestPrivate;

	// Nobody dead: the other line can still be taken.
	FLFNightRecord Quiet = Rig::NightInFight();
	Rig::TalkDownTheRest(Quiet);
	Quiet.PickUpPhone();
	Quiet.bOfferMade = true;
	TestTrue(TEXT("the other line can be taken with nobody dead"), Quiet.Trade(ELFReturned::OtherLine));
	TestEqual(TEXT("the other line with nobody dead gives one more than the starting population"), Quiet.Population(), LFTuning::StartingPopulation + 1);
	TestTrue(TEXT("the other line is taken"), Quiet.OtherLineTaken());
	TestTrue(TEXT("Returned is OtherLine"), Quiet.Returned == ELFReturned::OtherLine);
	TestEqual(TEXT("the other line spends one live round"), Quiet.LiveRounds(), LFStartingRounds - 1);
	TestTrue(TEXT("chamber 0, the lowest live one, becomes Empty"), Quiet.Chambers[0] == ELFChamber::Empty);
	TestEqual(TEXT("no round was fired, so no chamber is Spent"), Rig::CountChambers(Quiet, ELFChamber::Spent), 0);
	TestTrue(TEXT("the sixth chamber never changes"), Quiet.Chambers[Rig::SixthChamber] == ELFChamber::Empty);
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		TestFalse(FString::Printf(TEXT("man %d is not returned by the other line"), Index), Quiet.IsReturned(LFManAt(Index)));
		TestTrue(FString::Printf(TEXT("man %d backed down and is here"), Index), Quiet.IsHere(LFManAt(Index)));
	}
	TestTrue(TEXT("the other line moves the night to WalkHome"), Quiet.Phase == ELFPhase::WalkHome);
	TestTrue(TEXT("the other line leaves the phone Dead"), Quiet.Phone == ELFPhoneState::Dead);
	TestTrue(TEXT("the call ending is Traded"), Quiet.CallEnding == ELFCallEnding::Traded);
	TestFalse(TEXT("a second trade is refused"), Quiet.Trade(ELFReturned::OtherLine));

	// Two dead: the other line brings back neither of them.
	FLFNightRecord Two = Rig::NightInFight();
	const int32 PikeCasing = Rig::Kill(Two, ELFMan::Pike);
	const int32 ReeseCasing = Rig::Kill(Two, ELFMan::Reese);
	Rig::TalkDownTheRest(Two);
	Two.PickUpPhone();
	Two.bOfferMade = true;
	TestTrue(TEXT("the other line can be taken with two dead"), Two.Trade(ELFReturned::OtherLine));
	TestEqual(TEXT("the other line with two dead gives one less than the starting population"), Two.Population(), LFTuning::StartingPopulation - 2 + 1);
	TestEqual(TEXT("with two dead and the other line, two are still forgotten"), Two.MenForgotten(), 2);
	TestTrue(TEXT("Pike is still forgotten"), Two.IsForgotten(ELFMan::Pike));
	TestTrue(TEXT("Reese is still forgotten"), Two.IsForgotten(ELFMan::Reese));
	TestEqual(TEXT("Pike's casing keeps his name"), Two.CasingMan[PikeCasing], LFIndex(ELFMan::Pike));
	TestEqual(TEXT("Reese's casing keeps his name"), Two.CasingMan[ReeseCasing], LFIndex(ELFMan::Reese));
	TestEqual(TEXT("two rounds are left after two kills and the trade"), Two.LiveRounds(), 2);

	return true;
}

// --- The population formula ----------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFNightRecordPopulationTest, "LowFerry.Rules.Record.PopulationFormula",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFNightRecordPopulationTest::RunTest(const FString& Parameters)
{
	namespace Rig = LFNightRecordTestPrivate;

	const int32 Lowest = LFTuning::StartingPopulation - LFManCount;
	const int32 Highest = LFTuning::StartingPopulation + 1;

	int32 Endings = 0;
	int32 Choices = 0;

	// Each of the four men ends the fight one of three ways: 3 x 3 x 3 x 3 = 81 endings.
	for (int32 Code = 0; Code < 81; ++Code)
	{
		ELFManFate Wanted[LFManCount];
		int32 Dead = 0;
		int32 Digits = Code;
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			Wanted[Index] = Rig::EndingFate(Digits % 3);
			Digits /= 3;
			if (Wanted[Index] == ELFManFate::Dead)
			{
				++Dead;
			}
		}
		const FString Ending = FString::Printf(TEXT("ending %d (%d dead)"), Code, Dead);

		const FLFNightRecord AfterFight = Rig::FightEndedAs(Wanted, false);
		TestTrue(Ending + TEXT(": the fight ended"), AfterFight.Phase == ELFPhase::Aftermath);
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			TestTrue(Ending + FString::Printf(TEXT(": man %d ended as planned"), Index), AfterFight.Fate[Index] == Wanted[Index]);
		}
		TestEqual(Ending + TEXT(": men dead"), AfterFight.MenDead(), Dead);
		++Endings;

		// The phone never answered: the town stays as the fight left it.
		TestEqual(Ending + TEXT(": population with the phone never answered"), AfterFight.Population(), LFTuning::StartingPopulation - Dead);
		TestTrue(Ending + TEXT(": population with the phone never answered is between 5 and 10"),
			AfterFight.Population() >= Lowest && AfterFight.Population() <= Highest);

		// Every legal trade, and then keeping the rounds (Nobody).
		const TArray<ELFReturned> Offered = AfterFight.TradeOptions();
		TestEqual(Ending + TEXT(": every dead man and the other line are on offer"), Offered.Num(), Dead + 1);
		TArray<ELFReturned> Picks = Offered;
		Picks.Add(ELFReturned::Nobody);

		for (const ELFReturned Pick : Picks)
		{
			const FString Case = Ending + FString::Printf(TEXT(", choice %d"), static_cast<int32>(Pick));

			FLFNightRecord Rec = AfterFight;
			TestTrue(Case + TEXT(": the phone is picked up"), Rec.PickUpPhone());
			Rec.bOfferMade = true;
			const bool bChose = (Pick == ELFReturned::Nobody) ? Rec.KeepRounds() : Rec.Trade(Pick);
			TestTrue(Case + TEXT(": the choice is allowed"), bChose);

			const bool bOtherLine = Pick == ELFReturned::OtherLine;
			const int32 Forgotten = Dead - (LFReturnedIsMan(Pick) ? 1 : 0);
			const int32 Expected = LFTuning::StartingPopulation - Forgotten + (bOtherLine ? 1 : 0);

			TestEqual(Case + TEXT(": men forgotten"), Rec.MenForgotten(), Forgotten);
			TestTrue(Case + TEXT(": the other line is taken only when chosen"), Rec.OtherLineTaken() == bOtherLine);
			TestEqual(Case + TEXT(": population is 9 - forgotten + (other line ? 1 : 0)"), Rec.Population(), Expected);
			TestTrue(Case + TEXT(": population is between 5 and 10"), Rec.Population() >= Lowest && Rec.Population() <= Highest);
			TestTrue(Case + TEXT(": the night is in WalkHome"), Rec.Phase == ELFPhase::WalkHome);
			++Choices;
		}

		// The same ending with the gun emptied on the way: nothing is left to trade.
		FLFNightRecord Dry = Rig::FightEndedAs(Wanted, true);
		TestEqual(Ending + TEXT(": no live round after emptying the gun"), Dry.LiveRounds(), 0);
		TestEqual(Ending + TEXT(": no trade options with no live round"), Dry.TradeOptions().Num(), 0);
		TestTrue(Ending + TEXT(": the phone is picked up with no live round"), Dry.PickUpPhone());
		TestFalse(Ending + TEXT(": the other line is refused with no live round"), Dry.Trade(ELFReturned::OtherLine));
		TestTrue(Ending + TEXT(": the call ends with no rounds"), Dry.EndCallNoRounds());
		TestEqual(Ending + TEXT(": population with no rounds to trade"), Dry.Population(), LFTuning::StartingPopulation - Dead);
		TestTrue(Ending + TEXT(": population with no rounds to trade is between 5 and 10"),
			Dry.Population() >= Lowest && Dry.Population() <= Highest);
	}

	// 81 endings. Each offers its dead men, the other line and keeping the rounds:
	// 81 x 2, plus one for each of the 4 x 27 times a man is dead across the endings.
	TestEqual(TEXT("all 81 endings were played"), Endings, 81);
	TestEqual(TEXT("every legal choice for every ending was played"), Choices, 81 * 2 + 4 * 27);
	TestEqual(TEXT("the lowest possible population is 5"), Lowest, 5);
	TestEqual(TEXT("the highest possible population is 10"), Highest, 10);

	return true;
}

// --- The phone -----------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFNightRecordPhoneTest, "LowFerry.Rules.Record.Phone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFNightRecordPhoneTest::RunTest(const FString& Parameters)
{
	namespace Rig = LFNightRecordTestPrivate;

	FLFNightRecord Rec = Rig::NightInFight();
	Rig::Kill(Rec, ELFMan::Teague);
	Rig::TalkDownTheRest(Rec);
	TestTrue(TEXT("the phone rings once the fight is over"), Rec.Phone == ELFPhoneState::Ringing);
	TestTrue(TEXT("the call ending is NeverAnswered until the phone is picked up"), Rec.CallEnding == ELFCallEnding::NeverAnswered);

	// Pick up.
	TestTrue(TEXT("PickUpPhone works while the phone rings in Aftermath"), Rec.PickUpPhone());
	TestTrue(TEXT("picking up puts the phone InCall"), Rec.Phone == ELFPhoneState::InCall);
	TestTrue(TEXT("picking up moves the night to Call"), Rec.Phase == ELFPhase::Call);

	// What the call has filed so far must survive the receiver going down.
	Rec.bOfferMade = true;
	FLFCallLine Line;
	Line.Speaker = ELFCallSpeaker::Operator;
	Line.Text = TEXT("Low Ferry exchange.");
	Rec.Call.Add(Line);

	// Put down.
	FLFNightRecord Expected = Rec;
	Expected.Phase = ELFPhase::Aftermath;
	Expected.Phone = ELFPhoneState::Ringing;
	TestTrue(TEXT("PutDownPhone works in the call"), Rec.PutDownPhone());
	TestTrue(TEXT("putting down sets the phone Ringing"), Rec.Phone == ELFPhoneState::Ringing);
	TestTrue(TEXT("putting down returns the night to Aftermath"), Rec.Phase == ELFPhase::Aftermath);
	TestTrue(TEXT("putting down changes nothing else"), Rig::SameFacts(Expected, Rec));
	TestTrue(TEXT("a put-down phone is still NeverAnswered"), Rec.CallEnding == ELFCallEnding::NeverAnswered);
	TestTrue(TEXT("the offer made survives a put-down"), Rec.bOfferMade);
	TestEqual(TEXT("the call lines survive a put-down"), Rec.Call.Num(), 1);
	TestEqual(TEXT("putting down costs no round"), Rec.LiveRounds(), LFStartingRounds - 1);
	TestTrue(TEXT("a trade is still possible after a put-down"), Rec.CanTrade());
	TestFalse(TEXT("PutDownPhone is refused when the receiver is already down"), Rec.PutDownPhone());
	TestFalse(TEXT("a trade is refused while the receiver is down"), Rec.Trade(ELFReturned::Teague));

	// Pick up again, and this time choose.
	TestTrue(TEXT("a later PickUpPhone works"), Rec.PickUpPhone());
	TestTrue(TEXT("the second pick-up puts the phone InCall"), Rec.Phone == ELFPhoneState::InCall);
	TestTrue(TEXT("the second pick-up moves the night to Call"), Rec.Phase == ELFPhase::Call);
	TestTrue(TEXT("a trade works after picking up again"), Rec.Trade(ELFReturned::Teague));
	TestTrue(TEXT("the trade after a put-down ends the call as Traded"), Rec.CallEnding == ELFCallEnding::Traded);
	TestTrue(TEXT("the trade after a put-down leaves the phone Dead"), Rec.Phone == ELFPhoneState::Dead);
	TestFalse(TEXT("PutDownPhone is refused once the line is dead"), Rec.PutDownPhone());

	return true;
}

// --- The ways a call ends without a trade ---------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFNightRecordCallEndingsTest, "LowFerry.Rules.Record.CallEndings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFNightRecordCallEndingsTest::RunTest(const FString& Parameters)
{
	namespace Rig = LFNightRecordTestPrivate;

	// A night with one man dead, on the phone.
	FLFNightRecord OnThePhone = Rig::NightInFight();
	Rig::Kill(OnThePhone, ELFMan::Marrow);
	Rig::TalkDownTheRest(OnThePhone);
	OnThePhone.PickUpPhone();
	TestTrue(TEXT("the night is on the phone"), OnThePhone.Phone == ELFPhoneState::InCall);

	// Keep the rounds: only once they have been asked for.
	FLFNightRecord Kept = OnThePhone;
	TestFalse(TEXT("KeepRounds is refused before the offer is made"), Kept.KeepRounds());
	TestTrue(TEXT("a refused KeepRounds leaves the phone in the call"), Kept.Phone == ELFPhoneState::InCall);
	TestTrue(TEXT("a refused KeepRounds files no ending"), Kept.CallEnding == ELFCallEnding::NeverAnswered);
	Kept.bOfferMade = true;
	TestTrue(TEXT("KeepRounds works in the call once the offer is made"), Kept.KeepRounds());
	TestTrue(TEXT("KeepRounds ends the call as KeptRounds"), Kept.CallEnding == ELFCallEnding::KeptRounds);
	TestTrue(TEXT("KeepRounds leaves the phone Dead"), Kept.Phone == ELFPhoneState::Dead);
	TestTrue(TEXT("KeepRounds moves the night to WalkHome"), Kept.Phase == ELFPhase::WalkHome);
	TestTrue(TEXT("KeepRounds returns nobody"), Kept.Returned == ELFReturned::Nobody);
	TestEqual(TEXT("KeepRounds spends no round"), Kept.LiveRounds(), LFStartingRounds - 1);
	TestTrue(TEXT("KeepRounds leaves the dead man forgotten"), Kept.IsForgotten(ELFMan::Marrow));
	TestEqual(TEXT("KeepRounds leaves the town as the fight made it"), Kept.Population(), LFTuning::StartingPopulation - 1);
	TestEqual(TEXT("KeepRounds leaves the name on the casing"), Kept.CasingMan[0], LFIndex(ELFMan::Marrow));
	TestTrue(TEXT("the doors stay open after KeepRounds"), Kept.DoorsOpen());
	TestFalse(TEXT("a trade is refused after KeepRounds"), Kept.Trade(ELFReturned::Marrow));
	TestFalse(TEXT("the phone cannot be picked up after KeepRounds"), Kept.PickUpPhone());
	TestFalse(TEXT("KeepRounds is refused a second time"), Kept.KeepRounds());

	// Nothing to trade: not something that can be filed with rounds in the gun.
	FLFNightRecord StillLoaded = OnThePhone;
	TestEqual(TEXT("four rounds are live"), StillLoaded.LiveRounds(), LFStartingRounds - 1);
	TestFalse(TEXT("EndCallNoRounds is refused with live rounds"), StillLoaded.EndCallNoRounds());
	TestTrue(TEXT("a refused EndCallNoRounds changes nothing"), Rig::SameFacts(OnThePhone, StillLoaded));

	// The same night with the gun emptied on the way to the phone.
	FLFNightRecord NoRounds = Rig::NightInFight();
	Rig::Kill(NoRounds, ELFMan::Marrow);
	while (NoRounds.LiveRounds() > 0)
	{
		Rig::Miss(NoRounds);
	}
	Rig::TalkDownTheRest(NoRounds);
	TestTrue(TEXT("the phone is picked up with an empty gun"), NoRounds.PickUpPhone());
	TestTrue(TEXT("EndCallNoRounds works in the call with no live round"), NoRounds.EndCallNoRounds());
	TestTrue(TEXT("EndCallNoRounds ends the call as NoRounds"), NoRounds.CallEnding == ELFCallEnding::NoRounds);
	TestTrue(TEXT("EndCallNoRounds leaves the phone Dead"), NoRounds.Phone == ELFPhoneState::Dead);
	TestTrue(TEXT("EndCallNoRounds moves the night to WalkHome"), NoRounds.Phase == ELFPhase::WalkHome);
	TestTrue(TEXT("EndCallNoRounds returns nobody"), NoRounds.Returned == ELFReturned::Nobody);
	TestEqual(TEXT("EndCallNoRounds leaves the town as the fight made it"), NoRounds.Population(), LFTuning::StartingPopulation - 1);
	TestFalse(TEXT("a trade is refused after EndCallNoRounds"), NoRounds.Trade(ELFReturned::OtherLine));
	TestFalse(TEXT("the phone cannot be picked up after EndCallNoRounds"), NoRounds.PickUpPhone());
	TestFalse(TEXT("EndCallNoRounds is refused a second time"), NoRounds.EndCallNoRounds());

	// The record the copies were made from is untouched: still on the phone.
	TestTrue(TEXT("ending a copy's call leaves the original in the call"), OnThePhone.Phone == ELFPhoneState::InCall);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
