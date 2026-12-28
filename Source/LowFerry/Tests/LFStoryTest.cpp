#include "Misc/AutomationTest.h"

#include "CoreMinimal.h"
#include "Rules/LFNightRecord.h"
#include "Rules/LFTuning.h"
#include "Rules/LFTypes.h"
#include "Story/LFStory.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Tests for the game's writing. The one that matters most is the forgetting test: it plays every
 * way a night can end through the record's own functions and searches every line the town can
 * show for the words that would give a forgotten man away.
 */
namespace LFStoryTestPrivate
{
	bool IsWordChar(TCHAR Char)
	{
		return FChar::IsAlpha(Char) || FChar::IsDigit(Char);
	}

	/**
	 * True if Word appears in Text as a whole word, ignoring case.
	 * Anything that is not a letter or a digit ends a word, so "Teague's" contains "Teague"
	 * and "person" does not contain "son".
	 */
	bool ContainsWholeWord(const FString& Text, const FString& Word)
	{
		const int32 WordLen = Word.Len();
		if (WordLen == 0)
		{
			return false;
		}
		int32 From = 0;
		while (From + WordLen <= Text.Len())
		{
			const int32 At = Text.Find(*Word, ESearchCase::IgnoreCase, ESearchDir::FromStart, From);
			if (At == INDEX_NONE)
			{
				return false;
			}
			const int32 After = At + WordLen;
			const bool bStartsClean = At == 0 || !IsWordChar(Text[At - 1]);
			const bool bEndsClean = After >= Text.Len() || !IsWordChar(Text[After]);
			if (bStartsClean && bEndsClean)
			{
				return true;
			}
			From = At + 1;
		}
		return false;
	}

	bool ContainsDigit(const FString& Text)
	{
		for (int32 Index = 0; Index < Text.Len(); ++Index)
		{
			if (FChar::IsDigit(Text[Index]))
			{
				return true;
			}
		}
		return false;
	}

	/** All the lines of a talk or a reading as one string. */
	FString Joined(const TArray<FLFSpeech>& Lines)
	{
		FString Out;
		for (const FLFSpeech& Speech : Lines)
		{
			if (!Out.IsEmpty())
			{
				Out += TEXT(" ");
			}
			Out += Speech.Text;
		}
		return Out;
	}

	FString JoinedStrings(const TArray<FString>& Lines)
	{
		FString Out;
		for (const FString& Line : Lines)
		{
			if (!Out.IsEmpty())
			{
				Out += TEXT("\n");
			}
			Out += Line;
		}
		return Out;
	}

	bool HasLineStarting(const TArray<FString>& Lines, const TCHAR* Wanted)
	{
		for (const FString& Line : Lines)
		{
			if (Line.StartsWith(Wanted, ESearchCase::CaseSensitive))
			{
				return true;
			}
		}
		return false;
	}

	bool HasLine(const TArray<FString>& Lines, const TCHAR* Wanted)
	{
		for (const FString& Line : Lines)
		{
			if (Line.Equals(Wanted, ESearchCase::CaseSensitive))
			{
				return true;
			}
		}
		return false;
	}

	const TCHAR* FateWord(ELFManFate Fate)
	{
		switch (Fate)
		{
		case ELFManFate::Standing: return TEXT("standing");
		case ELFManFate::BackedDown: return TEXT("backed down");
		case ELFManFate::Disarmed: return TEXT("disarmed");
		case ELFManFate::Dead: return TEXT("dead");
		}
		return TEXT("");
	}

	/** "Teague dead, Odell Pike backed down, ..." for test messages. */
	FString DescribeFates(const ELFManFate Fates[LFManCount])
	{
		FString Out;
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			if (Index > 0)
			{
				Out += TEXT(", ");
			}
			Out += FString::Printf(TEXT("%s %s"), LFStory::ManName(LFManAt(Index)), FateWord(Fates[Index]));
		}
		return Out;
	}

	/** Takes the job, optionally learns all four secrets, and walks onto the deck. */
	bool GoToTheDeck(FLFNightRecord& Record, bool bLearnSecrets)
	{
		bool bOk = Record.TakeJob();
		if (bLearnSecrets)
		{
			for (int32 Index = 0; Index < LFManCount; ++Index)
			{
				bOk = Record.LearnSecret(LFManAt(Index)) && bOk;
			}
		}
		bOk = Record.BeginFight() && bOk;
		return bOk;
	}

	/** Fires one round and files what it did. */
	bool FireShot(FLFNightRecord& Record, ELFShotEnd End, int32 Man, ELFProp Touched, bool bPutOutLamp = false, bool bTrippedWinch = false, bool bBent = false)
	{
		const int32 Chamber = Record.FireRound();
		if (Chamber < 0)
		{
			return false;
		}
		FLFShotRecord Shot;
		Shot.Chamber = Chamber;
		Shot.End = End;
		Shot.Man = Man;
		Shot.bBent = bBent;
		Shot.bPutOutLamp = bPutOutLamp;
		Shot.bTrippedWinch = bTrippedWinch;
		if (Touched != ELFProp::None)
		{
			Shot.Touched.Add(Touched);
		}
		Record.RecordShot(Shot);
		return true;
	}

	/** Ends one man's fight the given way, through the record's own functions. */
	bool ApplyFate(FLFNightRecord& Record, ELFMan Man, ELFManFate Fate)
	{
		switch (Fate)
		{
		case ELFManFate::BackedDown:
			return Record.BackDown(Man);
		case ELFManFate::Disarmed:
			return FireShot(Record, ELFShotEnd::Disarmed, LFIndex(Man), ELFProp::None);
		case ELFManFate::Dead:
			return FireShot(Record, ELFShotEnd::Killed, LFIndex(Man), ELFProp::None);
		case ELFManFate::Standing:
			break;
		}
		return false;
	}

	/** A whole fight from a fresh record: the job, the secrets, the deck, each man's ending, and the end of the fight. */
	bool FightTo(FLFNightRecord& Record, const ELFManFate Fates[LFManCount], bool bLearnSecrets = true)
	{
		bool bOk = GoToTheDeck(Record, bLearnSecrets);
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			bOk = ApplyFate(Record, LFManAt(Index), Fates[Index]) && bOk;
		}
		bOk = Record.EndFightIfOver() && bOk;
		return bOk;
	}

	/** The same, with every man ending the same way. */
	bool FightToAll(FLFNightRecord& Record, ELFManFate Fate, bool bLearnSecrets = true)
	{
		const ELFManFate Fates[LFManCount] = { Fate, Fate, Fate, Fate };
		return FightTo(Record, Fates, bLearnSecrets);
	}

	/** Everyone backs down except one man, who ends the given way. */
	bool FightToOne(FLFNightRecord& Record, ELFMan Man, ELFManFate Fate)
	{
		ELFManFate Fates[LFManCount] = { ELFManFate::BackedDown, ELFManFate::BackedDown, ELFManFate::BackedDown, ELFManFate::BackedDown };
		Fates[LFIndex(Man)] = Fate;
		return FightTo(Record, Fates);
	}

	/**
	 * The night in the owner's sample call: three rounds. One broke the lamp, one hit the
	 * wheelhouse, one curved and killed Teague. The three hired men were talked down. Two rounds left.
	 */
	bool SampleCallNight(FLFNightRecord& Record)
	{
		bool bOk = GoToTheDeck(Record, true);
		bOk = FireShot(Record, ELFShotEnd::Nothing, -1, ELFProp::Lamp, true) && bOk;
		bOk = FireShot(Record, ELFShotEnd::Nothing, -1, ELFProp::Wheelhouse) && bOk;
		bOk = Record.BackDown(ELFMan::Pike) && bOk;
		bOk = Record.BackDown(ELFMan::Marrow) && bOk;
		bOk = Record.BackDown(ELFMan::Reese) && bOk;
		bOk = FireShot(Record, ELFShotEnd::Killed, LFIndex(ELFMan::Teague), ELFProp::None, false, false, true) && bOk;
		bOk = Record.EndFightIfOver() && bOk;
		return bOk;
	}

	/**
	 * Picks the phone up and marks the offer as made, which is what the call does before a
	 * trade or "keep your rounds" can be chosen.
	 */
	bool PickUpToTheOffer(FLFNightRecord& Record)
	{
		if (!Record.PickUpPhone())
		{
			return false;
		}
		Record.bOfferMade = true;
		return true;
	}

	bool HasLineContaining(const TArray<FString>& Lines, const TCHAR* Wanted)
	{
		for (const FString& Line : Lines)
		{
			if (Line.Contains(Wanted, ESearchCase::CaseSensitive))
			{
				return true;
			}
		}
		return false;
	}

	/** One line of the call said by the Operator, written or generated. */
	FLFCallLine OperatorCallLine(const FString& Text, bool bFromAI)
	{
		FLFCallLine Line;
		Line.Speaker = ELFCallSpeaker::Operator;
		Line.Text = Text;
		Line.bFromAI = bFromAI;
		return Line;
	}

	/** Searches everything the town can show for the words that would give a forgotten man away. */
	struct FLFStoryForgettingSearch
	{
		TArray<FString> Violations;
		TArray<FString> SignErrors;
		int32 StatesSearched = 0;
		int32 StatesWithSomeoneForgotten = 0;

		void Check(const FLFNightRecord& Record, const FString& Where)
		{
			++StatesSearched;

			TArray<FString> Town;
			LFStory::AllTownText(Record, Town);

			bool bAnyoneForgotten = false;
			for (int32 Index = 0; Index < LFManCount; ++Index)
			{
				const ELFMan Man = LFManAt(Index);
				if (!Record.IsForgotten(Man))
				{
					continue;
				}
				bAnyoneForgotten = true;
				const TArray<FString> Forbidden = LFStory::ForbiddenWhenForgotten(Man);
				for (const FString& Word : Forbidden)
				{
					for (const FString& Line : Town)
					{
						if (ContainsWholeWord(Line, Word))
						{
							Violations.AddUnique(FString::Printf(TEXT("with %s forgotten the town still says \"%s\": %s"), LFStory::ManName(Man), *Word, *Line));
						}
					}
				}
			}
			if (bAnyoneForgotten)
			{
				++StatesWithSomeoneForgotten;

				// Pointing at the gap without a forbidden word is still remarking on it.
				const TCHAR* const Pointers[] = { TEXT("that name"), TEXT("only ever been me") };
				for (const TCHAR* Pointer : Pointers)
				{
					for (const FString& Line : Town)
					{
						if (Line.Contains(Pointer, ESearchCase::IgnoreCase))
						{
							Violations.AddUnique(FString::Printf(TEXT("%s: the town points at the gap with \"%s\": %s"), *Where, Pointer, *Line));
						}
					}
				}
			}

			const FString Sign = LFStory::WorldText(ELFReadable::PopulationSign, Record);
			const FString Wanted = FString::Printf(TEXT("POP. %d"), Record.Population());
			if (!Sign.Contains(*Wanted, ESearchCase::CaseSensitive) || !Sign.EndsWith(*Wanted, ESearchCase::CaseSensitive))
			{
				SignErrors.AddUnique(FString::Printf(TEXT("%s: the sign should read \"%s\" but reads \"%s\""), *Where, *Wanted, *Sign));
			}
		}
	};

	/** Every written line the Operator can say for this record. */
	void WrittenOperatorLines(const FLFNightRecord& Record, TArray<FString>& Out)
	{
		Out.Reset();
		Out.Add(LFStory::OperatorOpening());
		for (int32 Variant = 0; Variant <= 5; ++Variant)
		{
			Out.Add(LFStory::OperatorAsk(Record, Variant));
			Out.Add(LFStory::OperatorChallenge(Record, Variant));
		}
		Out.Add(LFStory::OperatorOffer(Record));
		Out.Add(LFStory::OperatorNoRounds(Record));
		Out.Add(LFStory::OperatorStillHere());
		Out.Add(LFStory::OperatorStillHereNoPrice());
		Out.Add(LFStory::OperatorTakeYourTime());
		for (int32 Who = 0; Who <= static_cast<int32>(ELFReturned::OtherLine); ++Who)
		{
			Out.Add(LFStory::OperatorLast(static_cast<ELFReturned>(Who)));
		}
	}

	const TCHAR* CountWord(int32 Count)
	{
		switch (Count)
		{
		case 1: return TEXT("one");
		case 2: return TEXT("two");
		case 3: return TEXT("three");
		case 4: return TEXT("four");
		case 5: return TEXT("five");
		default: return TEXT("");
		}
	}
}

// --- The forgetting ----------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFStoryForgettingTest, "LowFerry.Story.Forgetting",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFStoryForgettingTest::RunTest(const FString& Parameters)
{
	namespace T = LFStoryTestPrivate;

	const ELFManFate Endings[3] = { ELFManFate::BackedDown, ELFManFate::Disarmed, ELFManFate::Dead };

	T::FLFStoryForgettingSearch Search;
	int32 FightEndings = 0;
	int32 CallEndings = 0;

	for (int32 Code = 0; Code < 81; ++Code)
	{
		ELFManFate Fates[LFManCount];
		int32 Rest = Code;
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			Fates[Index] = Endings[Rest % 3];
			Rest /= 3;
		}
		const FString Night = T::DescribeFates(Fates);

		// Pass 0 leaves rounds in the gun, so there is a trade to make.
		// Pass 1 spends every round on the wheelhouse first, so there is not.
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			const bool bSpendEveryRound = Pass == 1;
			bool bBuilt = true;

			FLFNightRecord Fought;
			bBuilt = T::GoToTheDeck(Fought, true) && bBuilt;
			Search.Check(Fought, Night + TEXT(" (on the deck)"));

			for (int32 Index = 0; Index < LFManCount; ++Index)
			{
				if (bSpendEveryRound && Index == LFManCount - 1)
				{
					const int32 Needed = (Fates[Index] == ELFManFate::BackedDown) ? 0 : 1;
					for (int32 Guard = 0; Guard < LFChamberCount && Fought.LiveRounds() > Needed; ++Guard)
					{
						bBuilt = T::FireShot(Fought, ELFShotEnd::Nothing, -1, ELFProp::Wheelhouse) && bBuilt;
					}
				}
				bBuilt = T::ApplyFate(Fought, LFManAt(Index), Fates[Index]) && bBuilt;
				// A man is forgotten from the moment he drops, not from the end of the fight.
				Search.Check(Fought, Night + TEXT(" (mid-fight)"));
			}
			bBuilt = Fought.EndFightIfOver() && bBuilt;

			for (int32 Index = 0; Index < LFManCount; ++Index)
			{
				bBuilt = (Fought.Fate[Index] == Fates[Index]) && bBuilt;
			}
			TestTrue(FString::Printf(TEXT("the night \"%s\" can be played through the record's own functions"), *Night), bBuilt);
			TestTrue(FString::Printf(TEXT("the fight is over for \"%s\""), *Night), Fought.Phase == ELFPhase::Aftermath);

			// The phone is never answered.
			Search.Check(Fought, Night + TEXT(", never answered"));
			++CallEndings;

			if (bSpendEveryRound)
			{
				TestEqual(FString::Printf(TEXT("no round is left for \"%s\" with every round spent"), *Night), Fought.LiveRounds(), 0);
				TestEqual(FString::Printf(TEXT("nothing is on offer for \"%s\" with every round spent"), *Night), Fought.TradeOptions().Num(), 0);

				// Nothing to put in the slot.
				FLFNightRecord Empty = Fought;
				TestTrue(TEXT("the phone can be picked up with no rounds"), Empty.PickUpPhone());
				TestTrue(TEXT("the call ends with nothing to trade"), Empty.EndCallNoRounds());
				Search.Check(Empty, Night + TEXT(", no rounds to trade"));
				++CallEndings;
				continue;
			}

			// The rounds are kept.
			{
				FLFNightRecord Kept = Fought;
				TestTrue(TEXT("the phone can be picked up"), T::PickUpToTheOffer(Kept));
				Search.Check(Kept, Night + TEXT(", on the phone"));
				TestTrue(TEXT("the rounds can be kept"), Kept.KeepRounds());
				Search.Check(Kept, Night + TEXT(", rounds kept"));
				++CallEndings;
			}

			// Each name on offer is bought.
			const TArray<ELFReturned> Options = Fought.TradeOptions();
			TestEqual(FString::Printf(TEXT("\"%s\" offers each dead man and the other line"), *Night), Options.Num(), Fought.MenDead() + 1);
			for (const ELFReturned Who : Options)
			{
				FLFNightRecord Traded = Fought;
				TestTrue(TEXT("the phone can be picked up"), T::PickUpToTheOffer(Traded));
				TestTrue(FString::Printf(TEXT("\"%s\": a cartridge buys %s"), *Night, *LFStory::TradeOptionLabel(Who)), Traded.Trade(Who));
				Search.Check(Traded, Night + TEXT(", traded for ") + LFStory::TradeOptionLabel(Who));
				++CallEndings;

				if (LFReturnedIsMan(Who))
				{
					const ELFMan Back = LFReturnedMan(Who);
					TestFalse(FString::Printf(TEXT("\"%s\": %s is not forgotten once returned"), *Night, LFStory::ManName(Back)), Traded.IsForgotten(Back));
					TestTrue(FString::Printf(TEXT("\"%s\": %s has a line once returned"), *Night, LFStory::ManName(Back)), LFStory::TalkToMan(Back, Traded).Num() > 0);
				}
			}
		}
		++FightEndings;
	}

	TestEqual(TEXT("all 81 ways the fight can end were played"), FightEndings, 81);
	TestTrue(TEXT("every fight ending was followed through every ending of the call"), CallEndings > 81 * 4);
	TestTrue(TEXT("the search looked at states with somebody forgotten"), Search.StatesWithSomeoneForgotten > 81);

	TestEqual(TEXT("no line in town names or points at a forgotten man"), Search.Violations.Num(), 0);
	for (int32 Index = 0; Index < Search.Violations.Num() && Index < 40; ++Index)
	{
		AddError(Search.Violations[Index]);
	}

	TestEqual(TEXT("the sign always reads POP. followed by the record's population"), Search.SignErrors.Num(), 0);
	for (int32 Index = 0; Index < Search.SignErrors.Num() && Index < 10; ++Index)
	{
		AddError(Search.SignErrors[Index]);
	}

	// The search itself can tell the difference: before the fight the same words are there to find.
	{
		FLFNightRecord Before;
		TArray<FString> Town;
		LFStory::AllTownText(Before, Town);
		const FString All = T::JoinedStrings(Town);
		TestTrue(TEXT("before the fight the town says \"Teague\""), T::ContainsWholeWord(All, TEXT("Teague")));
		TestTrue(TEXT("before the fight the town says \"brother\""), T::ContainsWholeWord(All, TEXT("brother")));
		TestTrue(TEXT("before the fight the town says \"Pa\""), T::ContainsWholeWord(All, TEXT("pa")));
		TestTrue(TEXT("before the fight the town says \"Odell\""), T::ContainsWholeWord(All, TEXT("Odell")));
		TestTrue(TEXT("before the fight the town says \"son\""), T::ContainsWholeWord(All, TEXT("son")));
		TestTrue(TEXT("before the fight the town says \"Wick\""), T::ContainsWholeWord(All, TEXT("Wick")));
		TestTrue(TEXT("before the fight the town says \"Marrow\""), T::ContainsWholeWord(All, TEXT("Marrow")));
		TestTrue(TEXT("before the fight the town says \"Jubal\""), T::ContainsWholeWord(All, TEXT("Jubal")));
		TestTrue(TEXT("before the fight the town says \"Reese\""), T::ContainsWholeWord(All, TEXT("Reese")));
		TestFalse(TEXT("\"person\" does not count as \"son\""), T::ContainsWholeWord(TEXT("A person of interest."), TEXT("son")));
		TestTrue(TEXT("\"Teague's\" counts as \"Teague\""), T::ContainsWholeWord(TEXT("That is TEAGUE'S coat."), TEXT("Teague")));
	}

	// The search reads the prompts, the fight's own lines and every fixed screen line, not only speech.
	{
		FLFNightRecord Gone;
		TestTrue(TEXT("a night with only Odell Pike dead can be played"), T::FightToOne(Gone, ELFMan::Pike, ELFManFate::Dead));
		TArray<FString> Town;
		LFStory::AllTownText(Gone, Town);
		for (int32 LineIndex = 0; LineIndex < LFScreenLineCount; ++LineIndex)
		{
			const FString Fixed = LFStory::ScreenLine(static_cast<ELFScreenLine>(LineIndex));
			TestTrue(FString::Printf(TEXT("the search reads the screen line \"%s\""), *Fixed), T::HasLine(Town, *Fixed));
		}
		TestTrue(TEXT("the search reads a townsperson's prompt"), T::HasLine(Town, TEXT("Talk to Hester Pike")));
		TestTrue(TEXT("the search reads a living man's prompt"), T::HasLine(Town, TEXT("Talk to Wick Marrow")));
		TestTrue(TEXT("the search reads the line for a man backing down"), T::HasLine(Town, TEXT("Wick Marrow drops his gun and walks.")));
		TestTrue(TEXT("the search reads the line for a man disarmed"), T::HasLine(Town, TEXT("The gun is out of Wick's hand.")));
		TestTrue(TEXT("the search reads the line for a secret learned"), T::HasLine(Town, TEXT("You know something about Wick now.")));
		TestTrue(TEXT("the search reads the well"), T::HasLineContaining(Town, TEXT("The town well.")));
		TestTrue(TEXT("the search reads the ticket hut"), T::HasLineContaining(Town, TEXT("ticket hut")));
		TestFalse(TEXT("the search leaves the machines out: they are not in town"), T::HasLineContaining(Town, TEXT("The machine is")));
	}

	return true;
}

// --- Captain Bray ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFStoryBrayTest, "LowFerry.Story.Bray",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFStoryBrayTest::RunTest(const FString& Parameters)
{
	namespace T = LFStoryTestPrivate;

	// Arrive: she gives the job, plainly.
	FLFNightRecord Record;
	{
		const FLFTalk Job = LFStory::Talk(ELFTownsperson::Bray, Record);
		const FString Said = T::Joined(Job.Lines);
		TestTrue(TEXT("on arrival Bray has something to say"), Job.Lines.Num() > 0);
		TestTrue(TEXT("on arrival Bray gives the job"), Job.bGivesJob);
		TestFalse(TEXT("on arrival Bray does not ask if you are ready"), Job.bOffersReady);
		TestFalse(TEXT("Bray never gives a secret"), Job.bGivesSecret);
		TestTrue(TEXT("giving the job, Bray names Teague"), T::ContainsWholeWord(Said, TEXT("Teague")));
		TestTrue(TEXT("giving the job, Bray calls him her brother"), T::ContainsWholeWord(Said, TEXT("brother")));
		TestTrue(TEXT("giving the job, Bray calls Nat his boy"), T::ContainsWholeWord(Said, TEXT("boy")) && T::ContainsWholeWord(Said, TEXT("Nat")));
		TestTrue(TEXT("the job is the well"), T::ContainsWholeWord(Said, TEXT("well")));
		TestTrue(TEXT("he comes at dark"), T::ContainsWholeWord(Said, TEXT("dark")));
		TestTrue(TEXT("he comes with three hired men"), Said.Contains(TEXT("three hired men"), ESearchCase::CaseSensitive));
		TestTrue(TEXT("Bray sent for Haldane by wire"), Said.Contains(TEXT("the gun I wired for"), ESearchCase::CaseSensitive));
		TestTrue(TEXT("Ines agrees he was wired for"), T::Joined(LFStory::Talk(ELFTownsperson::Ines, Record).Lines).Contains(TEXT("wired for"), ESearchCase::CaseSensitive));
		for (const FLFSpeech& Speech : Job.Lines)
		{
			TestEqualSensitive(TEXT("Bray's lines are spoken by Captain Bray"), Speech.Speaker, FString(TEXT("Captain Bray")));
		}
	}

	// AskAround: she asks if you are ready.
	TestTrue(TEXT("the job can be taken"), Record.TakeJob());
	{
		const FLFTalk Ready = LFStory::Talk(ELFTownsperson::Bray, Record);
		const FString Said = T::Joined(Ready.Lines);
		TestTrue(TEXT("with the job taken Bray has something to say"), Ready.Lines.Num() > 0);
		TestTrue(TEXT("with the job taken Bray asks if you are ready"), Ready.bOffersReady);
		TestFalse(TEXT("with the job taken Bray does not give it again"), Ready.bGivesJob);
		TestFalse(TEXT("Bray never gives a secret"), Ready.bGivesSecret);
		TestTrue(TEXT("before the fight Bray still names Teague"), T::ContainsWholeWord(Said, TEXT("Teague")));
		TestTrue(TEXT("before the fight Bray still calls him her brother"), T::ContainsWholeWord(Said, TEXT("brother")));
	}

	// The fight: nobody can be reached.
	TestTrue(TEXT("the fight can begin"), Record.BeginFight());
	for (int32 Index = 0; Index < LFTownspersonCount; ++Index)
	{
		const FLFTalk Silent = LFStory::Talk(static_cast<ELFTownsperson>(Index), Record);
		TestEqual(TEXT("nobody in town says anything during the fight"), Silent.Lines.Num(), 0);
		TestFalse(TEXT("nothing is offered during the fight"), Silent.bGivesJob || Silent.bOffersReady || Silent.bGivesSecret);
	}

	// After the fight: neither the job nor "ready?", whatever became of Teague.
	FString SaidWhenHere;
	FString SaidWhenForgotten;
	FString SaidWhenAllForgotten;
	FString SaidWhenReturned;
	{
		FLFNightRecord Here;
		TestTrue(TEXT("a night with everyone talked down can be played"), T::FightToAll(Here, ELFManFate::BackedDown));
		const FLFTalk After = LFStory::Talk(ELFTownsperson::Bray, Here);
		SaidWhenHere = T::Joined(After.Lines);
		TestTrue(TEXT("after the fight Bray has something to say"), After.Lines.Num() > 0);
		TestFalse(TEXT("after the fight Bray gives no job"), After.bGivesJob);
		TestFalse(TEXT("after the fight Bray does not ask if you are ready"), After.bOffersReady);
		TestFalse(TEXT("after the fight Bray gives no secret"), After.bGivesSecret);
		TestTrue(TEXT("with Teague alive Bray still has a brother"), T::ContainsWholeWord(SaidWhenHere, TEXT("brother")));
		TestTrue(TEXT("with Teague alive Bray says he is behind her bar, where he stands"), SaidWhenHere.Contains(TEXT("behind my bar"), ESearchCase::CaseSensitive));
	}
	{
		FLFNightRecord Gone;
		TestTrue(TEXT("a night with only Teague dead can be played"), T::FightToOne(Gone, ELFMan::Teague, ELFManFate::Dead));
		const FLFTalk After = LFStory::Talk(ELFTownsperson::Bray, Gone);
		SaidWhenForgotten = T::Joined(After.Lines);
		TestTrue(TEXT("with Teague forgotten Bray has something to say"), After.Lines.Num() > 0);
		TestFalse(TEXT("with Teague forgotten Bray gives no job"), After.bGivesJob);
		TestFalse(TEXT("with Teague forgotten Bray does not ask if you are ready"), After.bOffersReady);
		TestFalse(TEXT("with Teague forgotten Bray never had a brother"), T::ContainsWholeWord(SaidWhenForgotten, TEXT("brother")));
		TestTrue(TEXT("with Teague forgotten Nat is still at the bar"), T::ContainsWholeWord(SaidWhenForgotten, TEXT("Nat")));
		TestFalse(TEXT("with Teague forgotten Bray does not remark on being alone"), SaidWhenForgotten.Contains(TEXT("only ever"), ESearchCase::IgnoreCase));
		TestFalse(TEXT("with Teague forgotten Bray still knows who came up her gangway"), SaidWhenForgotten.Contains(TEXT("Whoever"), ESearchCase::IgnoreCase));

		const FString NatSays = T::Joined(LFStory::Talk(ELFTownsperson::Nat, Gone).Lines);
		TestTrue(TEXT("with Teague forgotten Nat is waiting to be collected"), NatSays.Contains(TEXT("waiting to be collected"), ESearchCase::CaseSensitive));

		TestTrue(TEXT("the phone can be picked up"), T::PickUpToTheOffer(Gone));
		TestTrue(TEXT("Teague can be bought back"), Gone.Trade(ELFReturned::Teague));
		SaidWhenReturned = T::Joined(LFStory::Talk(ELFTownsperson::Bray, Gone).Lines);
		TestTrue(TEXT("with Teague returned Bray has a brother again"), T::ContainsWholeWord(SaidWhenReturned, TEXT("brother")));
		TestTrue(TEXT("with Teague returned Bray says he is behind the bar, where he stands"), SaidWhenReturned.Contains(TEXT("behind the bar"), ESearchCase::CaseSensitive));
	}
	{
		FLFNightRecord AllGone;
		TestTrue(TEXT("a night with all four dead can be played"), T::FightToAll(AllGone, ELFManFate::Dead));
		const FLFTalk After = LFStory::Talk(ELFTownsperson::Bray, AllGone);
		SaidWhenAllForgotten = T::Joined(After.Lines);
		TestTrue(TEXT("with all four forgotten Bray has something to say"), After.Lines.Num() > 0);
		TestFalse(TEXT("with all four forgotten Bray gives no job"), After.bGivesJob);
		TestFalse(TEXT("with all four forgotten Bray does not ask if you are ready"), After.bOffersReady);
	}
	TestFalse(TEXT("Bray's line differs between Teague here and Teague forgotten"), SaidWhenHere.Equals(SaidWhenForgotten, ESearchCase::CaseSensitive));
	TestFalse(TEXT("Bray's line differs between Teague here and Teague returned"), SaidWhenHere.Equals(SaidWhenReturned, ESearchCase::CaseSensitive));
	TestFalse(TEXT("Bray's line differs between Teague forgotten and Teague returned"), SaidWhenForgotten.Equals(SaidWhenReturned, ESearchCase::CaseSensitive));
	TestFalse(TEXT("Bray has her own line when all four are forgotten"), SaidWhenForgotten.Equals(SaidWhenAllForgotten, ESearchCase::CaseSensitive));

	return true;
}

// --- The four secrets --------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFStorySecretsTest, "LowFerry.Story.Secrets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFStorySecretsTest::RunTest(const FString& Parameters)
{
	namespace T = LFStoryTestPrivate;

	TestTrue(TEXT("Nat holds Teague's secret"), LFStory::SecretHolder(ELFMan::Teague) == ELFTownsperson::Nat);
	TestTrue(TEXT("Hester holds Odell's secret"), LFStory::SecretHolder(ELFMan::Pike) == ELFTownsperson::Hester);
	TestTrue(TEXT("Ines holds Wick's secret"), LFStory::SecretHolder(ELFMan::Marrow) == ELFTownsperson::Ines);
	TestTrue(TEXT("Tobiah holds Jubal's secret"), LFStory::SecretHolder(ELFMan::Reese) == ELFTownsperson::Tobiah);

	// What each telling has to carry, from the spec's secrets table.
	const TCHAR* const MustSay[LFManCount][2] =
	{
		{ TEXT("well"), TEXT("school") },
		{ TEXT("rail"), TEXT("pay") },
		{ TEXT("brother's"), TEXT("never fired") },
		{ TEXT("water"), TEXT("at night") }
	};

	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		const ELFMan Man = LFManAt(Index);
		const ELFTownsperson Holder = LFStory::SecretHolder(Man);
		const TCHAR* HolderName = LFStory::TownspersonName(Holder);

		// On arrival, before the job: the holder already tells it.
		{
			FLFNightRecord Arriving;
			const FLFTalk Early = LFStory::Talk(Holder, Arriving);
			TestTrue(FString::Printf(TEXT("%s tells the secret even before the job is taken"), HolderName), Early.bGivesSecret);
			TestTrue(FString::Printf(TEXT("%s tells the right man's secret before the job is taken"), HolderName), Early.Secret == Man);
			TestFalse(FString::Printf(TEXT("%s does not give the job"), HolderName), Early.bGivesJob || Early.bOffersReady);
		}

		FLFNightRecord Record;
		TestTrue(TEXT("the job can be taken"), Record.TakeJob());

		const FLFTalk First = LFStory::Talk(Holder, Record);
		const FString FirstSaid = T::Joined(First.Lines);
		TestTrue(FString::Printf(TEXT("%s has something to say"), HolderName), First.Lines.Num() > 0);
		TestTrue(FString::Printf(TEXT("%s gives a secret the first time"), HolderName), First.bGivesSecret);
		TestTrue(FString::Printf(TEXT("%s gives the secret of %s"), HolderName, LFStory::ManName(Man)), First.Secret == Man);
		TestFalse(FString::Printf(TEXT("%s gives no job"), HolderName), First.bGivesJob);
		TestFalse(FString::Printf(TEXT("%s does not ask if you are ready"), HolderName), First.bOffersReady);
		TestTrue(FString::Printf(TEXT("%s's telling says \"%s\""), HolderName, MustSay[Index][0]), FirstSaid.Contains(MustSay[Index][0], ESearchCase::IgnoreCase));
		TestTrue(FString::Printf(TEXT("%s's telling says \"%s\""), HolderName, MustSay[Index][1]), FirstSaid.Contains(MustSay[Index][1], ESearchCase::IgnoreCase));
		for (const FLFSpeech& Speech : First.Lines)
		{
			TestEqualSensitive(TEXT("a secret is told under the holder's own name"), Speech.Speaker, FString(HolderName));
		}

		// Nobody else gives it, and nobody gives anyone else's.
		for (int32 Other = 0; Other < LFTownspersonCount; ++Other)
		{
			const ELFTownsperson Who = static_cast<ELFTownsperson>(Other);
			if (Who == Holder)
			{
				continue;
			}
			const FLFTalk Else = LFStory::Talk(Who, Record);
			TestFalse(FString::Printf(TEXT("%s does not give the secret of %s"), LFStory::TownspersonName(Who), LFStory::ManName(Man)), Else.bGivesSecret && Else.Secret == Man);
		}

		TestTrue(FString::Printf(TEXT("the secret of %s can be learned"), LFStory::ManName(Man)), Record.LearnSecret(Man));

		const FLFTalk Second = LFStory::Talk(Holder, Record);
		const FString SecondSaid = T::Joined(Second.Lines);
		TestTrue(FString::Printf(TEXT("%s still has something to say once the secret is known"), HolderName), Second.Lines.Num() > 0);
		TestFalse(FString::Printf(TEXT("%s gives the secret only once"), HolderName), Second.bGivesSecret);
		TestFalse(FString::Printf(TEXT("%s says something shorter the second time"), HolderName), SecondSaid.Len() >= FirstSaid.Len());
	}

	// In their own voices.
	{
		FLFNightRecord Record;
		TestTrue(TEXT("the job can be taken"), Record.TakeJob());
		const FString NatSays = T::Joined(LFStory::Talk(ELFTownsperson::Nat, Record).Lines);
		const FString HesterSays = T::Joined(LFStory::Talk(ELFTownsperson::Hester, Record).Lines);
		const FString InesSays = T::Joined(LFStory::Talk(ELFTownsperson::Ines, Record).Lines);
		const FString TobiahSays = T::Joined(LFStory::Talk(ELFTownsperson::Tobiah, Record).Lines);
		TestTrue(TEXT("Nat calls Teague Pa"), T::ContainsWholeWord(NatSays, TEXT("Pa")));
		TestTrue(TEXT("Hester calls Odell her son"), T::ContainsWholeWord(HesterSays, TEXT("son")) && T::ContainsWholeWord(HesterSays, TEXT("Odell")));
		TestTrue(TEXT("Hester believes he lays rail"), HesterSays.Contains(TEXT("laying rail"), ESearchCase::CaseSensitive));
		TestTrue(TEXT("Ines names Wick Marrow"), InesSays.Contains(TEXT("Wick Marrow"), ESearchCase::CaseSensitive));
		TestTrue(TEXT("Tobiah names Jubal Reese"), TobiahSays.Contains(TEXT("Jubal Reese"), ESearchCase::CaseSensitive));
	}

	return true;
}

// --- The four men in town ----------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFStoryTalkToManTest, "LowFerry.Story.TalkToMan",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFStoryTalkToManTest::RunTest(const FString& Parameters)
{
	namespace T = LFStoryTestPrivate;

	const TCHAR* const NamesOfTheFour[] =
	{
		TEXT("Teague"), TEXT("Odell"), TEXT("Pike"), TEXT("Wick"), TEXT("Marrow"), TEXT("Jubal"), TEXT("Reese")
	};
	const TCHAR* const WordsOfDying[] =
	{
		TEXT("dead"), TEXT("died"), TEXT("die"), TEXT("dying"), TEXT("killed"), TEXT("death"), TEXT("gone"), TEXT("grave")
	};

	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		const ELFMan Man = LFManAt(Index);
		const TCHAR* Name = LFStory::ManName(Man);

		// Before the fight he is not in town.
		{
			FLFNightRecord Before;
			TestEqual(FString::Printf(TEXT("%s has nothing to say before the fight"), Name), LFStory::TalkToMan(Man, Before).Num(), 0);
			TestTrue(TEXT("the job can be taken"), Before.TakeJob());
			TestEqual(FString::Printf(TEXT("%s has nothing to say while you ask around"), Name), LFStory::TalkToMan(Man, Before).Num(), 0);
		}

		// Backed down.
		FString SaidBackedDown;
		{
			FLFNightRecord Record;
			TestTrue(TEXT("a night with everyone talked down can be played"), T::FightToAll(Record, ELFManFate::BackedDown));
			const TArray<FLFSpeech> Lines = LFStory::TalkToMan(Man, Record);
			SaidBackedDown = T::Joined(Lines);
			TestTrue(FString::Printf(TEXT("%s has a line after backing down"), Name), Lines.Num() > 0 && !SaidBackedDown.IsEmpty());
			for (const FLFSpeech& Speech : Lines)
			{
				TestEqualSensitive(TEXT("a man speaks under his own name"), Speech.Speaker, FString(Name));
			}
		}

		// Disarmed.
		FString SaidDisarmed;
		{
			FLFNightRecord Record;
			TestTrue(TEXT("a night with one man disarmed can be played"), T::FightToOne(Record, Man, ELFManFate::Disarmed));
			const TArray<FLFSpeech> Lines = LFStory::TalkToMan(Man, Record);
			SaidDisarmed = T::Joined(Lines);
			TestTrue(FString::Printf(TEXT("%s has a line after being disarmed"), Name), Lines.Num() > 0 && !SaidDisarmed.IsEmpty());
		}

		// Dead: nothing, until the call brings him back.
		FString SaidReturned;
		{
			FLFNightRecord Record;
			TestTrue(TEXT("a night with one man dead can be played"), T::FightToOne(Record, Man, ELFManFate::Dead));
			TestTrue(FString::Printf(TEXT("%s is forgotten once dead"), Name), Record.IsForgotten(Man));
			TestEqual(FString::Printf(TEXT("%s has nothing to say while forgotten"), Name), LFStory::TalkToMan(Man, Record).Num(), 0);

			TestTrue(TEXT("the phone can be picked up"), T::PickUpToTheOffer(Record));
			TestEqual(FString::Printf(TEXT("%s has nothing to say while the call is going on"), Name), LFStory::TalkToMan(Man, Record).Num(), 0);
			TestTrue(FString::Printf(TEXT("%s can be bought back"), Name), Record.Trade(LFReturnedFor(Man)));

			const TArray<FLFSpeech> Lines = LFStory::TalkToMan(Man, Record);
			SaidReturned = T::Joined(Lines);
			TestTrue(FString::Printf(TEXT("%s has a line once returned"), Name), Lines.Num() > 0 && !SaidReturned.IsEmpty());
			for (const FLFSpeech& Speech : Lines)
			{
				TestEqualSensitive(TEXT("a returned man speaks under his own name"), Speech.Speaker, FString(Name));
			}
		}

		TestFalse(FString::Printf(TEXT("%s says something different once returned"), Name), SaidReturned.Equals(SaidBackedDown, ESearchCase::CaseSensitive));
		TestFalse(FString::Printf(TEXT("%s's returned line differs from his disarmed line"), Name), SaidReturned.Equals(SaidDisarmed, ESearchCase::CaseSensitive));
		TestTrue(FString::Printf(TEXT("%s, returned, remembers the deck"), Name), SaidReturned.Contains(TEXT("remember the deck"), ESearchCase::IgnoreCase));
		TestTrue(FString::Printf(TEXT("%s, returned, remembers your face"), Name), SaidReturned.Contains(TEXT("your face"), ESearchCase::IgnoreCase));
		for (const TCHAR* Word : WordsOfDying)
		{
			TestFalse(FString::Printf(TEXT("%s, returned, never says \"%s\""), Name, Word), T::ContainsWholeWord(SaidReturned, Word));
		}

		// No man's line mentions another of the four.
		const FString OwnFirst = LFStory::ManFirstName(Man);
		for (const TCHAR* Other : NamesOfTheFour)
		{
			const bool bOwnName = FString(Name).Contains(Other, ESearchCase::IgnoreCase) || OwnFirst.Equals(Other, ESearchCase::IgnoreCase);
			if (bOwnName)
			{
				continue;
			}
			TestFalse(FString::Printf(TEXT("%s does not mention %s after backing down"), Name, Other), T::ContainsWholeWord(SaidBackedDown, Other));
			TestFalse(FString::Printf(TEXT("%s does not mention %s after being disarmed"), Name, Other), T::ContainsWholeWord(SaidDisarmed, Other));
			TestFalse(FString::Printf(TEXT("%s does not mention %s once returned"), Name, Other), T::ContainsWholeWord(SaidReturned, Other));
		}
	}

	return true;
}

// --- What Haldane calls out --------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFStoryCallOutTest, "LowFerry.Story.CallOut",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFStoryCallOutTest::RunTest(const FString& Parameters)
{
	TestEqualSensitive(TEXT("the call for Teague is the spec's line"), FString(LFStory::CallOut(ELFMan::Teague)), FString(TEXT("Nat told me what the well is for.")));
	TestEqualSensitive(TEXT("the call for Odell Pike is the spec's line"), FString(LFStory::CallOut(ELFMan::Pike)), FString(TEXT("Your mother thinks you lay rail, Odell.")));
	TestEqualSensitive(TEXT("the call for Wick Marrow is the spec's line"), FString(LFStory::CallOut(ELFMan::Marrow)), FString(TEXT("That's your brother's gun, Wick. You've never fired it.")));
	TestEqualSensitive(TEXT("the call for Jubal Reese is the spec's line"), FString(LFStory::CallOut(ELFMan::Reese)), FString(TEXT("I know who carries the water at night, Jubal.")));
	return true;
}

// --- Names, labels and the gun -----------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFStoryNamesTest, "LowFerry.Story.Names",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFStoryNamesTest::RunTest(const FString& Parameters)
{
	namespace T = LFStoryTestPrivate;

	TestEqualSensitive(TEXT("Teague's name"), FString(LFStory::ManName(ELFMan::Teague)), FString(TEXT("Teague")));
	TestEqualSensitive(TEXT("Odell Pike's name"), FString(LFStory::ManName(ELFMan::Pike)), FString(TEXT("Odell Pike")));
	TestEqualSensitive(TEXT("Wick Marrow's name"), FString(LFStory::ManName(ELFMan::Marrow)), FString(TEXT("Wick Marrow")));
	TestEqualSensitive(TEXT("Jubal Reese's name"), FString(LFStory::ManName(ELFMan::Reese)), FString(TEXT("Jubal Reese")));

	TestEqualSensitive(TEXT("Teague's first name"), FString(LFStory::ManFirstName(ELFMan::Teague)), FString(TEXT("Teague")));
	TestEqualSensitive(TEXT("Odell's first name"), FString(LFStory::ManFirstName(ELFMan::Pike)), FString(TEXT("Odell")));
	TestEqualSensitive(TEXT("Wick's first name"), FString(LFStory::ManFirstName(ELFMan::Marrow)), FString(TEXT("Wick")));
	TestEqualSensitive(TEXT("Jubal's first name"), FString(LFStory::ManFirstName(ELFMan::Reese)), FString(TEXT("Jubal")));

	TestEqualSensitive(TEXT("the Captain's name"), FString(LFStory::TownspersonName(ELFTownsperson::Bray)), FString(TEXT("Captain Bray")));
	TestEqualSensitive(TEXT("Nat's name"), FString(LFStory::TownspersonName(ELFTownsperson::Nat)), FString(TEXT("Nat")));
	TestEqualSensitive(TEXT("Hester's name"), FString(LFStory::TownspersonName(ELFTownsperson::Hester)), FString(TEXT("Hester Pike")));
	TestEqualSensitive(TEXT("Ines's name"), FString(LFStory::TownspersonName(ELFTownsperson::Ines)), FString(TEXT("Ines Calder")));
	TestEqualSensitive(TEXT("Tobiah's name"), FString(LFStory::TownspersonName(ELFTownsperson::Tobiah)), FString(TEXT("Tobiah")));
	TestEqualSensitive(TEXT("the player's name"), FString(LFStory::PlayerName()), FString(TEXT("Haldane")));

	TestTrue(TEXT("Teague stands with Bray"), LFStory::PersonOf(ELFMan::Teague) == ELFTownsperson::Bray);
	TestTrue(TEXT("Odell stands with Hester"), LFStory::PersonOf(ELFMan::Pike) == ELFTownsperson::Hester);
	TestTrue(TEXT("Wick stands with Ines"), LFStory::PersonOf(ELFMan::Marrow) == ELFTownsperson::Ines);
	TestTrue(TEXT("Jubal stands with Tobiah"), LFStory::PersonOf(ELFMan::Reese) == ELFTownsperson::Tobiah);

	TestTrue(TEXT("Bray's lines depend on Teague"), LFStory::ManOf(ELFTownsperson::Bray) == ELFMan::Teague);
	TestTrue(TEXT("Nat's lines depend on Teague"), LFStory::ManOf(ELFTownsperson::Nat) == ELFMan::Teague);
	TestTrue(TEXT("Hester's lines depend on Odell"), LFStory::ManOf(ELFTownsperson::Hester) == ELFMan::Pike);
	TestTrue(TEXT("Ines's lines depend on Wick"), LFStory::ManOf(ELFTownsperson::Ines) == ELFMan::Marrow);
	TestTrue(TEXT("Tobiah's lines depend on Jubal"), LFStory::ManOf(ELFTownsperson::Tobiah) == ELFMan::Reese);

	TestEqualSensitive(TEXT("Teague's machine holds his coat"), FString(LFStory::MachineItem(ELFMan::Teague)), FString(TEXT("Teague's coat")));
	TestEqualSensitive(TEXT("Odell's machine holds his cap"), FString(LFStory::MachineItem(ELFMan::Pike)), FString(TEXT("Odell's cap")));
	TestEqualSensitive(TEXT("Wick's machine holds his gun belt"), FString(LFStory::MachineItem(ELFMan::Marrow)), FString(TEXT("Wick's gun belt")));
	TestEqualSensitive(TEXT("Jubal's machine holds his bucket"), FString(LFStory::MachineItem(ELFMan::Reese)), FString(TEXT("Jubal's bucket")));

	TestEqualSensitive(TEXT("a man's trade label is his full name"), LFStory::TradeOptionLabel(ELFReturned::Marrow), FString(TEXT("Wick Marrow")));
	TestEqualSensitive(TEXT("the other line's trade label"), LFStory::TradeOptionLabel(ELFReturned::OtherLine), FString(TEXT("The other line")));
	TestEqualSensitive(TEXT("the label for keeping the rounds"), LFStory::TradeOptionLabel(ELFReturned::Nobody), FString(TEXT("Keep your rounds")));

	// The casings: a name only on the round that killed, and only until he is returned.
	{
		FLFNightRecord Record;
		for (int32 Chamber = -1; Chamber <= LFChamberCount; ++Chamber)
		{
			TestTrue(TEXT("no chamber has a name before the fight"), LFStory::CasingName(Chamber, Record).IsEmpty());
		}

		TestTrue(TEXT("the deck can be reached"), T::GoToTheDeck(Record, true));
		TestTrue(TEXT("a round can be fired into the wheelhouse"), T::FireShot(Record, ELFShotEnd::Nothing, -1, ELFProp::Wheelhouse));
		TestTrue(TEXT("a round can kill Odell Pike"), T::FireShot(Record, ELFShotEnd::Killed, LFIndex(ELFMan::Pike), ELFProp::None));
		TestTrue(TEXT("Teague can back down"), Record.BackDown(ELFMan::Teague));
		TestTrue(TEXT("Wick can back down"), Record.BackDown(ELFMan::Marrow));
		TestTrue(TEXT("Jubal can back down"), Record.BackDown(ELFMan::Reese));
		TestTrue(TEXT("the fight ends"), Record.EndFightIfOver());

		TestTrue(TEXT("a spent casing that killed nobody has no name"), LFStory::CasingName(0, Record).IsEmpty());
		TestEqualSensitive(TEXT("the casing that killed Odell carries his first name in capitals"), LFStory::CasingName(1, Record), FString(TEXT("ODELL")));
		TestTrue(TEXT("a live round has no name"), LFStory::CasingName(2, Record).IsEmpty());
		TestTrue(TEXT("the sixth chamber has no name"), LFStory::CasingName(LFChamberCount - 1, Record).IsEmpty());

		TestTrue(TEXT("the phone can be picked up"), T::PickUpToTheOffer(Record));
		TestTrue(TEXT("Odell can be bought back"), Record.Trade(ELFReturned::Pike));
		TestTrue(TEXT("a returned man's casing loses its name"), LFStory::CasingName(1, Record).IsEmpty());
	}

	return true;
}

// --- Things you can read -----------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFStoryReadablesTest, "LowFerry.Story.Readables",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFStoryReadablesTest::RunTest(const FString& Parameters)
{
	namespace T = LFStoryTestPrivate;

	const ELFReadable Everything[] =
	{
		ELFReadable::PopulationSign, ELFReadable::FamilyPhotograph, ELFReadable::Logbook, ELFReadable::PikePhotograph,
		ELFReadable::PikeLamp, ELFReadable::WireBoard, ELFReadable::WellBuckets, ELFReadable::Well, ELFReadable::LaidTable,
		ELFReadable::ClosetDoor, ELFReadable::TicketHutDoor, ELFReadable::MachineTeague, ELFReadable::MachinePike,
		ELFReadable::MachineMarrow, ELFReadable::MachineReese
	};
	const ELFReadable Machines[LFManCount] =
	{
		ELFReadable::MachineTeague, ELFReadable::MachinePike, ELFReadable::MachineMarrow, ELFReadable::MachineReese
	};

	FLFNightRecord Before;
	FLFNightRecord AllDead;
	TestTrue(TEXT("a night with all four dead can be played"), T::FightToAll(AllDead, ELFManFate::Dead));
	FLFNightRecord AllHere;
	TestTrue(TEXT("a night with everyone talked down can be played"), T::FightToAll(AllHere, ELFManFate::BackedDown));

	// Always one narration line, sometimes two.
	const FLFNightRecord* const Nights[] = { &Before, &AllDead, &AllHere };
	for (const FLFNightRecord* Night : Nights)
	{
		for (const ELFReadable What : Everything)
		{
			const TArray<FLFSpeech> Lines = LFStory::Read(What, *Night);
			TestTrue(TEXT("looking at something gives one or two lines"), Lines.Num() >= 1 && Lines.Num() <= 2);
			for (const FLFSpeech& Speech : Lines)
			{
				TestTrue(TEXT("what you see is narration, with no speaker"), Speech.Speaker.IsEmpty());
				TestFalse(TEXT("what you see is never blank"), Speech.Text.IsEmpty());
			}
			if (What != ELFReadable::PopulationSign)
			{
				TestTrue(TEXT("only the sign has text painted in the world"), LFStory::WorldText(What, *Night).IsEmpty());
			}
		}
	}

	// The sign.
	TestEqualSensitive(TEXT("the sign before the fight"), LFStory::WorldText(ELFReadable::PopulationSign, Before),
		FString::Printf(TEXT("LOW FERRY\nPOP. %d"), LFTuning::StartingPopulation));
	TestEqualSensitive(TEXT("the sign with all four forgotten"), LFStory::WorldText(ELFReadable::PopulationSign, AllDead),
		FString::Printf(TEXT("LOW FERRY\nPOP. %d"), LFTuning::StartingPopulation - LFManCount));
	TestTrue(TEXT("looking at the sign gives the same number"),
		T::Joined(LFStory::Read(ELFReadable::PopulationSign, AllDead)).Contains(FString::Printf(TEXT("POP. %d"), LFTuning::StartingPopulation - LFManCount), ESearchCase::CaseSensitive));
	{
		FLFNightRecord Home = AllHere;
		TestTrue(TEXT("the phone can be picked up"), T::PickUpToTheOffer(Home));
		TestTrue(TEXT("the other line can be taken"), Home.Trade(ELFReturned::OtherLine));
		TestEqualSensitive(TEXT("the sign reads one higher with the other line taken"), LFStory::WorldText(ELFReadable::PopulationSign, Home),
			FString::Printf(TEXT("LOW FERRY\nPOP. %d"), LFTuning::StartingPopulation + 1));

		const FString TableBefore = T::Joined(LFStory::Read(ELFReadable::LaidTable, Before));
		const FString TableKept = T::Joined(LFStory::Read(ELFReadable::LaidTable, AllHere));
		const FString TableHome = T::Joined(LFStory::Read(ELFReadable::LaidTable, Home));
		TestTrue(TEXT("supper is laid and nobody is home at first"), TableBefore.Contains(TEXT("supper"), ESearchCase::IgnoreCase) && TableBefore.Contains(TEXT("Nobody is home"), ESearchCase::CaseSensitive));
		TestTrue(TEXT("the laid table does not change unless the other line is taken"), TableBefore.Equals(TableKept, ESearchCase::CaseSensitive));
		TestTrue(TEXT("with the other line taken someone is standing in the lit window"), TableHome.Contains(TEXT("Someone is standing"), ESearchCase::CaseSensitive) && TableHome.Contains(TEXT("lit"), ESearchCase::CaseSensitive));
		TestFalse(TEXT("with the other line taken the house is not empty"), TableHome.Contains(TEXT("Nobody is home"), ESearchCase::CaseSensitive));
	}

	// Each man's thing, before and after.
	const ELFReadable Things[] =
	{
		ELFReadable::FamilyPhotograph, ELFReadable::Logbook, ELFReadable::PikePhotograph, ELFReadable::WireBoard, ELFReadable::WellBuckets
	};
	for (const ELFReadable What : Things)
	{
		const FString Was = T::Joined(LFStory::Read(What, Before));
		const FString Kept = T::Joined(LFStory::Read(What, AllHere));
		const FString Corrected = T::Joined(LFStory::Read(What, AllDead));
		TestTrue(TEXT("a man's thing is unchanged while he is remembered"), Was.Equals(Kept, ESearchCase::CaseSensitive));
		TestFalse(TEXT("a man's thing is corrected once he is forgotten"), Was.Equals(Corrected, ESearchCase::CaseSensitive));
	}
	{
		const FString PhotoBefore = T::Joined(LFStory::Read(ELFReadable::FamilyPhotograph, Before));
		const FString PhotoAfter = T::Joined(LFStory::Read(ELFReadable::FamilyPhotograph, AllDead));
		TestTrue(TEXT("the family photograph shows three people before"), T::ContainsWholeWord(PhotoBefore, TEXT("Three")));
		TestTrue(TEXT("the family photograph shows two people with Teague forgotten"), T::ContainsWholeWord(PhotoAfter, TEXT("Two")));
		TestFalse(TEXT("the corrected photograph does not count to three"), T::ContainsWholeWord(PhotoAfter, TEXT("three")));

		const FString LogBefore = T::Joined(LFStory::Read(ELFReadable::Logbook, Before));
		const FString LogAfter = T::Joined(LFStory::Read(ELFReadable::Logbook, AllDead));
		TestTrue(TEXT("the logbook names who took the well before"), T::ContainsWholeWord(LogBefore, TEXT("Teague")) && T::ContainsWholeWord(LogBefore, TEXT("well")));
		TestTrue(TEXT("the logbook has a blank line after"), T::ContainsWholeWord(LogAfter, TEXT("blank")));

		const FString PikeBefore = T::Joined(LFStory::Read(ELFReadable::PikePhotograph, Before));
		const FString PikeAfter = T::Joined(LFStory::Read(ELFReadable::PikePhotograph, AllDead));
		TestTrue(TEXT("Hester's photograph shows a young man in work clothes before"), PikeBefore.Contains(TEXT("young man in work clothes"), ESearchCase::CaseSensitive));
		TestTrue(TEXT("Hester's photograph shows her alone after"), T::ContainsWholeWord(PikeAfter, TEXT("alone")));

		const FString WireAfter = T::Joined(LFStory::Read(ELFReadable::WireBoard, AllDead));
		TestTrue(TEXT("the wire is a blank form after"), T::ContainsWholeWord(WireAfter, TEXT("blank")));

		const FString BucketsBefore = T::Joined(LFStory::Read(ELFReadable::WellBuckets, Before));
		const FString BucketsAfter = T::Joined(LFStory::Read(ELFReadable::WellBuckets, AllDead));
		TestTrue(TEXT("the buckets are wet before"), T::ContainsWholeWord(BucketsBefore, TEXT("wet")));
		TestTrue(TEXT("the buckets are dry after"), T::ContainsWholeWord(BucketsAfter, TEXT("dry")));

		const FString LampBefore = T::Joined(LFStory::Read(ELFReadable::PikeLamp, Before));
		const FString LampAfter = T::Joined(LFStory::Read(ELFReadable::PikeLamp, AllDead));
		TestTrue(TEXT("the lamp is lit before"), T::ContainsWholeWord(LampBefore, TEXT("lit")));
		TestTrue(TEXT("the lamp is still lit with Odell forgotten"), T::ContainsWholeWord(LampAfter, TEXT("lit")));
	}

	// The well and the two doors change when the fight ends, whoever lived.
	{
		const FString WellBefore = T::Joined(LFStory::Read(ELFReadable::Well, Before));
		const FString WellAfter = T::Joined(LFStory::Read(ELFReadable::Well, AllHere));
		TestTrue(TEXT("the well is chained and locked before the fight"), WellBefore.Contains(TEXT("locked"), ESearchCase::CaseSensitive));
		TestTrue(TEXT("the chain lies off the well after any fight"), WellAfter.Contains(TEXT("chain lies off"), ESearchCase::CaseSensitive));
		TestTrue(TEXT("the well reads the same after any fight"), WellAfter.Equals(T::Joined(LFStory::Read(ELFReadable::Well, AllDead)), ESearchCase::CaseSensitive));

		const TArray<FLFSpeech> ClosetBefore = LFStory::Read(ELFReadable::ClosetDoor, Before);
		const TArray<FLFSpeech> ClosetAfter = LFStory::Read(ELFReadable::ClosetDoor, AllHere);
		TestTrue(TEXT("the closet is shelves and a back wall before the fight"), T::Joined(ClosetBefore).Contains(TEXT("back wall"), ESearchCase::CaseSensitive));
		TestEqual(TEXT("the open closet is one line"), ClosetAfter.Num(), 1);
		TestFalse(TEXT("the closet has no back wall after the fight"), T::Joined(ClosetAfter).Contains(TEXT("back wall"), ESearchCase::CaseSensitive));

		const FString HutBefore = T::Joined(LFStory::Read(ELFReadable::TicketHutDoor, Before));
		const FString HutAfter = T::Joined(LFStory::Read(ELFReadable::TicketHutDoor, AllHere));
		TestTrue(TEXT("the ticket hut is chained shut before the fight"), HutBefore.Contains(TEXT("chained shut"), ESearchCase::CaseSensitive));
		TestTrue(TEXT("the ticket hut stands ajar after the fight"), HutAfter.Contains(TEXT("ajar"), ESearchCase::CaseSensitive));
		TestTrue(TEXT("dusk shows in the gap though it is night"), HutAfter.Contains(TEXT("Dusk"), ESearchCase::CaseSensitive) && HutAfter.Contains(TEXT("night"), ESearchCase::CaseSensitive));
	}

	// The machines.
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		const ELFMan Man = LFManAt(Index);
		const FString Item = LFStory::MachineItem(Man);

		const FString Alive = T::Joined(LFStory::Read(Machines[Index], AllHere));
		TestTrue(TEXT("a living man's machine is turning"), T::ContainsWholeWord(Alive, TEXT("turning")));
		TestTrue(TEXT("a living man's machine is empty"), T::ContainsWholeWord(Alive, TEXT("empty")));
		TestFalse(TEXT("a living man's machine does not hold his thing"), Alive.Contains(*Item, ESearchCase::CaseSensitive));

		const FString Dead = T::Joined(LFStory::Read(Machines[Index], AllDead));
		TestTrue(TEXT("a dead man's machine is turning"), T::ContainsWholeWord(Dead, TEXT("turning")));
		TestTrue(FString::Printf(TEXT("a dead man's machine holds %s"), *Item), Dead.Contains(*Item, ESearchCase::CaseSensitive));

		FLFNightRecord Bought = AllDead;
		TestTrue(TEXT("the phone can be picked up"), T::PickUpToTheOffer(Bought));
		TestTrue(TEXT("a dead man can be bought back"), Bought.Trade(LFReturnedFor(Man)));
		const FString Back = T::Joined(LFStory::Read(Machines[Index], Bought));
		TestTrue(TEXT("a returned man's machine has stopped"), T::ContainsWholeWord(Back, TEXT("stopped")));
		TestTrue(TEXT("a returned man's machine is empty"), T::ContainsWholeWord(Back, TEXT("empty")));
		TestFalse(TEXT("a returned man's machine is not turning"), T::ContainsWholeWord(Back, TEXT("turning")));
		TestFalse(TEXT("a returned man's machine does not hold his thing"), Back.Contains(*Item, ESearchCase::CaseSensitive));
	}

	// The screen's prompts name the keys.
	TestTrue(TEXT("the arrival line counts five rounds"), LFStory::ScreenLine(ELFScreenLine::Arrival).Contains(TEXT("Five rounds"), ESearchCase::CaseSensitive));
	TestTrue(TEXT("the arrival line has the empty chamber with no casing"), LFStory::ScreenLine(ELFScreenLine::Arrival).Contains(TEXT("no casing"), ESearchCase::CaseSensitive));
	TestTrue(TEXT("the arrival line cannot remember who it was for"), LFStory::ScreenLine(ELFScreenLine::Arrival).Contains(TEXT("can't remember who it was for"), ESearchCase::CaseSensitive));
	TestTrue(TEXT("the arrival line names E and V"), LFStory::ScreenLine(ELFScreenLine::Arrival).Contains(TEXT("E to talk or look"), ESearchCase::CaseSensitive) && LFStory::ScreenLine(ELFScreenLine::Arrival).Contains(TEXT("V to change camera"), ESearchCase::CaseSensitive));
	TestTrue(TEXT("going still is on Right Mouse or Q"), LFStory::ScreenLine(ELFScreenLine::FightHowToStill).Contains(TEXT("hold Right Mouse or Q to go still"), ESearchCase::CaseSensitive));
	TestTrue(TEXT("firing is on Left Mouse or Space"), LFStory::ScreenLine(ELFScreenLine::FightHowToFire).Contains(TEXT("Left Mouse or Space to fire"), ESearchCase::CaseSensitive));
	TestTrue(TEXT("the hint says a man has to be rattled to be called out, and what rattles him"),
		LFStory::ScreenLine(ELFScreenLine::FightHowToFire).Contains(TEXT("F to call out a rattled man: the lamp or the winch rattles them."), ESearchCase::CaseSensitive));
	TestFalse(TEXT("the hint shown while not still does not tell you to fire"), LFStory::ScreenLine(ELFScreenLine::FightHowToStill).Contains(TEXT("to fire"), ESearchCase::IgnoreCase));
	TestEqualSensitive(TEXT("a call at a man who is not rattled gets a line"), LFStory::ScreenLine(ELFScreenLine::FightCallNotRattled), FString(TEXT("He hears it and holds. He isn't rattled.")));
	TestEqualSensitive(TEXT("the reason beside the call key: not rattled"), LFStory::ScreenLine(ELFScreenLine::CallHintNotRattled), FString(TEXT("not rattled")));
	TestEqualSensitive(TEXT("the reason beside the call key: not known"), LFStory::ScreenLine(ELFScreenLine::CallHintNotKnown), FString(TEXT("you don't know him")));
	TestEqualSensitive(TEXT("the lamp going out has a line"), LFStory::ScreenLine(ELFScreenLine::LampOut), FString(TEXT("The lamp is out.")));
	TestEqualSensitive(TEXT("a dead phone has a line"), LFStory::ScreenLine(ELFScreenLine::LineDead), FString(TEXT("The line is dead.")));
	TestTrue(TEXT("walking off the edge turns you back for the lights"), LFStory::ScreenLine(ELFScreenLine::WalkedOffTheEdge).Contains(TEXT("the lights of town"), ESearchCase::CaseSensitive));
	{
		// The hit that puts you down is one more than can be survived, whatever the tuning says.
		const TCHAR* const Ordinals[] = { TEXT("first"), TEXT("second"), TEXT("third"), TEXT("fourth"), TEXT("fifth"), TEXT("sixth") };
		const int32 Fatal = LFTuning::HitsSurvived + 1;
		if (Fatal >= 1 && Fatal <= 6)
		{
			TestTrue(TEXT("the restart line counts the hit from the tuning"),
				LFStory::ScreenLine(ELFScreenLine::FightRestartHit).StartsWith(FString::Printf(TEXT("The %s one puts you down."), Ordinals[Fatal - 1]), ESearchCase::CaseSensitive));
		}
	}
	TestTrue(TEXT("bending is on Shift"), LFStory::ScreenLine(ELFScreenLine::FightHowToFire).Contains(TEXT("Hold Shift to bend"), ESearchCase::CaseSensitive));
	TestTrue(TEXT("calling out is on F"), LFStory::ScreenLine(ELFScreenLine::FightHowToFire).Contains(TEXT("F to call out"), ESearchCase::CaseSensitive));
	TestTrue(TEXT("a telephone is ringing somewhere up the street"), LFStory::ScreenLine(ELFScreenLine::PhoneRinging).Contains(TEXT("telephone is ringing somewhere up the street"), ESearchCase::CaseSensitive));
	TestEqualSensitive(TEXT("the card's first answer"), LFStory::ScreenLine(ELFScreenLine::CardStepThrough), FString(TEXT("Step through")));
	TestEqualSensitive(TEXT("the card's second answer"), LFStory::ScreenLine(ELFScreenLine::CardNotYet), FString(TEXT("Not yet")));
	for (int32 Line = 0; Line < LFScreenLineCount; ++Line)
	{
		TestFalse(TEXT("every screen line has words"), LFStory::ScreenLine(static_cast<ELFScreenLine>(Line)).IsEmpty());
	}

	return true;
}

// --- Prompts and lines that name a man -----------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFStoryNamedLinesTest, "LowFerry.Story.NamedLines",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFStoryNamedLinesTest::RunTest(const FString& Parameters)
{
	namespace T = LFStoryTestPrivate;

	TestEqualSensitive(TEXT("the prompt on the Captain"), LFStory::TalkPrompt(ELFTownsperson::Bray), FString(TEXT("Talk to Captain Bray")));
	TestEqualSensitive(TEXT("the prompt on Tobiah"), LFStory::TalkPrompt(ELFTownsperson::Tobiah), FString(TEXT("Talk to Tobiah")));

	// While the town knows him, each line names him the way the screen always has.
	{
		FLFNightRecord Record;
		TestTrue(TEXT("the deck can be reached"), T::GoToTheDeck(Record, true));
		TestEqualSensitive(TEXT("a secret learned"), LFStory::SecretLearnedLine(ELFMan::Pike, Record), FString(TEXT("You know something about Odell now.")));
		TestEqualSensitive(TEXT("a man backing down"), LFStory::ManBacksDownLine(ELFMan::Pike, Record), FString(TEXT("Odell Pike drops his gun and walks.")));
		TestEqualSensitive(TEXT("a man disarmed"), LFStory::ManDisarmedLine(ELFMan::Pike, Record), FString(TEXT("The gun is out of Odell's hand.")));
		TestEqualSensitive(TEXT("the prompt on a man"), LFStory::TalkToManPrompt(ELFMan::Reese, Record), FString(TEXT("Talk to Jubal Reese")));
		TestEqualSensitive(TEXT("Teague backing down"), LFStory::ManBacksDownLine(ELFMan::Teague, Record), FString(TEXT("Teague drops his gun and walks.")));
	}

	// While he is forgotten none of them names him, and each still has words.
	{
		FLFNightRecord AllDead;
		TestTrue(TEXT("a night with all four dead can be played"), T::FightToAll(AllDead, ELFManFate::Dead));
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			const ELFMan Man = LFManAt(Index);
			const FString Lines[4] =
			{
				LFStory::TalkToManPrompt(Man, AllDead), LFStory::SecretLearnedLine(Man, AllDead),
				LFStory::ManBacksDownLine(Man, AllDead), LFStory::ManDisarmedLine(Man, AllDead)
			};
			const TArray<FString> Forbidden = LFStory::ForbiddenWhenForgotten(Man);
			for (const FString& Line : Lines)
			{
				TestFalse(FString::Printf(TEXT("%s, forgotten, still has a line"), LFStory::ManName(Man)), Line.IsEmpty());
				for (const FString& Word : Forbidden)
				{
					TestFalse(FString::Printf(TEXT("\"%s\" does not say \"%s\" while he is forgotten"), *Line, *Word), T::ContainsWholeWord(Line, Word));
				}
			}
		}
		TestEqualSensitive(TEXT("a forgotten man's prompt is bare"), LFStory::TalkToManPrompt(ELFMan::Marrow, AllDead), FString(TEXT("Talk")));

		// Ines has nothing on file, and does not go looking for a name.
		const FString InesSays = T::Joined(LFStory::Talk(ELFTownsperson::Ines, AllDead).Lines);
		TestTrue(TEXT("with Wick forgotten Ines still has the blank form"), InesSays.Contains(TEXT("blank form"), ESearchCase::CaseSensitive));
		TestFalse(TEXT("with Wick forgotten Ines does not speak of a name"), T::ContainsWholeWord(InesSays, TEXT("name")));
		TestFalse(TEXT("with Wick forgotten Ines has not been searching her book"), T::ContainsWholeWord(InesSays, TEXT("book")) || T::ContainsWholeWord(InesSays, TEXT("record")));

		// Bought back, he has his name again.
		TestTrue(TEXT("the phone can be picked up"), T::PickUpToTheOffer(AllDead));
		TestTrue(TEXT("Wick can be bought back"), AllDead.Trade(ELFReturned::Marrow));
		TestEqualSensitive(TEXT("a returned man's prompt names him"), LFStory::TalkToManPrompt(ELFMan::Marrow, AllDead), FString(TEXT("Talk to Wick Marrow")));
	}

	// Where the men who lived are said to be is where the town stands them.
	{
		FLFNightRecord Here;
		TestTrue(TEXT("a night with everyone talked down can be played"), T::FightToAll(Here, ELFManFate::BackedDown));
		TestTrue(TEXT("Ines says Wick is at her counter"), T::Joined(LFStory::Talk(ELFTownsperson::Ines, Here).Lines).Contains(TEXT("standing at my counter"), ESearchCase::CaseSensitive));
	}

	return true;
}

// --- The Operator ------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFStoryOperatorTest, "LowFerry.Story.Operator",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFStoryOperatorTest::RunTest(const FString& Parameters)
{
	namespace T = LFStoryTestPrivate;

	// The doc's exact words.
	TestEqualSensitive(TEXT("her opening is the doc's"), LFStory::OperatorOpening(), FString(TEXT("Low Ferry exchange. You took your time.")));
	TestEqualSensitive(TEXT("her last line for Teague is the doc's"), LFStory::OperatorLast(ELFReturned::Teague), FString(TEXT("Connecting you. Walk back slowly. He's awake.")));
	TestEqualSensitive(TEXT("her last line for the other line is the doc's"), LFStory::OperatorLast(ELFReturned::OtherLine), FString(TEXT("Connecting you. They've kept your supper warm.")));
	TestEqualSensitive(TEXT("her line when the phone is picked up again"), LFStory::OperatorStillHere(), FString(TEXT("Still here. Same price.")));
	TestEqualSensitive(TEXT("her line when the phone is picked up again before any price was named"), LFStory::OperatorStillHereNoPrice(), FString(TEXT("Still here.")));
	TestEqualSensitive(TEXT("her answer to an empty line"), LFStory::OperatorTakeYourTime(), FString(TEXT("Take your time.")));
	TestTrue(TEXT("the hired men's last lines follow the pattern"),
		LFStory::OperatorLast(ELFReturned::Pike).StartsWith(TEXT("Connecting you. "), ESearchCase::CaseSensitive)
		&& LFStory::OperatorLast(ELFReturned::Marrow).StartsWith(TEXT("Connecting you. "), ESearchCase::CaseSensitive)
		&& LFStory::OperatorLast(ELFReturned::Reese).StartsWith(TEXT("Connecting you. "), ESearchCase::CaseSensitive));
	TestFalse(TEXT("keeping the rounds connects nobody"), LFStory::OperatorLast(ELFReturned::Nobody).Contains(TEXT("Connecting"), ESearchCase::IgnoreCase));
	TestTrue(TEXT("keeping the rounds has a line"), !LFStory::OperatorLast(ELFReturned::Nobody).IsEmpty());
	TestTrue(TEXT("the call opens with the payphone ringing and Haldane picking up"),
		LFStory::CallOpeningNarration(false).Contains(TEXT("payphone"), ESearchCase::CaseSensitive) && LFStory::CallOpeningNarration(false).Contains(TEXT("Haldane picks up"), ESearchCase::CaseSensitive));
	TestFalse(TEXT("picking up again reads differently"), LFStory::CallOpeningNarration(true).Equals(LFStory::CallOpeningNarration(false), ESearchCase::CaseSensitive));

	// The owner's sample call, rebuilt from the record.
	FLFNightRecord Sample;
	TestTrue(TEXT("the sample call's night can be played"), T::SampleCallNight(Sample));
	TestEqual(TEXT("the sample night leaves two rounds"), Sample.LiveRounds(), 2);
	TestEqualSensitive(TEXT("her first written ask is the doc's"), LFStory::OperatorAsk(Sample, 0),
		FString(TEXT("I connect people. Lately I mostly keep the ones nobody asks for. Who are you calling about?")));
	TestEqualSensitive(TEXT("her first written challenge for the sample night is the doc's"), LFStory::OperatorChallenge(Sample, 0),
		FString(TEXT("Three rounds tonight. One broke a lamp. One hit the wheelhouse. I have a man on my board who'd like a word about the third.")));
	TestTrue(TEXT("her second challenge knows how the bullet found him"), LFStory::OperatorChallenge(Sample, 1).Contains(TEXT("That's how your bullet found him."), ESearchCase::CaseSensitive));
	TestTrue(TEXT("her second challenge knows the boy told the caller"), LFStory::OperatorChallenge(Sample, 1).Contains(TEXT("the boy told you so"), ESearchCase::CaseSensitive));
	TestTrue(TEXT("her third challenge knows what the town did"), LFStory::OperatorChallenge(Sample, 2).Contains(TEXT("waiting to be collected"), ESearchCase::CaseSensitive));
	TestTrue(TEXT("a later ask turns back to Teague"), T::ContainsWholeWord(LFStory::OperatorAsk(Sample, 1), TEXT("Teague")));
	TestEqualSensitive(TEXT("a later ask follows whatever the caller said, not a question about the time"), LFStory::OperatorAsk(Sample, 1),
		FString(TEXT("It's late. We can talk around it, or we can talk about Teague.")));
	TestEqualSensitive(TEXT("she asks why, without the form's phrase"), LFStory::OperatorAsk(Sample, 2), FString(TEXT("You went still up there, and then you let go. Tell me why.")));
	{
		const FString Offer = LFStory::OperatorOffer(Sample);
		TestTrue(TEXT("the sample offer opens with the doc's terms"), Offer.StartsWith(TEXT("One cartridge in the slot, one name. You have two, but I only sell the one."), ESearchCase::CaseSensitive));
		TestTrue(TEXT("the sample offer names Teague"), T::ContainsWholeWord(Offer, TEXT("Teague")));
		TestTrue(TEXT("the sample offer says he will remember"), Offer.Contains(TEXT("He'll remember the deck, and he'll remember your face."), ESearchCase::CaseSensitive));
		TestTrue(TEXT("the sample offer has the other line"), Offer.Contains(TEXT("there's another line lit on my board, and it's been lit longer than his. Same gun. You walked past the house tonight."), ESearchCase::CaseSensitive));
		TestEqualSensitive(TEXT("the sample offer is three beats: the price, the name, the other line"), Offer,
			FString(TEXT("One cartridge in the slot, one name. You have two, but I only sell the one.\nYou can have Teague. He'll remember the deck, and he'll remember your face.\nOr there's another line lit on my board, and it's been lit longer than his. Same gun. You walked past the house tonight.")));
	}

	// A handful of different nights.
	FLFNightRecord Fresh;
	FLFNightRecord AllTalkedDown;
	TestTrue(TEXT("a night with everyone talked down can be played"), T::FightToAll(AllTalkedDown, ELFManFate::BackedDown));
	FLFNightRecord AllDead;
	TestTrue(TEXT("a night with all four dead and no secrets can be played"), T::FightToAll(AllDead, ELFManFate::Dead, false));
	FLFNightRecord AllDisarmed;
	TestTrue(TEXT("a night with all four disarmed can be played"), T::FightToAll(AllDisarmed, ELFManFate::Disarmed));
	FLFNightRecord Mixed;
	{
		const ELFManFate Fates[LFManCount] = { ELFManFate::BackedDown, ELFManFate::Dead, ELFManFate::Disarmed, ELFManFate::Dead };
		TestTrue(TEXT("a mixed night can be played"), T::FightTo(Mixed, Fates));
	}
	FLFNightRecord Spent;
	{
		bool bOk = T::GoToTheDeck(Spent, true);
		bOk = T::FireShot(Spent, ELFShotEnd::Nothing, -1, ELFProp::Lamp, true) && bOk;
		bOk = T::FireShot(Spent, ELFShotEnd::Nothing, -1, ELFProp::Winch, false, true) && bOk;
		bOk = Spent.BackDown(ELFMan::Pike) && bOk;
		bOk = Spent.BackDown(ELFMan::Marrow) && bOk;
		bOk = Spent.BackDown(ELFMan::Reese) && bOk;
		bOk = T::FireShot(Spent, ELFShotEnd::Nothing, -1, ELFProp::Wheelhouse) && bOk;
		bOk = T::FireShot(Spent, ELFShotEnd::Nothing, -1, ELFProp::Cover) && bOk;
		bOk = T::FireShot(Spent, ELFShotEnd::Killed, LFIndex(ELFMan::Teague), ELFProp::None) && bOk;
		bOk = Spent.EndFightIfOver() && bOk;
		TestTrue(TEXT("a night that spends every round can be played"), bOk);
		TestEqual(TEXT("the spent night leaves no rounds"), Spent.LiveRounds(), 0);
	}
	FLFNightRecord NoisyNobodyDead;
	{
		bool bOk = T::GoToTheDeck(NoisyNobodyDead, true);
		bOk = T::FireShot(NoisyNobodyDead, ELFShotEnd::Nothing, -1, ELFProp::Lamp, true) && bOk;
		bOk = T::FireShot(NoisyNobodyDead, ELFShotEnd::Nothing, -1, ELFProp::Winch, false, true) && bOk;
		bOk = T::FireShot(NoisyNobodyDead, ELFShotEnd::Disarmed, LFIndex(ELFMan::Teague), ELFProp::Bell) && bOk;
		bOk = T::FireShot(NoisyNobodyDead, ELFShotEnd::Disarmed, LFIndex(ELFMan::Pike), ELFProp::AnchorChain) && bOk;
		bOk = T::FireShot(NoisyNobodyDead, ELFShotEnd::Disarmed, LFIndex(ELFMan::Marrow), ELFProp::None) && bOk;
		bOk = NoisyNobodyDead.BackDown(ELFMan::Reese) && bOk;
		bOk = NoisyNobodyDead.EndFightIfOver() && bOk;
		TestTrue(TEXT("a night of five rounds and nobody dead can be played"), bOk);
	}

	const FLFNightRecord* const Nights[] = { &Fresh, &Sample, &AllTalkedDown, &AllDead, &AllDisarmed, &Mixed, &Spent, &NoisyNobodyDead };
	const TCHAR* const NightNames[] = { TEXT("fresh"), TEXT("sample"), TEXT("all talked down"), TEXT("all dead"), TEXT("all disarmed"), TEXT("mixed"), TEXT("every round spent"), TEXT("five rounds, nobody dead") };
	const TCHAR* const NamesOfTheFour[LFManCount][2] =
	{
		{ TEXT("Teague"), TEXT("Teague") }, { TEXT("Odell"), TEXT("Pike") }, { TEXT("Wick"), TEXT("Marrow") }, { TEXT("Jubal"), TEXT("Reese") }
	};
	const TCHAR* const NumberWords[] =
	{
		TEXT("two"), TEXT("three"), TEXT("four"), TEXT("five"), TEXT("six"), TEXT("seven"), TEXT("eight"), TEXT("nine"), TEXT("ten")
	};
	const TCHAR* const Promises[] =
	{
		TEXT("bring him back"), TEXT("bring them back"), TEXT("comes back"), TEXT("come back"), TEXT("coming back"), TEXT("is back"),
		TEXT("returned"), TEXT("for free"), TEXT("no charge"), TEXT("on the house"), TEXT("both of them"), TEXT("all of them"), TEXT("connecting you")
	};

	const int32 NightCount = static_cast<int32>(UE_ARRAY_COUNT(Nights));
	for (int32 NightIndex = 0; NightIndex < NightCount; ++NightIndex)
	{
		const FLFNightRecord& Night = *Nights[NightIndex];
		const TCHAR* NightName = NightNames[NightIndex];

		// No written line of hers has a digit in it.
		TArray<FString> Written;
		T::WrittenOperatorLines(Night, Written);
		for (const FString& Line : Written)
		{
			TestFalse(FString::Printf(TEXT("%s night: no digit in \"%s\""), NightName, *Line), T::ContainsDigit(Line));
			TestFalse(FString::Printf(TEXT("%s night: no written line of hers is empty"), NightName), Line.IsEmpty());
		}

		// Her asks and challenges would pass the check a generated line has to pass.
		for (int32 Variant = -2; Variant <= 12; ++Variant)
		{
			const FString Lines[2] = { LFStory::OperatorAsk(Night, Variant), LFStory::OperatorChallenge(Night, Variant) };
			for (const FString& Line : Lines)
			{
				TestFalse(FString::Printf(TEXT("%s night: variant %d has words"), NightName, Variant), Line.IsEmpty());
				TestFalse(FString::Printf(TEXT("%s night: no digit in \"%s\""), NightName, *Line), T::ContainsDigit(Line));
				TestTrue(FString::Printf(TEXT("%s night: \"%s\" is short enough to say"), NightName, *Line), Line.Len() <= LFTuning::OperatorLineMaxChars);
				for (int32 Index = 0; Index < LFManCount; ++Index)
				{
					if (Night.IsDead(LFManAt(Index)))
					{
						continue;
					}
					TestFalse(FString::Printf(TEXT("%s night: \"%s\" does not name a man who is not dead"), NightName, *Line),
						T::ContainsWholeWord(Line, NamesOfTheFour[Index][0]) || T::ContainsWholeWord(Line, NamesOfTheFour[Index][1]));
				}
				for (const TCHAR* Promise : Promises)
				{
					TestFalse(FString::Printf(TEXT("%s night: \"%s\" promises nothing"), NightName, *Line), Line.Contains(Promise, ESearchCase::IgnoreCase));
				}
				for (int32 Value = 2; Value <= 10; ++Value)
				{
					if (T::ContainsWholeWord(Line, NumberWords[Value - 2]))
					{
						TestTrue(FString::Printf(TEXT("%s night: \"%s\" only counts what the record counts"), NightName, *Line),
							Value == Night.RoundsFired() || Value == Night.LiveRounds() || Value == Night.MenDead());
					}
				}
			}
		}
		TestEqualSensitive(TEXT("the first written ask is always the doc's"), LFStory::OperatorAsk(Night, 0),
			FString(TEXT("I connect people. Lately I mostly keep the ones nobody asks for. Who are you calling about?")));
		TestEqualSensitive(TEXT("ask variants wrap"), LFStory::OperatorAsk(Night, 4), LFStory::OperatorAsk(Night, 0));

		// With nobody dead she turns to the empty chamber.
		if (Night.MenDead() == 0)
		{
			for (int32 Variant = 0; Variant <= 5; ++Variant)
			{
				TestTrue(FString::Printf(TEXT("%s night: with nobody dead challenge %d is about the empty chamber"), NightName, Variant),
					T::ContainsWholeWord(LFStory::OperatorChallenge(Night, Variant), TEXT("chamber")) || LFStory::OperatorChallenge(Night, Variant).Contains(TEXT("a round short"), ESearchCase::CaseSensitive));
			}
			TestTrue(FString::Printf(TEXT("%s night: with nobody dead a later ask is about the missing round"), NightName),
				T::ContainsWholeWord(LFStory::OperatorAsk(Night, 1), TEXT("chamber")));
		}

		// The offer states the live rounds exactly, and always has the other line.
		if (Night.CanTrade())
		{
			const FString Offer = LFStory::OperatorOffer(Night);
			const int32 Live = Night.LiveRounds();
			TestTrue(FString::Printf(TEXT("%s night: the offer opens with the price"), NightName), Offer.StartsWith(TEXT("One cartridge in the slot, one name."), ESearchCase::CaseSensitive));
			TestTrue(FString::Printf(TEXT("%s night: the offer says \"You have %s\""), NightName, T::CountWord(Live)),
				Offer.Contains(FString::Printf(TEXT("You have %s"), T::CountWord(Live)), ESearchCase::CaseSensitive));
			for (int32 Count = 1; Count <= LFStartingRounds; ++Count)
			{
				if (Count != Live && Count != 1)
				{
					TestFalse(FString::Printf(TEXT("%s night: the offer does not say \"%s\""), NightName, T::CountWord(Count)), T::ContainsWholeWord(Offer, T::CountWord(Count)));
				}
			}
			TestTrue(FString::Printf(TEXT("%s night: the offer mentions the other line"), NightName), Offer.Contains(TEXT("another line lit on my board"), ESearchCase::CaseSensitive));
			TestTrue(FString::Printf(TEXT("%s night: the offer mentions the house"), NightName), Offer.Contains(TEXT("You walked past the house tonight."), ESearchCase::CaseSensitive));
			{
				TArray<FString> Beats;
				Offer.ParseIntoArray(Beats, TEXT("\n"), false);
				TestEqual(FString::Printf(TEXT("%s night: the offer comes in three beats"), NightName), Beats.Num(), 3);
				for (const FString& Beat : Beats)
				{
					TestFalse(FString::Printf(TEXT("%s night: no beat of the offer is empty"), NightName), Beat.TrimStartAndEnd().IsEmpty());
					TestTrue(FString::Printf(TEXT("%s night: \"%s\" is short enough to say"), NightName, *Beat), Beat.Len() <= LFTuning::OperatorLineMaxChars);
				}
			}
			for (int32 Index = 0; Index < LFManCount; ++Index)
			{
				const bool bOnOffer = Night.TradeOptions().Contains(LFReturnedFor(LFManAt(Index)));
				const bool bNamed = Offer.Contains(LFStory::ManName(LFManAt(Index)), ESearchCase::CaseSensitive);
				TestTrue(FString::Printf(TEXT("%s night: the offer names %s exactly when he can be bought"), NightName, LFStory::ManName(LFManAt(Index))), bNamed == bOnOffer);
			}
		}
	}

	// Challenges are built from the record.
	TestEqualSensitive(TEXT("with no rounds fired she says so"), LFStory::OperatorChallenge(AllTalkedDown, 0),
		FString(TEXT("No rounds tonight. Nobody on my board. So who was the empty chamber for?")));
	TestEqualSensitive(TEXT("with four rounds and four dead she counts both"), LFStory::OperatorChallenge(AllDead, 0),
		FString(TEXT("Four rounds tonight. I have four men on my board. One for each.")));
	TestTrue(TEXT("five rounds and one dead: she counts five"), LFStory::OperatorChallenge(Spent, 0).StartsWith(TEXT("Five rounds tonight. One broke a lamp. One tripped the winch."), ESearchCase::CaseSensitive));
	TestTrue(TEXT("five rounds and one dead: the man on her board is the fifth"), LFStory::OperatorChallenge(Spent, 0).EndsWith(TEXT("who'd like a word about the fifth."), ESearchCase::CaseSensitive));
	TestTrue(TEXT("a dead man whose secret was never learned: she says so"), LFStory::OperatorChallenge(AllDead, 1).Contains(TEXT("You never asked anyone in town about Teague."), ESearchCase::CaseSensitive));
	TestTrue(TEXT("a straight shot at a known man: she does not say the bullet found him"), !LFStory::OperatorChallenge(Mixed, 1).Contains(TEXT("That's how your bullet found him."), ESearchCase::CaseSensitive));

	// Teague's name came with the job, so only the hired men's names come off a casing.
	TestFalse(TEXT("Teague, never asked about: she does not say the name came off the casing"), LFStory::OperatorChallenge(AllDead, 1).Contains(TEXT("casing"), ESearchCase::IgnoreCase));
	TestEqualSensitive(TEXT("a hired man, never asked about: the name is only on the casing"), LFStory::OperatorChallenge(AllDead, 2),
		FString(TEXT("You never asked anyone in town about Odell Pike. You only know the name because it's on the casing.")));

	// A dead man's secret is told in the past tense: the town has forgotten him.
	TestEqualSensitive(TEXT("Odell's mother thought he laid rail"), LFStory::OperatorChallenge(Mixed, 1),
		FString(TEXT("Odell Pike sent his pay home to a mother who thought he laid rail. She told you so. You knew that when you fired.")));
	TestFalse(TEXT("with nobody dead she does not say she believes the caller"), LFStory::OperatorChallenge(AllTalkedDown, 1).Contains(TEXT("I believe you"), ESearchCase::IgnoreCase));

	// A round is never said to have hit nothing when it hit something.
	{
		FLFNightRecord Wall;
		bool bOk = T::GoToTheDeck(Wall, true);
		bOk = T::FireShot(Wall, ELFShotEnd::Nothing, -1, ELFProp::Other) && bOk;
		bOk = T::FireShot(Wall, ELFShotEnd::Nothing, -1, ELFProp::Bell) && bOk;
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			bOk = Wall.BackDown(LFManAt(Index)) && bOk;
		}
		bOk = Wall.EndFightIfOver() && bOk;
		TestTrue(TEXT("a night with a round in the saloon wall and one off the bell can be played"), bOk);
		TestEqualSensitive(TEXT("she says where each of those rounds went"), LFStory::OperatorChallenge(Wall, 0),
			FString(TEXT("Two rounds tonight. One hit the saloon wall. One rang the bell. Nobody on my board for any of them. So who was the empty chamber for?")));
		const TArray<FString> Facts = LFStory::NightFacts(Wall);
		TestTrue(TEXT("the facts say the round stopped in the saloon wall"), T::HasLine(Facts, TEXT("The first round stopped in the saloon wall.")));
		TestTrue(TEXT("the facts say the round came off the bell"), T::HasLine(Facts, TEXT("The second round bounced off the bell and hit nothing else.")));
		TestTrue(TEXT("the card says the round stopped in the saloon wall"), T::HasLine(LFStory::NightCard(Wall), TEXT("First round: stopped in the saloon wall.")));
	}

	// A single round is "it", not one of several.
	{
		FLFNightRecord OneRound;
		bool bOk = T::GoToTheDeck(OneRound, true);
		bOk = T::FireShot(OneRound, ELFShotEnd::Nothing, -1, ELFProp::Lamp, true) && bOk;
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			bOk = OneRound.BackDown(LFManAt(Index)) && bOk;
		}
		bOk = OneRound.EndFightIfOver() && bOk;
		TestTrue(TEXT("a night with one round fired can be played"), bOk);
		TestEqualSensitive(TEXT("one round, one lamp"), LFStory::OperatorChallenge(OneRound, 0),
			FString(TEXT("One round tonight. It broke a lamp. Nobody on my board for it. So who was the empty chamber for?")));
	}

	// No rounds: nothing to put in the slot, and the town stays as it was made.
	{
		const FString NoRounds = LFStory::OperatorNoRounds(Spent);
		TestTrue(TEXT("with no rounds there is nothing to put in the slot"), NoRounds.Contains(TEXT("nothing to put in"), ESearchCase::CaseSensitive));
		TestTrue(TEXT("with no rounds the town stays as it was made"), NoRounds.Contains(TEXT("The town stays as you made it."), ESearchCase::CaseSensitive));
		TestTrue(TEXT("with no rounds she keeps the dead man"), T::ContainsWholeWord(NoRounds, TEXT("Teague")));
		TestEqualSensitive(TEXT("with no rounds the offer is the no-rounds line"), LFStory::OperatorOffer(Spent), NoRounds);
	}

	return true;
}

// --- What she is told --------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFStoryNightFactsTest, "LowFerry.Story.NightFacts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFStoryNightFactsTest::RunTest(const FString& Parameters)
{
	namespace T = LFStoryTestPrivate;

	// The owner's sample night.
	{
		FLFNightRecord Sample;
		TestTrue(TEXT("the sample call's night can be played"), T::SampleCallNight(Sample));
		const TArray<FString> Facts = LFStory::NightFacts(Sample);

		TestTrue(TEXT("the facts count the rounds fired, as a word"), T::HasLine(Facts, TEXT("The caller fired three rounds tonight.")));
		TestTrue(TEXT("the facts say what the first round did"), T::HasLine(Facts, TEXT("The first round put out the lamp and hit nothing else.")));
		TestTrue(TEXT("the facts say what the second round did"), T::HasLine(Facts, TEXT("The second round stopped in the wheelhouse.")));
		TestTrue(TEXT("the facts say what the third round did"), T::HasLine(Facts, TEXT("The third round curved around cover and killed Teague.")));
		TestTrue(TEXT("the facts say Teague is dead and forgotten"), T::HasLineStarting(Facts, TEXT("Teague is dead. The town has forgotten him.")));
		TestTrue(TEXT("the facts say what the town did about Teague"), T::JoinedStrings(Facts).Contains(TEXT("waiting to be collected and cannot say by whom"), ESearchCase::CaseSensitive));
		TestTrue(TEXT("the facts say Odell Pike lived"), T::HasLine(Facts, TEXT("Odell Pike walked off the deck alive after the caller named his secret.")));
		TestTrue(TEXT("the facts say Wick Marrow lived"), T::HasLine(Facts, TEXT("Wick Marrow walked off the deck alive after the caller named his secret.")));
		TestTrue(TEXT("the facts say Jubal Reese lived"), T::HasLine(Facts, TEXT("Jubal Reese walked off the deck alive after the caller named his secret.")));
		TestTrue(TEXT("the facts say who told Teague's secret"), T::HasLine(Facts, TEXT("Nat told the caller Teague's secret: he took the well to pay for Nat's way out of town.")));
		// Told as something that was said, so it stays true when the man is dead and his teller has forgotten him.
		TestTrue(TEXT("the facts give Odell's secret in the past tense"), T::HasLine(Facts, TEXT("Odell Pike's mother told the caller his secret: she thought he laid rail, and he sent his pay home to her.")));
		TestTrue(TEXT("the facts give Wick's secret in the past tense"), T::HasLine(Facts, TEXT("The telegraph clerk told the caller Wick Marrow's secret: the gun was his brother's, and he had never fired it.")));
		TestTrue(TEXT("the facts give Jubal's secret in the past tense"), T::HasLine(Facts, TEXT("The old well-keeper told the caller Jubal Reese's secret: he carried water to the houses at night, after the other hired men were asleep.")));
		TestTrue(TEXT("the facts count the live rounds, as a word"), T::HasLine(Facts, TEXT("The caller has two live rounds left.")));
		TestTrue(TEXT("the facts say the sixth chamber was already empty"), T::JoinedStrings(Facts).Contains(TEXT("The sixth chamber was already empty"), ESearchCase::CaseSensitive));

		for (const FString& Fact : Facts)
		{
			TestFalse(FString::Printf(TEXT("no digit in the fact \"%s\""), *Fact), T::ContainsDigit(Fact));
			TestFalse(TEXT("no fact is blank"), Fact.IsEmpty());
			TestFalse(FString::Printf(TEXT("the fact \"%s\" is in the third person"), *Fact), T::ContainsWholeWord(Fact, TEXT("you")) || T::ContainsWholeWord(Fact, TEXT("your")));
			// She may not name these three while their men are alive, so she is not handed their names.
			TestFalse(FString::Printf(TEXT("the fact \"%s\" gives Hester, Ines and Tobiah by what they are, not by name"), *Fact),
				T::ContainsWholeWord(Fact, TEXT("Hester")) || T::ContainsWholeWord(Fact, TEXT("Ines")) || T::ContainsWholeWord(Fact, TEXT("Calder")) || T::ContainsWholeWord(Fact, TEXT("Tobiah")));
		}
	}

	// A mixed night: every fate in so many words, including the living.
	{
		FLFNightRecord Mixed;
		const ELFManFate Fates[LFManCount] = { ELFManFate::BackedDown, ELFManFate::Dead, ELFManFate::Disarmed, ELFManFate::Dead };
		TestTrue(TEXT("a mixed night can be played"), T::FightTo(Mixed, Fates, false));
		const TArray<FString> Facts = LFStory::NightFacts(Mixed);

		TestTrue(TEXT("a man talked down is alive, in so many words"), T::HasLine(Facts, TEXT("Teague walked off the deck alive after the caller named his secret.")));
		TestTrue(TEXT("a dead man is dead and forgotten"), T::HasLineStarting(Facts, TEXT("Odell Pike is dead. The town has forgotten him.")));
		TestTrue(TEXT("a disarmed man is alive, in so many words"), T::HasLine(Facts, TEXT("Wick Marrow walked off the deck alive after the caller shot the gun out of his hand.")));
		TestTrue(TEXT("the second dead man is dead and forgotten"), T::HasLineStarting(Facts, TEXT("Jubal Reese is dead. The town has forgotten him.")));
		TestTrue(TEXT("three rounds were fired"), T::HasLine(Facts, TEXT("The caller fired three rounds tonight.")));
		TestTrue(TEXT("two rounds are left"), T::HasLine(Facts, TEXT("The caller has two live rounds left.")));
		TestTrue(TEXT("the round that killed says whom"), T::HasLine(Facts, TEXT("The first round killed Odell Pike.")));
		TestTrue(TEXT("the round that disarmed says whom"), T::HasLine(Facts, TEXT("The second round took the gun out of Wick Marrow's hand.")));
		TestTrue(TEXT("a secret never learned is listed as not learned"), T::HasLine(Facts, TEXT("The caller did not learn Odell Pike's secret.")));

		// Every man is accounted for, by name.
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			const FString Name = LFStory::ManName(LFManAt(Index));
			int32 Mentions = 0;
			for (const FString& Fact : Facts)
			{
				if (Fact.StartsWith(Name + TEXT(" is "), ESearchCase::CaseSensitive)
					|| Fact.StartsWith(Name + TEXT(" walked "), ESearchCase::CaseSensitive)
					|| Fact.StartsWith(Name + TEXT(" was "), ESearchCase::CaseSensitive))
				{
					++Mentions;
				}
			}
			TestEqual(FString::Printf(TEXT("exactly one fact states what became of %s"), LFStory::ManName(LFManAt(Index))), Mentions, 1);
		}
	}

	// The live-round count for every way the gun can be left.
	{
		FLFNightRecord Five;
		TestTrue(TEXT("a night with no rounds fired can be played"), T::FightToAll(Five, ELFManFate::BackedDown));
		const TArray<FString> Facts = LFStory::NightFacts(Five);
		TestTrue(TEXT("no rounds fired, in words"), T::HasLine(Facts, TEXT("The caller fired no rounds tonight.")));
		TestTrue(TEXT("five rounds left, in words"), T::HasLine(Facts, TEXT("The caller has five live rounds left.")));
	}
	{
		FLFNightRecord One;
		TestTrue(TEXT("a night with four rounds fired can be played"), T::FightToAll(One, ELFManFate::Dead));
		const TArray<FString> Facts = LFStory::NightFacts(One);
		TestTrue(TEXT("four rounds fired, in words"), T::HasLine(Facts, TEXT("The caller fired four rounds tonight.")));
		TestTrue(TEXT("one round left, in words"), T::HasLine(Facts, TEXT("The caller has one live round left.")));

		TestTrue(TEXT("the phone can be picked up"), T::PickUpToTheOffer(One));
		TestTrue(TEXT("Teague can be bought back"), One.Trade(ELFReturned::Teague));
		const TArray<FString> After = LFStory::NightFacts(One);
		TestTrue(TEXT("a returned man is in town again"), T::HasLine(After, TEXT("Teague was killed tonight. The caller traded a cartridge for him, and he is in town again.")));
		TestTrue(TEXT("no rounds left after the trade, in words"), T::HasLine(After, TEXT("The caller has no live rounds left.")));
	}

	return true;
}

// --- The card at the landing -------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFStoryNightCardTest, "LowFerry.Story.NightCard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFStoryNightCardTest::RunTest(const FString& Parameters)
{
	namespace T = LFStoryTestPrivate;

	const TCHAR* const SomeoneIsHome = TEXT("Someone is home.");

	for (int32 NightNumber = 1; NightNumber <= 12; NightNumber += 11)
	{
		FLFNightRecord Record;
		Record.StartNight(NightNumber);
		TestTrue(TEXT("the sample call's night can be played"), T::SampleCallNight(Record));
		TestEqual(TEXT("the night number survives the fight"), Record.Night, NightNumber);

		// The phone never answered.
		{
			const TArray<FString> Card = LFStory::NightCard(Record);
			TestTrue(TEXT("the card has lines"), Card.Num() > 0);
			if (Card.Num() > 0)
			{
				TestEqualSensitive(TEXT("the card's first line is the night"), Card[0], FString::Printf(TEXT("Night %d"), NightNumber));
			}
			TestTrue(TEXT("the card says what the first round did"), T::HasLine(Card, TEXT("First round: put out the lamp and hit nothing else.")));
			TestTrue(TEXT("the card says what the second round did"), T::HasLine(Card, TEXT("Second round: stopped in the wheelhouse.")));
			TestTrue(TEXT("the card says what the third round did"), T::HasLine(Card, TEXT("Third round: curved around cover and killed Teague.")));
			TestTrue(TEXT("the card names who the town remembers"), T::HasLine(Card, TEXT("The town remembers: Odell Pike (talked down), Wick Marrow (talked down), Jubal Reese (talked down).")));
			TestTrue(TEXT("the card names who is forgotten"), T::HasLine(Card, TEXT("Forgotten: Teague.")));
			TestTrue(TEXT("the card says the phone was never answered"), T::HasLine(Card, TEXT("The phone: never answered.")));
			TestFalse(TEXT("with the phone never answered the card says nothing of the Operator"), T::HasLineContaining(Card, TEXT("The Operator:")));
			TestFalse(TEXT("nobody is home unless the other line was taken"), T::HasLine(Card, SomeoneIsHome));
		}

		// Picked up, talked, put down, and never picked up again.
		{
			FLFNightRecord PutDown = Record;
			TestTrue(TEXT("the phone can be picked up"), PutDown.PickUpPhone());
			PutDown.Call.Add(T::OperatorCallLine(LFStory::OperatorOpening(), false));
			TestTrue(TEXT("the phone can be put down"), PutDown.PutDownPhone());
			TestTrue(TEXT("a put-down call has no ending of its own in the record"), PutDown.CallEnding == ELFCallEnding::NeverAnswered);
			{
				const TArray<FString> Card = LFStory::NightCard(PutDown);
				TestTrue(TEXT("the card says the phone was answered and put down"), T::HasLine(Card, TEXT("The phone: answered, and put down.")));
				TestFalse(TEXT("the card does not say an answered phone was never answered"), T::HasLine(Card, TEXT("The phone: never answered.")));
				TestTrue(TEXT("the card says she spoke only written lines"), T::HasLine(Card, TEXT("The Operator: written lines only.")));
			}
			PutDown.Call.Add(T::OperatorCallLine(TEXT("Who are you calling about?"), true));
			{
				const TArray<FString> Card = LFStory::NightCard(PutDown);
				TestTrue(TEXT("the card counts the lines that were her own words"), T::HasLine(Card, TEXT("The Operator: her own words on 1 of 2 lines.")));
			}
		}

		// The rounds kept.
		{
			FLFNightRecord Kept = Record;
			TestTrue(TEXT("the phone can be picked up"), T::PickUpToTheOffer(Kept));
			TestTrue(TEXT("the rounds can be kept"), Kept.KeepRounds());
			const TArray<FString> Card = LFStory::NightCard(Kept);
			TestTrue(TEXT("the card says the rounds were kept"), T::HasLine(Card, TEXT("The phone: you kept your rounds.")));
			TestTrue(TEXT("Teague stays forgotten"), T::HasLine(Card, TEXT("Forgotten: Teague.")));
			TestFalse(TEXT("nobody is home when the rounds are kept"), T::HasLine(Card, SomeoneIsHome));
		}

		// Teague bought back.
		{
			FLFNightRecord Bought = Record;
			TestTrue(TEXT("the phone can be picked up"), T::PickUpToTheOffer(Bought));
			TestTrue(TEXT("Teague can be bought back"), Bought.Trade(ELFReturned::Teague));
			const TArray<FString> Card = LFStory::NightCard(Bought);
			if (Card.Num() > 0)
			{
				TestEqualSensitive(TEXT("the card's first line is still the night"), Card[0], FString::Printf(TEXT("Night %d"), NightNumber));
			}
			TestTrue(TEXT("the card says a cartridge went for Teague"), T::HasLine(Card, TEXT("The phone: one cartridge for Teague.")));
			TestTrue(TEXT("the card lists Teague as remembered again"), T::JoinedStrings(Card).Contains(TEXT("Teague (returned)"), ESearchCase::CaseSensitive));
			TestTrue(TEXT("nobody is forgotten"), T::HasLine(Card, TEXT("Forgotten: nobody.")));
			TestFalse(TEXT("nobody is home when a man was bought back"), T::HasLine(Card, SomeoneIsHome));
		}

		// The other line taken.
		{
			FLFNightRecord Home = Record;
			TestTrue(TEXT("the phone can be picked up"), T::PickUpToTheOffer(Home));
			TestTrue(TEXT("the other line can be taken"), Home.Trade(ELFReturned::OtherLine));
			const TArray<FString> Card = LFStory::NightCard(Home);
			TestTrue(TEXT("the card says a cartridge went for the other line"), T::HasLine(Card, TEXT("The phone: one cartridge for the other line.")));
			TestTrue(TEXT("Teague stays forgotten when the other line is taken"), T::HasLine(Card, TEXT("Forgotten: Teague.")));
			TestTrue(TEXT("someone is home when the other line was taken"), T::HasLine(Card, SomeoneIsHome));
			if (Card.Num() > 0)
			{
				TestEqualSensitive(TEXT("\"Someone is home.\" closes the card"), Card.Last(), FString(SomeoneIsHome));
			}
		}
	}

	// A night with no rounds fired and nobody dead.
	{
		FLFNightRecord Quiet;
		TestTrue(TEXT("a night with everyone talked down can be played"), T::FightToAll(Quiet, ELFManFate::BackedDown));
		const TArray<FString> Card = LFStory::NightCard(Quiet);
		if (Card.Num() > 0)
		{
			TestEqualSensitive(TEXT("the first night's card is headed Night 1"), Card[0], FString(TEXT("Night 1")));
		}
		TestTrue(TEXT("the card says no rounds were fired"), T::HasLine(Card, TEXT("No rounds fired.")));
		TestTrue(TEXT("the card says nobody is forgotten"), T::HasLine(Card, TEXT("Forgotten: nobody.")));
		TestFalse(TEXT("nobody is home on a quiet night"), T::HasLine(Card, SomeoneIsHome));
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
