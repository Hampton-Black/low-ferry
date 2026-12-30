#include "Story/LFStory.h"

#include "Rules/LFNightRecord.h"
#include "Rules/LFShotSolver.h"
#include "Rules/LFTuning.h"
#include "Rules/LFTypes.h"

/**
 * Every written word of the game.
 *
 * How the forgetting is kept here:
 *
 *  - A line that names one of the four men, or points at him (brother, father, pa, son, boy),
 *    is only ever returned from a branch that has checked the town still knows him
 *    (Record.IsForgotten is false for him).
 *  - After the fight each townsperson's line depends only on their own man, so the same line can
 *    be on screen while any of the OTHER three is forgotten. Those lines, every readable and
 *    every man's own line therefore never use another man's words at all. In practice: outside
 *    the lines spoken before the fight, nothing in town says "boy", "son", "brother", "father",
 *    "pa", "wick" (not even of a lamp) or "marrow" unless it belongs to the man the line is about.
 *  - The Operator, the casings, the machines and the night card are outside the town and may
 *    name the dead.
 *
 * LFStoryTest.cpp searches every line for every way a night can end. If you add a line, run it.
 */
namespace LFStoryPrivate
{
	// --- Small tools ---------------------------------------------------------

	void Say(TArray<FLFSpeech>& Lines, const TCHAR* Speaker, const FString& Text)
	{
		FLFSpeech Speech;
		Speech.Speaker = Speaker;
		Speech.Text = Text;
		Lines.Add(MoveTemp(Speech));
	}

	/** Something seen, not said. */
	void Narrate(TArray<FLFSpeech>& Lines, const FString& Text)
	{
		FLFSpeech Speech;
		Speech.Text = Text;
		Lines.Add(MoveTemp(Speech));
	}

	/** A count as a word. The Operator never says a numeral. */
	const TCHAR* NumberWord(int32 Number)
	{
		switch (Number)
		{
		case 0: return TEXT("no");
		case 1: return TEXT("one");
		case 2: return TEXT("two");
		case 3: return TEXT("three");
		case 4: return TEXT("four");
		case 5: return TEXT("five");
		case 6: return TEXT("six");
		case 7: return TEXT("seven");
		case 8: return TEXT("eight");
		case 9: return TEXT("nine");
		case 10: return TEXT("ten");
		default: return TEXT("many");
		}
	}

	/** 1 gives "first". */
	const TCHAR* OrdinalWord(int32 Number)
	{
		switch (Number)
		{
		case 1: return TEXT("first");
		case 2: return TEXT("second");
		case 3: return TEXT("third");
		case 4: return TEXT("fourth");
		case 5: return TEXT("fifth");
		case 6: return TEXT("sixth");
		default: return TEXT("last");
		}
	}

	FString Capitalised(const FString& In)
	{
		FString Out = In;
		if (!Out.IsEmpty())
		{
			Out[0] = FChar::ToUpper(Out[0]);
		}
		return Out;
	}

	/** "A", "A and B", "A, B and C". LastJoin carries its own spaces. */
	FString JoinList(const TArray<FString>& Items, const TCHAR* LastJoin)
	{
		FString Out;
		for (int32 Index = 0; Index < Items.Num(); ++Index)
		{
			if (Index > 0)
			{
				if (Index == Items.Num() - 1)
				{
					Out += LastJoin;
				}
				else
				{
					Out += TEXT(", ");
				}
			}
			Out += Items[Index];
		}
		return Out;
	}

	bool BeforeFight(const FLFNightRecord& Record)
	{
		return Record.Phase == ELFPhase::Arrive || Record.Phase == ELFPhase::AskAround;
	}

	bool AfterFight(const FLFNightRecord& Record)
	{
		return Record.Phase == ELFPhase::Aftermath || Record.Phase == ELFPhase::Call || Record.Phase == ELFPhase::WalkHome;
	}

	/** How a townsperson's own man stands once the fight is over. */
	enum class EAfter : uint8
	{
		/** He backed down or was disarmed. */
		Here,
		/** Dead and not returned. */
		Forgotten,
		/** Dead, and the call brought him back. */
		Returned
	};

	EAfter AfterStateOf(const FLFNightRecord& Record, ELFMan Man)
	{
		if (Record.IsReturned(Man))
		{
			return EAfter::Returned;
		}
		if (Record.IsForgotten(Man))
		{
			return EAfter::Forgotten;
		}
		return EAfter::Here;
	}

	/** How many readables there are. MachineReese is the last one in the list. */
	const int32 ReadableCount = static_cast<int32>(ELFReadable::MachineReese) + 1;

	/** The four machines are in the laundromat, not in town, and may show a dead man's name. */
	bool IsMachine(ELFReadable What)
	{
		return What == ELFReadable::MachineTeague || What == ELFReadable::MachinePike
			|| What == ELFReadable::MachineMarrow || What == ELFReadable::MachineReese;
	}

	TArray<ELFMan> DeadMen(const FLFNightRecord& Record)
	{
		TArray<ELFMan> Out;
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			if (Record.IsDead(LFManAt(Index)))
			{
				Out.Add(LFManAt(Index));
			}
		}
		return Out;
	}

	// --- What a round did ----------------------------------------------------

	/** The index of the man this round killed, or -1. Only the first filed kill on a man who is dead tonight counts. */
	int32 ManKilledBy(const FLFNightRecord& Record, int32 ShotIndex)
	{
		if (!Record.Shots.IsValidIndex(ShotIndex))
		{
			return -1;
		}
		const FLFShotRecord& Shot = Record.Shots[ShotIndex];
		if (Shot.End != ELFShotEnd::Killed || !LFIsManIndex(Shot.Man) || !Record.IsDead(LFManAt(Shot.Man)))
		{
			return -1;
		}
		for (int32 Earlier = 0; Earlier < ShotIndex; ++Earlier)
		{
			const FLFShotRecord& Other = Record.Shots[Earlier];
			if (Other.End == ELFShotEnd::Killed && Other.Man == Shot.Man)
			{
				return -1;
			}
		}
		return Shot.Man;
	}

	/** The index of the man this round disarmed, or -1. */
	int32 ManDisarmedBy(const FLFNightRecord& Record, int32 ShotIndex)
	{
		if (!Record.Shots.IsValidIndex(ShotIndex))
		{
			return -1;
		}
		const FLFShotRecord& Shot = Record.Shots[ShotIndex];
		if (Shot.End != ELFShotEnd::Disarmed || !LFIsManIndex(Shot.Man) || Record.Fate[Shot.Man] != ELFManFate::Disarmed)
		{
			return -1;
		}
		for (int32 Earlier = 0; Earlier < ShotIndex; ++Earlier)
		{
			const FLFShotRecord& Other = Record.Shots[Earlier];
			if (Other.End == ELFShotEnd::Disarmed && Other.Man == Shot.Man)
			{
				return -1;
			}
		}
		return Shot.Man;
	}

	/** Which filed round killed this man, or INDEX_NONE. */
	int32 KillShotIndex(const FLFNightRecord& Record, ELFMan Man)
	{
		for (int32 ShotIndex = 0; ShotIndex < Record.Shots.Num(); ++ShotIndex)
		{
			if (ManKilledBy(Record, ShotIndex) == LFIndex(Man))
			{
				return ShotIndex;
			}
		}
		return INDEX_NONE;
	}

	/** The last solid thing the line met, or None. */
	ELFProp LastSolidTouched(const FLFShotRecord& Shot)
	{
		ELFProp LastSolid = ELFProp::None;
		for (const ELFProp Prop : Shot.Touched)
		{
			if (Prop == ELFProp::Wheelhouse || Prop == ELFProp::Cover || Prop == ELFProp::Deck || Prop == ELFProp::Other)
			{
				LastSolid = Prop;
			}
		}
		return LastSolid;
	}

	/**
	 * Everything one round did, in order along its line, as plain past-tense clauses:
	 * "bounced off the bell", "put out the lamp", "killed Odell Pike".
	 * Used for the Operator's facts and for the night card, which may both name the dead.
	 */
	FString ShotSummary(const FLFNightRecord& Record, int32 ShotIndex)
	{
		if (!Record.Shots.IsValidIndex(ShotIndex))
		{
			return FString(TEXT("hit nothing"));
		}
		const FLFShotRecord& Shot = Record.Shots[ShotIndex];

		TArray<FString> Clauses;
		if (Shot.bBent)
		{
			Clauses.Add(TEXT("curved around cover"));
		}

		bool bSaidLamp = false;
		bool bSaidWinch = false;
		bool bSaidBounce = false;
		for (const ELFProp Prop : Shot.Touched)
		{
			if (Prop == ELFProp::Bell)
			{
				Clauses.Add(TEXT("bounced off the bell"));
				bSaidBounce = true;
			}
			else if (Prop == ELFProp::AnchorChain)
			{
				Clauses.Add(TEXT("bounced off the anchor chain"));
				bSaidBounce = true;
			}
			else if (Prop == ELFProp::Winch)
			{
				if (Shot.bTrippedWinch && !bSaidWinch)
				{
					Clauses.Add(TEXT("tripped the winch"));
					bSaidWinch = true;
				}
				else
				{
					Clauses.Add(TEXT("bounced off the winch"));
				}
				bSaidBounce = true;
			}
			else if (Prop == ELFProp::Lamp)
			{
				if (Shot.bPutOutLamp && !bSaidLamp)
				{
					Clauses.Add(TEXT("put out the lamp"));
					bSaidLamp = true;
				}
			}
		}
		if (Shot.bPutOutLamp && !bSaidLamp)
		{
			Clauses.Add(TEXT("put out the lamp"));
		}
		if (Shot.bTrippedWinch && !bSaidWinch)
		{
			Clauses.Add(TEXT("tripped the winch"));
			bSaidBounce = true;
		}
		if (!bSaidBounce && Shot.Bounces > 0)
		{
			Clauses.Add(Shot.Bounces == 1 ? TEXT("bounced once") : TEXT("bounced twice"));
		}

		const int32 Killed = ManKilledBy(Record, ShotIndex);
		const int32 Disarmed = ManDisarmedBy(Record, ShotIndex);
		if (Killed >= 0)
		{
			Clauses.Add(FString::Printf(TEXT("killed %s"), LFStory::ManName(LFManAt(Killed))));
		}
		else if (Disarmed >= 0)
		{
			Clauses.Add(FString::Printf(TEXT("took the gun out of %s's hand"), LFStory::ManName(LFManAt(Disarmed))));
		}
		else
		{
			const ELFProp LastSolid = LastSolidTouched(Shot);
			if (LastSolid == ELFProp::Wheelhouse)
			{
				Clauses.Add(TEXT("stopped in the wheelhouse"));
			}
			else if (LastSolid == ELFProp::Cover)
			{
				Clauses.Add(TEXT("stopped in cover"));
			}
			else if (LastSolid == ELFProp::Deck)
			{
				Clauses.Add(TEXT("went into the deck"));
			}
			else if (LastSolid == ELFProp::Other)
			{
				// The only other solid thing on the deck is the saloon's wall.
				Clauses.Add(TEXT("stopped in the saloon wall"));
			}
			else if (Clauses.Num() == 0)
			{
				Clauses.Add(TEXT("hit nothing"));
			}
			else
			{
				Clauses.Add(TEXT("hit nothing else"));
			}
		}

		return JoinList(Clauses, TEXT(" and "));
	}

	/**
	 * One round that killed nobody, the way the Operator lists it: "One broke a lamp."
	 * Subject is "One" when she is picking it out of several and "It" when it was the only round.
	 * She names nobody here, so it is safe whoever lived.
	 */
	FString OperatorRoundSentence(const FLFNightRecord& Record, int32 ShotIndex, const TCHAR* Subject)
	{
		if (!Record.Shots.IsValidIndex(ShotIndex))
		{
			return FString::Printf(TEXT("%s hit nothing."), Subject);
		}
		const FLFShotRecord& Shot = Record.Shots[ShotIndex];

		TArray<FString> Did;
		if (Shot.bPutOutLamp)
		{
			Did.Add(TEXT("broke a lamp"));
		}
		if (Shot.bTrippedWinch)
		{
			Did.Add(TEXT("tripped the winch"));
		}
		if (ManDisarmedBy(Record, ShotIndex) >= 0)
		{
			Did.Add(TEXT("took a gun out of a hand"));
		}
		if (Did.Num() == 0)
		{
			const ELFProp LastSolid = LastSolidTouched(Shot);
			if (LastSolid == ELFProp::Wheelhouse)
			{
				Did.Add(TEXT("hit the wheelhouse"));
			}
			else if (LastSolid == ELFProp::Cover || LastSolid == ELFProp::Deck)
			{
				Did.Add(TEXT("went into the woodwork"));
			}
			else if (LastSolid == ELFProp::Other)
			{
				Did.Add(TEXT("hit the saloon wall"));
			}
			else if (Shot.Touched.Contains(ELFProp::Bell))
			{
				Did.Add(TEXT("rang the bell"));
			}
			else if (Shot.Touched.Contains(ELFProp::AnchorChain))
			{
				Did.Add(TEXT("struck the anchor chain"));
			}
			else if (Shot.Touched.Contains(ELFProp::Winch))
			{
				Did.Add(TEXT("struck the winch"));
			}
			else
			{
				Did.Add(TEXT("hit nothing"));
			}
		}
		return FString::Printf(TEXT("%s %s."), Subject, *JoinList(Did, TEXT(" and ")));
	}

	// --- The Operator's challenges -------------------------------------------

	/**
	 * The doc's first challenge, rebuilt from the record:
	 * "Three rounds tonight. One broke a lamp. One hit the wheelhouse. I have a man on my board
	 * who'd like a word about the third."
	 * With nobody dead it ends on the empty chamber instead.
	 */
	FString ChallengeRounds(const FLFNightRecord& Record)
	{
		const int32 Fired = Record.RoundsFired();
		const int32 DeadCount = Record.MenDead();
		// Every round is filed, so each can be listed and "the rest" means what it says.
		const bool bEveryRoundFiled = Record.Shots.Num() == Fired;

		// With a single round she says "It", so the listing does not read as one of several.
		const TCHAR* Subject = (Fired == 1) ? TEXT("It") : TEXT("One");

		int32 KillShots = 0;
		int32 FirstKillAt = INDEX_NONE;
		FString Listed;
		for (int32 ShotIndex = 0; ShotIndex < Record.Shots.Num(); ++ShotIndex)
		{
			if (ManKilledBy(Record, ShotIndex) >= 0)
			{
				++KillShots;
				if (FirstKillAt == INDEX_NONE)
				{
					FirstKillAt = ShotIndex;
				}
			}
			else
			{
				Listed += OperatorRoundSentence(Record, ShotIndex, Subject);
				Listed += TEXT(" ");
			}
		}

		FString Head;
		if (Fired <= 0)
		{
			Head = TEXT("No rounds tonight.");
		}
		else if (Fired == 1)
		{
			Head = TEXT("One round tonight.");
		}
		else
		{
			Head = FString::Printf(TEXT("%s rounds tonight."), *Capitalised(NumberWord(Fired)));
		}

		// Tail is her close when the rounds are listed; ShortTail when they are not.
		FString Tail;
		FString ShortTail;
		if (DeadCount <= 0)
		{
			if (Fired <= 0)
			{
				Tail = TEXT("Nobody on my board. So who was the empty chamber for?");
			}
			else if (Fired == 1)
			{
				Tail = TEXT("Nobody on my board for it. So who was the empty chamber for?");
			}
			else
			{
				Tail = TEXT("Nobody on my board for any of them. So who was the empty chamber for?");
			}
			ShortTail = Tail;
		}
		else if (DeadCount == 1)
		{
			if (Fired == 1)
			{
				Tail = TEXT("I have a man on my board who'd like a word about it.");
			}
			else if (FirstKillAt != INDEX_NONE && bEveryRoundFiled)
			{
				Tail = FString::Printf(TEXT("I have a man on my board who'd like a word about the %s."), OrdinalWord(FirstKillAt + 1));
			}
			else
			{
				Tail = TEXT("I have a man on my board who'd like a word about one of them.");
			}
			ShortTail = Tail;
		}
		else
		{
			ShortTail = FString::Printf(TEXT("I have %s men on my board who'd like a word."), NumberWord(DeadCount));
			if (KillShots == Fired && bEveryRoundFiled)
			{
				Tail = FString::Printf(TEXT("I have %s men on my board. One for each."), NumberWord(DeadCount));
				ShortTail = Tail;
			}
			else
			{
				Tail = FString::Printf(TEXT("I have %s men on my board who'd like a word about the rest."), NumberWord(DeadCount));
			}
		}

		if (bEveryRoundFiled)
		{
			const FString Full = Head + TEXT(" ") + Listed + Tail;
			if (Full.Len() <= LFTuning::OperatorLineMaxChars)
			{
				return Full;
			}
		}
		return Head + TEXT(" ") + ShortTail;
	}

	/**
	 * The doc's second challenge: what she knows about a dead man, and how the caller came to know it.
	 * "He was also buying his boy a way out, and the boy told you so. That's how your bullet found him."
	 */
	FString ChallengeSecret(const FLFNightRecord& Record, ELFMan Man)
	{
		if (!Record.bSecretKnown[LFIndex(Man)])
		{
			if (Record.IsForgotten(Man))
			{
				if (Man == ELFMan::Teague)
				{
					// The Captain named him when she gave the job, so the casing is not how the caller knows it.
					return FString(TEXT("You never asked anyone in town about Teague. A name and a job were enough for you."));
				}
				return FString::Printf(TEXT("You never asked anyone in town about %s. You only know the name because it's on the casing."), LFStory::ManName(Man));
			}
			return FString::Printf(TEXT("You never asked anyone in town about %s. You fired all the same."), LFStory::ManName(Man));
		}

		FString Opening;
		switch (Man)
		{
		case ELFMan::Teague:
			Opening = TEXT("Teague was buying his boy a way out, and the boy told you so.");
			break;
		case ELFMan::Pike:
			Opening = TEXT("Odell Pike sent his pay home to a mother who thought he laid rail. She told you so.");
			break;
		case ELFMan::Marrow:
			Opening = TEXT("Wick Marrow carried his brother's gun and never fired it. The clerk told you so.");
			break;
		case ELFMan::Reese:
			Opening = TEXT("Jubal Reese carried water to the houses at night. The old man at the well told you so.");
			break;
		}

		const int32 KillAt = KillShotIndex(Record, Man);
		const bool bBent = Record.Shots.IsValidIndex(KillAt) && Record.Shots[KillAt].bBent;
		return Opening + (bBent ? TEXT(" That's how your bullet found him.") : TEXT(" You knew that when you fired."));
	}

	/** What the town has done about a dead man. True only while he is forgotten. */
	FString ChallengeTown(ELFMan Man)
	{
		switch (Man)
		{
		case ELFMan::Teague:
			return FString(TEXT("Nobody in town remembers Teague. His boy is sitting at the Captain's bar, waiting to be collected. He can't say by whom."));
		case ELFMan::Pike:
			return FString(TEXT("Nobody in town remembers Odell Pike. His mother still lights the lamp in her window. She can't say why."));
		case ELFMan::Marrow:
			return FString(TEXT("Nobody in town remembers Wick Marrow. The clerk has a blank form pinned to her board, and no record of the name."));
		case ELFMan::Reese:
			return FString(TEXT("Nobody in town remembers Jubal Reese. The buckets by the well are dry. The old man there says nobody carried the water."));
		}
		return FString();
	}

	// --- The town before the fight -------------------------------------------

	/** A secret holder's first words to a stranger who has not seen the Captain yet. */
	const TCHAR* ArrivalGreeting(ELFTownsperson Who)
	{
		switch (Who)
		{
		case ELFTownsperson::Bray:
			return TEXT("");
		case ELFTownsperson::Nat:
			return TEXT("The Captain's right there. She's been waiting on somebody.");
		case ELFTownsperson::Hester:
			return TEXT("You'll be wanting the Captain. She's aboard the ferryboat, top of the street.");
		case ELFTownsperson::Ines:
			return TEXT("If you're the one the Captain wired for, she's aboard the ferryboat.");
		case ELFTownsperson::Tobiah:
			return TEXT("New face. The Captain's on the boat, if it's work you're after.");
		}
		return TEXT("");
	}

	/** The secret, the first time, in the holder's own voice. Spoken before the fight only. */
	const TCHAR* SecretTold(ELFMan Man)
	{
		switch (Man)
		{
		case ELFMan::Teague:
			// Nat: a young boy.
			return TEXT("Pa took the well for me. When there's money enough I'm to go away to school, somewhere it rains. I'm not supposed to say, not even to the Captain.");
		case ELFMan::Pike:
			// Hester: a mother who believes her son lays rail.
			return TEXT("My son Odell is away laying rail, out past the grade. He sends his pay home every month and never a word with it. I keep the lamp lit so he can find the door.");
		case ELFMan::Marrow:
			// Ines: a careful clerk.
			return TEXT("It's pinned to the board, so it's hardly a confidence. Wick Marrow wired home in the spring. The gun was his brother's, and he has never fired it.");
		case ELFMan::Reese:
			// Tobiah: an old well-keeper.
			return TEXT("Chain's on my well, and still there's water in the buckets every morning. Jubal Reese draws it at night, once the others are asleep, and carries it round to the houses. I never saw a thing.");
		}
		return TEXT("");
	}

	/** The shorter line once the secret is known. Spoken before the fight only. */
	const TCHAR* SecretAgain(ELFMan Man)
	{
		switch (Man)
		{
		case ELFMan::Teague:
			return TEXT("It's for school. That's all Pa wants it for. Don't tell.");
		case ELFMan::Pike:
			return TEXT("Odell's on the rail gang, like I said. If you ride out that way, tell him the lamp's lit.");
		case ELFMan::Marrow:
			return TEXT("It's on the board. His brother's gun, never fired. I have nothing to add to it.");
		case ELFMan::Reese:
			return TEXT("Wet buckets, locked chain. Jubal Reese, nights. I never saw a thing.");
		}
		return TEXT("");
	}

	void BrayBefore(const FLFNightRecord& Record, FLFTalk& Out)
	{
		const TCHAR* Speaker = LFStory::TownspersonName(ELFTownsperson::Bray);
		if (Record.Phase == ELFPhase::Arrive)
		{
			Say(Out.Lines, Speaker, TEXT("You're the gun I wired for. Haldane. Good."));
			Say(Out.Lines, Speaker, TEXT("My brother Teague has put a chain on the town well. He sells us our own water by the cup."));
			Say(Out.Lines, Speaker, TEXT("He comes aboard at dark with three hired men. I want him stopped. That's the job."));
			Say(Out.Lines, Speaker, TEXT("That's his boy at the end of the bar. Nat. Mind what you say in front of him."));
			Out.bGivesJob = true;
		}
		else
		{
			Say(Out.Lines, Speaker, TEXT("Teague comes at dark, him and his three. He's my brother and I still want him stopped."));
			Say(Out.Lines, Speaker, TEXT("Walk the town first, if you like. People here know those men better than you do."));
			Say(Out.Lines, Speaker, TEXT("Tell me when you're ready."));
			Out.bOffersReady = true;
		}
	}

	void SecretHolderBefore(ELFTownsperson Who, const FLFNightRecord& Record, FLFTalk& Out)
	{
		const TCHAR* Speaker = LFStory::TownspersonName(Who);
		const ELFMan Man = LFStory::ManOf(Who);

		if (Record.Phase == ELFPhase::Arrive)
		{
			Say(Out.Lines, Speaker, ArrivalGreeting(Who));
		}

		if (!Record.bSecretKnown[LFIndex(Man)])
		{
			Say(Out.Lines, Speaker, SecretTold(Man));
			Out.bGivesSecret = true;
			Out.Secret = Man;
		}
		else
		{
			Say(Out.Lines, Speaker, SecretAgain(Man));
		}
	}

	// --- The town after the fight --------------------------------------------
	//
	// Each of these depends only on the speaker's own man. None of them may use a word that
	// belongs to one of the other three (see the note at the top of the file).

	void BrayAfter(const FLFNightRecord& Record, TArray<FLFSpeech>& Lines)
	{
		const TCHAR* Speaker = LFStory::TownspersonName(ELFTownsperson::Bray);
		switch (AfterStateOf(Record, ELFMan::Teague))
		{
		case EAfter::Here:
			Say(Lines, Speaker, TEXT("He's behind my bar with his hands flat on the wood. My brother, and breathing."));
			Say(Lines, Speaker, TEXT("The chain's off the well. I asked you to stop him, and he's stopped."));
			break;
		case EAfter::Returned:
			Say(Lines, Speaker, TEXT("My brother's behind the bar with me. He hasn't touched his glass, and he watches the door."));
			Say(Lines, Speaker, TEXT("The chain's off the well. Whatever passed between you two on my deck, the job's done."));
			break;
		case EAfter::Forgotten:
			// She never had one. A hole, not a new story: the trouble and the chain stay, and whose they were is gone.
			// She says nothing about being alone: that would be remarking on the hole.
			if (Record.MenForgotten() >= LFManCount)
			{
				Say(Lines, Speaker, TEXT("There was trouble on my deck tonight. Now there isn't, and the chain's off the well."));
			}
			else
			{
				Say(Lines, Speaker, TEXT("It's done. The deck's quiet, the gangway's clear, and the chain's off the well."));
			}
			Say(Lines, Speaker, TEXT("You have my thanks. Nat's at the bar yet. Somebody will be along for the child."));
			break;
		}
	}

	void NatAfter(const FLFNightRecord& Record, TArray<FLFSpeech>& Lines)
	{
		const TCHAR* Speaker = LFStory::TownspersonName(ELFTownsperson::Nat);
		switch (AfterStateOf(Record, ELFMan::Teague))
		{
		case EAfter::Here:
			Say(Lines, Speaker, TEXT("Pa came in off the deck without his gun. He says I'm not going away just yet. I don't mind."));
			break;
		case EAfter::Returned:
			Say(Lines, Speaker, TEXT("Pa's here. He keeps looking over at me and he won't sit down. He asked which way you went."));
			break;
		case EAfter::Forgotten:
			Say(Lines, Speaker, TEXT("I'm waiting to be collected. Somebody's coming for me. I can't say who."));
			break;
		}
	}

	void HesterAfter(const FLFNightRecord& Record, TArray<FLFSpeech>& Lines)
	{
		const TCHAR* Speaker = LFStory::TownspersonName(ELFTownsperson::Hester);
		switch (AfterStateOf(Record, ELFMan::Pike))
		{
		case EAfter::Here:
			Say(Lines, Speaker, TEXT("Odell's home. He walked in after dark with dust to his knees. The railroad let him go early, he says."));
			break;
		case EAfter::Returned:
			Say(Lines, Speaker, TEXT("Odell's home. He sits where he can see the road, and he won't take his cap off. He says he knows you from the rail camp."));
			break;
		case EAfter::Forgotten:
			Say(Lines, Speaker, TEXT("I light it every evening and set it in the window. I couldn't tell you why. It's a good lamp."));
			break;
		}
	}

	void InesAfter(const FLFNightRecord& Record, TArray<FLFSpeech>& Lines)
	{
		const TCHAR* Speaker = LFStory::TownspersonName(ELFTownsperson::Ines);
		switch (AfterStateOf(Record, ELFMan::Marrow))
		{
		case EAfter::Here:
			Say(Lines, Speaker, TEXT("Mr. Marrow is standing at my counter. He asked what it costs to wire home. I told him the rate hasn't changed."));
			break;
		case EAfter::Returned:
			Say(Lines, Speaker, TEXT("Mr. Marrow is standing at my counter. He hasn't sent anything. He watches the street, and he asked me your name."));
			break;
		case EAfter::Forgotten:
			// She has nothing on file and does not go looking: no "that name", nothing that points at the gap.
			Say(Lines, Speaker, TEXT("Nothing sent tonight, and nothing received. There's a blank form on the board, if you want to wire anyone."));
			break;
		}
	}

	void TobiahAfter(const FLFNightRecord& Record, TArray<FLFSpeech>& Lines)
	{
		const TCHAR* Speaker = LFStory::TownspersonName(ELFTownsperson::Tobiah);
		switch (AfterStateOf(Record, ELFMan::Reese))
		{
		case EAfter::Here:
			Say(Lines, Speaker, TEXT("Chain's off. Jubal's been drawing water since he came down off that boat, and nobody's told him to stop."));
			break;
		case EAfter::Returned:
			Say(Lines, Speaker, TEXT("Chain's off. Jubal has filled every bucket twice over. He keeps looking up the street, and he asked after you."));
			break;
		case EAfter::Forgotten:
			// True with the chain lying off the well: nobody carried water while it was on.
			Say(Lines, Speaker, TEXT("Chain's off. Nobody carried a drop while it was on. Look at the buckets: dry as the lake."));
			break;
		}
	}

	// --- The laundromat ------------------------------------------------------

	FString MachineLine(const FLFNightRecord& Record, ELFMan Man)
	{
		if (Record.IsReturned(Man))
		{
			return FString(TEXT("The machine has stopped. The drum is empty."));
		}
		if (Record.IsForgotten(Man))
		{
			return FString::Printf(TEXT("The machine is turning. Behind the glass, going round: %s."), LFStory::MachineItem(Man));
		}
		return FString(TEXT("The machine is turning. The drum is empty."));
	}

	// --- The Operator's facts ------------------------------------------------

	/**
	 * A learned secret, and who told it, as one fact. In the past tense, as something that was told:
	 * it has to stay true once the man is dead and his teller has forgotten him. Hester, Ines and Tobiah are given by what they
	 * are and not by name: she may not name them while their man is alive, so she is not handed the names.
	 */
	const TCHAR* SecretLearnedFact(ELFMan Man)
	{
		switch (Man)
		{
		case ELFMan::Teague:
			return TEXT("Nat told the caller Teague's secret: he took the well to pay for Nat's way out of town.");
		case ELFMan::Pike:
			return TEXT("Odell Pike's mother told the caller his secret: she thought he laid rail, and he sent his pay home to her.");
		case ELFMan::Marrow:
			return TEXT("The telegraph clerk told the caller Wick Marrow's secret: the gun was his brother's, and he had never fired it.");
		case ELFMan::Reese:
			return TEXT("The old well-keeper told the caller Jubal Reese's secret: he carried water to the houses at night, after the other hired men were asleep.");
		}
		return TEXT("");
	}

	/** What the town has done about a man it has forgotten, for the Operator's facts. */
	const TCHAR* TownCorrectionFact(ELFMan Man)
	{
		switch (Man)
		{
		case ELFMan::Teague:
			return TEXT("Captain Bray no longer knows she had a brother, and Nat sits at her bar waiting to be collected and cannot say by whom.");
		case ELFMan::Pike:
			return TEXT("His mother still lights the lamp in her window and cannot say why.");
		case ELFMan::Marrow:
			return TEXT("The telegraph clerk has a blank form pinned to her board and no record of his name.");
		case ELFMan::Reese:
			return TEXT("The buckets by the well are dry, and the old well-keeper says nobody carried water while the chain was on.");
		}
		return TEXT("");
	}

	FString FateFact(const FLFNightRecord& Record, ELFMan Man)
	{
		const TCHAR* Name = LFStory::ManName(Man);
		if (Record.IsReturned(Man))
		{
			return FString::Printf(TEXT("%s was killed tonight. The caller traded a cartridge for him, and he is in town again."), Name);
		}
		if (Record.IsDead(Man))
		{
			return FString::Printf(TEXT("%s is dead. The town has forgotten him. %s"), Name, TownCorrectionFact(Man));
		}
		switch (Record.Fate[LFIndex(Man)])
		{
		case ELFManFate::BackedDown:
			return FString::Printf(TEXT("%s walked off the deck alive after the caller named his secret."), Name);
		case ELFManFate::Disarmed:
			return FString::Printf(TEXT("%s walked off the deck alive after the caller shot the gun out of his hand."), Name);
		case ELFManFate::Standing:
		case ELFManFate::Dead:
			break;
		}
		if (BeforeFight(Record))
		{
			return FString::Printf(TEXT("%s is alive. He has not come up the gangway yet."), Name);
		}
		return FString::Printf(TEXT("%s is alive and still standing on the deck."), Name);
	}
}

namespace LFStory
{
	FString RehearsalPrompt(const FLFNightRecord& Night, bool bWindow)
	{
		const ELFMan Man = bWindow ? ELFMan::Pike : ELFMan::Marrow;
		const TCHAR* Cue = Night.IsForgotten(Man) ? TEXT("1 Spared    2 Returned    [3 Forgotten]")
			: Night.IsReturned(Man) ? TEXT("1 Spared    [2 Returned]    3 Forgotten")
			: TEXT("[1 Spared]    2 Returned    3 Forgotten");
		return FString::Printf(TEXT("Talk    ·    %s    ·    4 %s    ·    Move to explore"), Cue, bWindow ? TEXT("Office") : TEXT("Window"));
	}

	// --- Names ---------------------------------------------------------------

	const TCHAR* ManName(ELFMan Man)
	{
		switch (Man)
		{
		case ELFMan::Teague: return TEXT("Teague");
		case ELFMan::Pike: return TEXT("Odell Pike");
		case ELFMan::Marrow: return TEXT("Wick Marrow");
		case ELFMan::Reese: return TEXT("Jubal Reese");
		}
		return TEXT("");
	}

	const TCHAR* ManFirstName(ELFMan Man)
	{
		switch (Man)
		{
		case ELFMan::Teague: return TEXT("Teague");
		case ELFMan::Pike: return TEXT("Odell");
		case ELFMan::Marrow: return TEXT("Wick");
		case ELFMan::Reese: return TEXT("Jubal");
		}
		return TEXT("");
	}

	const TCHAR* TownspersonName(ELFTownsperson Who)
	{
		switch (Who)
		{
		case ELFTownsperson::Bray: return TEXT("Captain Bray");
		case ELFTownsperson::Nat: return TEXT("Nat");
		case ELFTownsperson::Hester: return TEXT("Hester Pike");
		case ELFTownsperson::Ines: return TEXT("Ines Calder");
		case ELFTownsperson::Tobiah: return TEXT("Tobiah");
		}
		return TEXT("");
	}

	ELFTownsperson SecretHolder(ELFMan Man)
	{
		switch (Man)
		{
		case ELFMan::Teague: return ELFTownsperson::Nat;
		case ELFMan::Pike: return ELFTownsperson::Hester;
		case ELFMan::Marrow: return ELFTownsperson::Ines;
		case ELFMan::Reese: return ELFTownsperson::Tobiah;
		}
		return ELFTownsperson::Nat;
	}

	ELFTownsperson PersonOf(ELFMan Man)
	{
		switch (Man)
		{
		case ELFMan::Teague: return ELFTownsperson::Bray;
		case ELFMan::Pike: return ELFTownsperson::Hester;
		case ELFMan::Marrow: return ELFTownsperson::Ines;
		case ELFMan::Reese: return ELFTownsperson::Tobiah;
		}
		return ELFTownsperson::Bray;
	}

	ELFMan ManOf(ELFTownsperson Who)
	{
		switch (Who)
		{
		case ELFTownsperson::Bray: return ELFMan::Teague;
		case ELFTownsperson::Nat: return ELFMan::Teague;
		case ELFTownsperson::Hester: return ELFMan::Pike;
		case ELFTownsperson::Ines: return ELFMan::Marrow;
		case ELFTownsperson::Tobiah: return ELFMan::Reese;
		}
		return ELFMan::Teague;
	}

	// --- The town ------------------------------------------------------------

	FString PikeHand(const FLFNightRecord& Record)
	{
		if (Record.Phase != ELFPhase::Fight || Record.IsDead(ELFMan::Pike)) return {};
		return Record.bSecretKnown[LFIndex(ELFMan::Pike)] ? TEXT("Odell’s hand") : TEXT("Gun hand");
	}

	FString PikeAside(const FLFNightRecord& Record)
	{
		if (Record.bHeardPikeAside || !LFStoryPrivate::BeforeFight(Record) || Record.IsForgotten(ELFMan::Pike)) return {};
		return TEXT("Hester  —  Never had to tell him twice about a cap indoors.");
	}

	FLFTalk Talk(ELFTownsperson Who, const FLFNightRecord& Record)
	{
		FLFTalk Out;

		if (LFStoryPrivate::BeforeFight(Record))
		{
			if (Who == ELFTownsperson::Bray)
			{
				LFStoryPrivate::BrayBefore(Record, Out);
			}
			else
			{
				LFStoryPrivate::SecretHolderBefore(Who, Record, Out);
			}
		}
		else if (LFStoryPrivate::AfterFight(Record))
		{
			switch (Who)
			{
			case ELFTownsperson::Bray:
				LFStoryPrivate::BrayAfter(Record, Out.Lines);
				break;
			case ELFTownsperson::Nat:
				LFStoryPrivate::NatAfter(Record, Out.Lines);
				break;
			case ELFTownsperson::Hester:
				LFStoryPrivate::HesterAfter(Record, Out.Lines);
				break;
			case ELFTownsperson::Ines:
				LFStoryPrivate::InesAfter(Record, Out.Lines);
				break;
			case ELFTownsperson::Tobiah:
				LFStoryPrivate::TobiahAfter(Record, Out.Lines);
				break;
			}
		}
		// During the fight nobody can be reached: no lines.

		return Out;
	}

	TArray<FLFSpeech> TalkToMan(ELFMan Man, const FLFNightRecord& Record)
	{
		TArray<FLFSpeech> Lines;
		if (!Record.IsHere(Man))
		{
			return Lines;
		}

		const TCHAR* Speaker = ManName(Man);
		const bool bReturned = Record.IsReturned(Man);

		// No man's line mentions another of the four, or uses a word that belongs to one of them.
		switch (Man)
		{
		case ELFMan::Teague:
			if (bReturned)
			{
				LFStoryPrivate::Say(Lines, Speaker, TEXT("I remember the deck. I remember your face, and how still you went. Stay where I can see you."));
			}
			else
			{
				LFStoryPrivate::Say(Lines, Speaker, TEXT("I walked off that deck with my hands empty. You let me. Nat stays in Low Ferry a while longer, then."));
			}
			break;
		case ELFMan::Pike:
			if (bReturned)
			{
				LFStoryPrivate::Say(Lines, Speaker, TEXT("I remember the deck, and I remember your face. Ma says I'm quieter than I was. Don't tell her why."));
			}
			else
			{
				LFStoryPrivate::Say(Lines, Speaker, TEXT("Ma thinks I walked in from the railhead, so that's where I walked in from. I left the gun up on the deck. Leave it there."));
			}
			break;
		case ELFMan::Marrow:
			if (bReturned)
			{
				LFStoryPrivate::Say(Lines, Speaker, TEXT("I remember the deck, and your face at the far end of it. I never did fire. I keep coming round to that."));
			}
			else
			{
				LFStoryPrivate::Say(Lines, Speaker, TEXT("The gun's lying on the deck where it fell. I never fired it, and now I don't have to. I've asked the clerk what a wire home costs."));
			}
			break;
		case ELFMan::Reese:
			if (bReturned)
			{
				LFStoryPrivate::Say(Lines, Speaker, TEXT("I remember the deck. I remember your face. I'd sooner carry water than talk about it."));
			}
			else
			{
				LFStoryPrivate::Say(Lines, Speaker, TEXT("Chain's off, so I carry the water in the open now. Feels strange, with people looking. The old man knew all along."));
			}
			break;
		}
		return Lines;
	}

	TArray<FLFSpeech> Read(ELFReadable What, const FLFNightRecord& Record)
	{
		TArray<FLFSpeech> Lines;

		switch (What)
		{
		case ELFReadable::PopulationSign:
			LFStoryPrivate::Narrate(Lines, FString::Printf(TEXT("A board on two posts at the edge of town: LOW FERRY, POP. %d. The paint is old, and all of one age."), Record.Population()));
			break;

		case ELFReadable::FamilyPhotograph:
			LFStoryPrivate::Narrate(Lines, TEXT("A photograph in a tin frame, behind the bar."));
			if (Record.IsForgotten(ELFMan::Teague))
			{
				LFStoryPrivate::Narrate(Lines, TEXT("Two people at the ferry rail: the Captain and Nat, small, standing close. The frame fits the two of them."));
			}
			else
			{
				LFStoryPrivate::Narrate(Lines, TEXT("Three people at the ferry rail: the Captain, a man with her jaw, and Nat, small, in front of them."));
			}
			break;

		case ELFReadable::Logbook:
			LFStoryPrivate::Narrate(Lines, TEXT("The Captain's logbook lies open on the bar. The page is headed \"Evening watch\"."));
			if (Record.IsForgotten(ELFMan::Teague))
			{
				LFStoryPrivate::Narrate(Lines, TEXT("The first line is blank. The second reads: \"Town short of water.\""));
			}
			else
			{
				LFStoryPrivate::Narrate(Lines, TEXT("The first reads: \"Teague has put a chain on the well.\" The second: \"Town short of water.\""));
			}
			break;

		case ELFReadable::PikePhotograph:
			if (Record.IsForgotten(ELFMan::Pike))
			{
				LFStoryPrivate::Narrate(Lines, TEXT("A photograph on the shelf by the window. Hester Pike in her good dress, alone, in the middle of the frame."));
			}
			else
			{
				LFStoryPrivate::Narrate(Lines, TEXT("A photograph on the shelf by the window. Hester Pike in her good dress, and beside her a young man in work clothes, his cap in his hand."));
			}
			break;

		case ELFReadable::PikeLamp:
			// The same whoever is forgotten: she still lights it.
			LFStoryPrivate::Narrate(Lines, TEXT("A lamp in the front window, trimmed and lit. It is set where it can be seen from the road."));
			break;

		case ELFReadable::WireBoard:
			if (Record.IsForgotten(ELFMan::Marrow))
			{
				LFStoryPrivate::Narrate(Lines, TEXT("A board of pinned forms behind the counter. One near the middle is blank, and pinned as carefully as the rest."));
			}
			else
			{
				LFStoryPrivate::Narrate(Lines, TEXT("A board of pinned forms behind the counter. One near the middle is filled in: a wire sent home in the spring, eleven words, the sender's name at the foot."));
			}
			break;

		case ELFReadable::WellBuckets:
			if (Record.IsForgotten(ELFMan::Reese))
			{
				LFStoryPrivate::Narrate(Lines, TEXT("Buckets in a row beside the well. Dry to the bottom, with dust in them."));
			}
			else
			{
				LFStoryPrivate::Narrate(Lines, TEXT("Buckets in a row beside the well. The bottoms are dark and wet, and a line of drips runs off toward the houses."));
			}
			break;

		case ELFReadable::Well:
			if (Record.FightOver())
			{
				LFStoryPrivate::Narrate(Lines, TEXT("The town well. The chain lies off it, heaped in the dust."));
			}
			else
			{
				LFStoryPrivate::Narrate(Lines, TEXT("The town well. A chain is run through the windlass and locked. Nobody is drawing water."));
			}
			break;

		case ELFReadable::LaidTable:
			if (Record.OtherLineTaken())
			{
				LFStoryPrivate::Narrate(Lines, TEXT("The window is lit. Someone is standing in it, looking down the street."));
				LFStoryPrivate::Narrate(Lines, TEXT("Behind them the table is laid for supper. The door is shut."));
			}
			else
			{
				LFStoryPrivate::Narrate(Lines, TEXT("Through the window: a table laid for supper, a chair pulled out, a dish under a cloth. Nobody is home."));
			}
			break;

		case ELFReadable::ClosetDoor:
			if (Record.DoorsOpen())
			{
				LFStoryPrivate::Narrate(Lines, TEXT("The closet stands open on a long white room there is no space for."));
			}
			else
			{
				LFStoryPrivate::Narrate(Lines, TEXT("A closet behind the counter. Shelves of blank forms, a tin of lamp oil, and a back wall."));
			}
			break;

		case ELFReadable::TicketHutDoor:
			if (Record.DoorsOpen())
			{
				LFStoryPrivate::Narrate(Lines, TEXT("The chain is off the ticket hut and the door stands ajar. Dusk light shows in the gap, though it is night."));
			}
			else
			{
				LFStoryPrivate::Narrate(Lines, TEXT("The ticket hut at the landing. The door is chained shut. It doesn't give."));
			}
			break;

		case ELFReadable::MachineTeague:
			LFStoryPrivate::Narrate(Lines, LFStoryPrivate::MachineLine(Record, ELFMan::Teague));
			break;
		case ELFReadable::MachinePike:
			LFStoryPrivate::Narrate(Lines, LFStoryPrivate::MachineLine(Record, ELFMan::Pike));
			break;
		case ELFReadable::MachineMarrow:
			LFStoryPrivate::Narrate(Lines, LFStoryPrivate::MachineLine(Record, ELFMan::Marrow));
			break;
		case ELFReadable::MachineReese:
			LFStoryPrivate::Narrate(Lines, LFStoryPrivate::MachineLine(Record, ELFMan::Reese));
			break;
		}

		return Lines;
	}

	FString WorldText(ELFReadable What, const FLFNightRecord& Record)
	{
		if (What == ELFReadable::PopulationSign)
		{
			return FString::Printf(TEXT("LOW FERRY\nPOP. %d"), Record.Population());
		}
		return FString();
	}

	FString ShotReadout(const FLFNightRecord& Record, const FLFShotPlan& Plan, bool bAssisted, bool bLost)
	{
		if (Record.LiveRounds() == 0) return TEXT("Empty cylinder");
		if (bLost) return TEXT("Line lost   ·   Aim again");
		if (!Plan.bValid) return TEXT("Bend blocked   ·   Release Shift");

		FString Line;
		auto Add = [&Line](const TCHAR* Words)
		{
			if (!Line.IsEmpty()) Line += TEXT("   ·   ");
			Line += Words;
		};

		if (Plan.bBent) Add(TEXT("Bend"));
		else if (bAssisted) Add(TEXT("Assisted bank"));
		for (const ELFProp Prop : Plan.Touched)
		{
			switch (Prop)
			{
			case ELFProp::Bell:        Add(TEXT("Bell")); break;
			case ELFProp::Winch:       Add(TEXT("Winch")); break;
			case ELFProp::AnchorChain: Add(TEXT("Chain")); break;
			case ELFProp::Lamp:        Add(TEXT("Lamp")); break;
			case ELFProp::Wheelhouse:  Add(TEXT("Wheelhouse")); break;
			case ELFProp::Cover:       Add(TEXT("Cover")); break;
			case ELFProp::Deck:        Add(TEXT("Deck")); break;
			default: break;
			}
		}
		if ((Plan.bThroughLamp && !Record.bLampOut) || (Plan.bHitsWinch && !Record.bWinchTripped))
		{
			Add(TEXT("Warning"));
		}
		if (Plan.End == ELFShotEnd::Killed || Plan.End == ELFShotEnd::Disarmed)
		{
			const bool bKnown = LFIsManIndex(Plan.Man) && Record.bSecretKnown[Plan.Man] && !Record.IsForgotten(LFManAt(Plan.Man));
			if (Plan.End == ELFShotEnd::Disarmed) Add(TEXT("Disarm"));
			else Add(bKnown ? TEXT("Kill") : TEXT("Lethal hit"));
			if (bKnown)
			{
				Line += TEXT(" ");
				Line += ManFirstName(LFManAt(Plan.Man));
			}
		}
		else if (Line.IsEmpty() || (Plan.Bounces > 0 && !(Plan.bThroughLamp && !Record.bLampOut) && !(Plan.bHitsWinch && !Record.bWinchTripped)))
		{
			Add(TEXT("No hit"));
		}
		return Line;
	}

	FString WarningHint(const FLFNightRecord& Record)
	{
		if (Record.bLampOut && Record.bWinchTripped) return TEXT("Both warnings spent. Aim for a drawing hand to disarm.");
		if (Record.bLampOut) return TEXT("Hit the winch to rattle the men.");
		if (Record.bWinchTripped) return TEXT("Break the lamp to rattle the men.");
		return TEXT("Break the lamp or hit the winch to rattle the men.");
	}

	FString ScreenLine(ELFScreenLine Line)
	{
		switch (Line)
		{
		case ELFScreenLine::Arrival:
			return FString(TEXT("Five rounds. One chamber empty, with no casing in it. You can't remember who it was for.\nE to talk or look. V to change camera. Esc for controls."));
		case ELFScreenLine::FightHowToStill:
			return FString(TEXT("Stop and hold Right Mouse or Q to go still. You rise from cover for one breath."));
		case ELFScreenLine::FightHowToFire:
			return FString(TEXT("Left Mouse or Space to fire. Hold Shift to bend the line to a man you know. F to call out a rattled man: the lamp or the winch rattles them."));
		case ELFScreenLine::FightCallNotRattled:
			return FString(TEXT("He hears it and holds. He isn't rattled."));
		case ELFScreenLine::CallHintNotRattled:
			return FString(TEXT("not rattled"));
		case ELFScreenLine::CallHintNotKnown:
			return FString(TEXT("you don't know him"));
		case ELFScreenLine::LampOut:
			return FString(TEXT("The lamp is out."));
		case ELFScreenLine::FightRestartHit:
			// The count comes from the tuning: one more hit than can be survived.
			return FString::Printf(TEXT("The %s one puts you down. Again, from the first step onto the deck."), LFStoryPrivate::OrdinalWord(LFTuning::HitsSurvived + 1));
		case ELFScreenLine::FightRestartStuck:
			return FString(TEXT("No rounds, and nobody left to talk down. Again, from the first step onto the deck."));
		case ELFScreenLine::PhoneRinging:
			return FString(TEXT("A telephone is ringing somewhere up the street."));
		case ELFScreenLine::Laundromat:
			return FString(TEXT("A long white room. Four machines. A payphone on the wall."));
		case ELFScreenLine::GangwayBarred:
			return FString(TEXT("The gangway is barred. Nobody leaves the deck until it's finished."));
		case ELFScreenLine::GunHolstered:
			return FString(TEXT("The gun stays holstered here."));
		case ELFScreenLine::WalkedOffTheEdge:
			return FString(TEXT("The lakebed runs out into the dark. You turn back for the lights of town."));
		case ELFScreenLine::LineDead:
			return FString(TEXT("The line is dead."));
		case ELFScreenLine::OperatorWaiting:
			return FString(TEXT("The line crackles."));
		case ELFScreenLine::ReadyQuestion:
			return FString(TEXT("Tell the Captain you're ready? The men come at dark."));
		case ELFScreenLine::ReadyYes:
			return FString(TEXT("I'm ready."));
		case ELFScreenLine::ReadyNo:
			return FString(TEXT("Not yet."));
		case ELFScreenLine::CardStepThrough:
			return FString(TEXT("Step through"));
		case ELFScreenLine::CardNotYet:
			return FString(TEXT("Not yet"));
		}
		return FString();
	}

	// --- Lines and prompts that name a man ------------------------------------
	//
	// Each names the man only while the town still knows him.

	FString TalkPrompt(ELFTownsperson Who)
	{
		return FString::Printf(TEXT("Talk to %s"), TownspersonName(Who));
	}

	FString TalkToManPrompt(ELFMan Man, const FLFNightRecord& Record)
	{
		if (Record.IsForgotten(Man))
		{
			return FString(TEXT("Talk"));
		}
		return FString::Printf(TEXT("Talk to %s"), ManName(Man));
	}

	FString SecretLearnedLine(ELFMan Man, const FLFNightRecord& Record)
	{
		if (Record.IsForgotten(Man))
		{
			return FString(TEXT("You know something now."));
		}
		return FString::Printf(TEXT("You know something about %s now."), ManFirstName(Man));
	}

	FString ManBacksDownLine(ELFMan Man, const FLFNightRecord& Record)
	{
		if (Record.IsForgotten(Man))
		{
			return FString(TEXT("He drops his gun and walks."));
		}
		return FString::Printf(TEXT("%s drops his gun and walks."), ManName(Man));
	}

	FString ManDisarmedLine(ELFMan Man, const FLFNightRecord& Record)
	{
		if (Record.IsForgotten(Man))
		{
			return FString(TEXT("The gun is out of his hand."));
		}
		return FString::Printf(TEXT("The gun is out of %s's hand."), ManFirstName(Man));
	}

	const TCHAR* CallOut(ELFMan Man)
	{
		switch (Man)
		{
		case ELFMan::Teague: return TEXT("Nat told me what the well is for.");
		case ELFMan::Pike: return TEXT("Your mother thinks you lay rail, Odell.");
		case ELFMan::Marrow: return TEXT("That's your brother's gun, Wick. You've never fired it.");
		case ELFMan::Reese: return TEXT("I know who carries the water at night, Jubal.");
		}
		return TEXT("");
	}

	// --- The gun -------------------------------------------------------------

	FString CasingName(int32 Chamber, const FLFNightRecord& Record)
	{
		if (Chamber < 0 || Chamber >= LFChamberCount)
		{
			return FString();
		}
		if (Record.Chambers[Chamber] != ELFChamber::Spent)
		{
			return FString();
		}
		const int32 Man = Record.CasingMan[Chamber];
		if (!LFIsManIndex(Man))
		{
			return FString();
		}
		return FString(ManFirstName(LFManAt(Man))).ToUpper();
	}

	// --- The laundromat ------------------------------------------------------

	const TCHAR* MachineItem(ELFMan Man)
	{
		switch (Man)
		{
		case ELFMan::Teague: return TEXT("Teague's coat");
		case ELFMan::Pike: return TEXT("Odell's cap");
		case ELFMan::Marrow: return TEXT("Wick's gun belt");
		case ELFMan::Reese: return TEXT("Jubal's bucket");
		}
		return TEXT("");
	}

	// --- The Operator's written lines ----------------------------------------

	FString OperatorOpening()
	{
		return FString(TEXT("Low Ferry exchange. You took your time."));
	}

	FString OperatorAsk(const FLFNightRecord& Record, int32 Variant)
	{
		const int32 VariantCount = 4;
		const int32 Which = ((Variant % VariantCount) + VariantCount) % VariantCount;
		if (Which == 0)
		{
			return FString(TEXT("I connect people. Lately I mostly keep the ones nobody asks for. Who are you calling about?"));
		}

		const TArray<ELFMan> Dead = LFStoryPrivate::DeadMen(Record);

		if (Dead.Num() == 0)
		{
			// Nobody died: turn the caller to the missing sixth round.
			if (Which == 1)
			{
				return FString(TEXT("Nobody went on my board tonight. So tell me about the chamber that was empty before you came."));
			}
			if (Which == 2)
			{
				return FString(TEXT("It's late. We can talk around it, or we can talk about the round you can't remember firing."));
			}
			return FString(TEXT("There's no casing in that chamber. Somebody stood where that round went. Who?"));
		}

		if (Dead.Num() == 1)
		{
			if (Which == 1)
			{
				return FString::Printf(TEXT("It's late. We can talk around it, or we can talk about %s."), ManName(Dead[0]));
			}
			if (Which == 2)
			{
				return FString(TEXT("You went still up there, and then you let go. Tell me why."));
			}
			return FString(TEXT("You still have his casing. Read me the name on it."));
		}

		if (Which == 1)
		{
			return FString(TEXT("It's late. We can talk around it, or we can talk about the men on my board."));
		}
		if (Which == 2)
		{
			return FString(TEXT("You went still up there, and then you let go. Tell me why."));
		}
		return FString(TEXT("You still have their casings. Read me a name."));
	}

	FString OperatorChallenge(const FLFNightRecord& Record, int32 Variant)
	{
		const TArray<ELFMan> Dead = LFStoryPrivate::DeadMen(Record);

		if (Dead.Num() == 0)
		{
			// Nobody died: she challenges the empty sixth chamber.
			const int32 VariantCount = 3;
			const int32 Which = ((Variant % VariantCount) + VariantCount) % VariantCount;
			if (Which == 0)
			{
				return LFStoryPrivate::ChallengeRounds(Record);
			}
			if (Which == 1)
			{
				return FString(TEXT("Nobody died on that deck tonight. But the gun was a round short before you ever climbed the gangway. Who was that one for?"));
			}
			return FString(TEXT("There's a line lit on my board that has nothing to do with tonight. Same gun. Tell me about the chamber with no casing in it."));
		}

		// The rounds first, then each dead man's secret, then what the town has done about each.
		const int32 DeadCount = Dead.Num();
		const int32 VariantCount = 1 + 2 * DeadCount;
		const int32 Which = ((Variant % VariantCount) + VariantCount) % VariantCount;
		if (Which == 0)
		{
			return LFStoryPrivate::ChallengeRounds(Record);
		}

		const int32 Slot = Which - 1;
		const ELFMan Man = Dead[Slot % DeadCount];
		const bool bAboutTheTown = Slot >= DeadCount;
		if (bAboutTheTown && Record.IsForgotten(Man))
		{
			return LFStoryPrivate::ChallengeTown(Man);
		}
		return LFStoryPrivate::ChallengeSecret(Record, Man);
	}

	FString OperatorOffer(const FLFNightRecord& Record)
	{
		const int32 Live = Record.LiveRounds();
		if (Live <= 0)
		{
			// Nothing to offer. Say the true thing instead.
			return OperatorNoRounds(Record);
		}

		// Three short beats with a line break between them: the price, who is on offer, the other line.
		FString Offer = TEXT("One cartridge in the slot, one name. ");
		if (Live == 1)
		{
			Offer += TEXT("You have one, and one is what it costs.");
		}
		else
		{
			Offer += FString::Printf(TEXT("You have %s, but I only sell the one."), LFStoryPrivate::NumberWord(Live));
		}

		// Who is on offer: every man on her board, which is every man the record lists for trade.
		TArray<FString> Names;
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			if (Record.IsForgotten(LFManAt(Index)))
			{
				Names.Add(ManName(LFManAt(Index)));
			}
		}

		if (Names.Num() == 0)
		{
			Offer += TEXT("\nYou sent me nobody tonight.\nBut there's another line lit on my board, and it's been lit a long time. Same gun. You walked past the house tonight.");
		}
		else if (Names.Num() == 1)
		{
			Offer += FString::Printf(TEXT("\nYou can have %s. He'll remember the deck, and he'll remember your face.\nOr there's another line lit on my board, and it's been lit longer than his. Same gun. You walked past the house tonight."), *Names[0]);
		}
		else
		{
			Offer += FString::Printf(TEXT("\nYou can have %s. Whoever you choose will remember the deck, and he'll remember your face.\nOr there's another line lit on my board, and it's been lit longer than theirs. Same gun. You walked past the house tonight."), *LFStoryPrivate::JoinList(Names, TEXT(" or ")));
		}
		return Offer;
	}

	FString OperatorNoRounds(const FLFNightRecord& Record)
	{
		FString Line = TEXT("One cartridge in the slot, one name. You have none, so there's nothing to put in. ");

		TArray<ELFMan> Kept;
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			if (Record.IsForgotten(LFManAt(Index)))
			{
				Kept.Add(LFManAt(Index));
			}
		}

		if (Kept.Num() == 0)
		{
			Line += TEXT("The line on my board stays lit. ");
		}
		else if (Kept.Num() == 1)
		{
			Line += FString::Printf(TEXT("%s stays on my board. "), ManName(Kept[0]));
		}
		else
		{
			Line += TEXT("They stay on my board. ");
		}

		Line += TEXT("The town stays as you made it.");
		return Line;
	}

	FString OperatorStillHere()
	{
		return FString(TEXT("Still here. Same price."));
	}

	FString OperatorStillHereNoPrice()
	{
		return FString(TEXT("Still here."));
	}

	FString OperatorTakeYourTime()
	{
		return FString(TEXT("Take your time."));
	}

	FString OperatorLast(ELFReturned Who)
	{
		switch (Who)
		{
		case ELFReturned::Nobody:
			return FString(TEXT("Then keep your rounds. I'll keep the names. The town stays as you made it."));
		case ELFReturned::Teague:
			return FString(TEXT("Connecting you. Walk back slowly. He's awake."));
		case ELFReturned::Pike:
			return FString(TEXT("Connecting you. Walk back past his mother's window. He's home."));
		case ELFReturned::Marrow:
			return FString(TEXT("Connecting you. Keep your hands where he can see them. He's awake."));
		case ELFReturned::Reese:
			return FString(TEXT("Connecting you. Walk back by the well. He's drawing water."));
		case ELFReturned::OtherLine:
			return FString(TEXT("Connecting you. They've kept your supper warm."));
		}
		return FString();
	}

	FString CallOpeningNarration(bool bPickedUpAgain)
	{
		if (bPickedUpAgain)
		{
			return FString(TEXT("The payphone is ringing again. Haldane picks up."));
		}
		return FString(TEXT("The payphone rings. Haldane picks up."));
	}

	FString TradeOptionLabel(ELFReturned Who)
	{
		if (LFReturnedIsMan(Who))
		{
			return FString(ManName(LFReturnedMan(Who)));
		}
		if (Who == ELFReturned::OtherLine)
		{
			return FString(TEXT("The other line"));
		}
		return FString(TEXT("Keep your rounds"));
	}

	TArray<FString> NightFacts(const FLFNightRecord& Record)
	{
		TArray<FString> Facts;

		// Who is who. No counts here: she may only say a number that is one of tonight's.
		Facts.Add(TEXT("Captain Bray sent for the caller to stop her brother Teague, who had put a chain on the town well."));
		if (LFStoryPrivate::BeforeFight(Record))
		{
			Facts.Add(TEXT("Nat, a young boy, is Teague's son. Teague comes to the ferry deck at dark with hired men: Odell Pike, Wick Marrow and Jubal Reese."));
		}
		else
		{
			Facts.Add(TEXT("Nat, a young boy, is Teague's son. Teague came up the gangway at dark with hired men: Odell Pike, Wick Marrow and Jubal Reese."));
		}

		// The rounds.
		const int32 Fired = Record.RoundsFired();
		if (Fired == 1)
		{
			Facts.Add(TEXT("The caller fired one round tonight."));
		}
		else
		{
			Facts.Add(FString::Printf(TEXT("The caller fired %s rounds tonight."), LFStoryPrivate::NumberWord(Fired)));
		}
		for (int32 ShotIndex = 0; ShotIndex < Record.Shots.Num(); ++ShotIndex)
		{
			Facts.Add(FString::Printf(TEXT("The %s round %s."), LFStoryPrivate::OrdinalWord(ShotIndex + 1), *LFStoryPrivate::ShotSummary(Record, ShotIndex)));
		}

		// The four men, the living in so many words.
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			Facts.Add(LFStoryPrivate::FateFact(Record, LFManAt(Index)));
		}

		// The secrets, and who told them.
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			const ELFMan Man = LFManAt(Index);
			if (Record.bSecretKnown[Index])
			{
				Facts.Add(LFStoryPrivate::SecretLearnedFact(Man));
			}
			else
			{
				Facts.Add(FString::Printf(TEXT("The caller did not learn %s's secret."), ManName(Man)));
			}
		}

		// The gun.
		const int32 Live = Record.LiveRounds();
		if (Live == 1)
		{
			Facts.Add(TEXT("The caller has one live round left."));
		}
		else
		{
			Facts.Add(FString::Printf(TEXT("The caller has %s live rounds left."), LFStoryPrivate::NumberWord(Live)));
		}
		Facts.Add(TEXT("The sixth chamber was already empty when the caller came to town. There is no casing in it."));

		if (Record.OtherLineTaken())
		{
			Facts.Add(TEXT("The caller traded a cartridge for the other line. Someone is home in the house with the laid table."));
		}

		return Facts;
	}

	// --- The card at the landing ---------------------------------------------

	TArray<FString> NightCard(const FLFNightRecord& Record)
	{
		TArray<FString> Card;
		Card.Add(FString::Printf(TEXT("Night %d"), Record.Night));

		// What each round did.
		if (Record.Shots.Num() == 0)
		{
			Card.Add(TEXT("No rounds fired."));
		}
		for (int32 ShotIndex = 0; ShotIndex < Record.Shots.Num(); ++ShotIndex)
		{
			Card.Add(FString::Printf(TEXT("%s round: %s."), *LFStoryPrivate::Capitalised(LFStoryPrivate::OrdinalWord(ShotIndex + 1)), *LFStoryPrivate::ShotSummary(Record, ShotIndex)));
		}

		// Who the town remembers, and who it does not. The card is for the player, so it names them.
		TArray<FString> Remembered;
		TArray<FString> Forgotten;
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			const ELFMan Man = LFManAt(Index);
			if (Record.IsForgotten(Man))
			{
				Forgotten.Add(ManName(Man));
			}
			else if (Record.IsReturned(Man))
			{
				Remembered.Add(FString::Printf(TEXT("%s (returned)"), ManName(Man)));
			}
			else if (Record.Fate[Index] == ELFManFate::BackedDown)
			{
				Remembered.Add(FString::Printf(TEXT("%s (talked down)"), ManName(Man)));
			}
			else if (Record.Fate[Index] == ELFManFate::Disarmed)
			{
				Remembered.Add(FString::Printf(TEXT("%s (disarmed)"), ManName(Man)));
			}
			else
			{
				Remembered.Add(ManName(Man));
			}
		}
		if (Remembered.Num() > 0)
		{
			Card.Add(FString::Printf(TEXT("The town remembers: %s."), *LFStoryPrivate::JoinList(Remembered, TEXT(", "))));
		}
		else
		{
			Card.Add(TEXT("The town remembers: none of the four."));
		}
		if (Forgotten.Num() > 0)
		{
			Card.Add(FString::Printf(TEXT("Forgotten: %s."), *LFStoryPrivate::JoinList(Forgotten, TEXT(", "))));
		}
		else
		{
			Card.Add(TEXT("Forgotten: nobody."));
		}

		// The phone.
		switch (Record.CallEnding)
		{
		case ELFCallEnding::NeverAnswered:
			// The record keeps the lines of a call that was put down and never picked up again.
			if (Record.Call.Num() > 0)
			{
				Card.Add(TEXT("The phone: answered, and put down."));
			}
			else
			{
				Card.Add(TEXT("The phone: never answered."));
			}
			break;
		case ELFCallEnding::Traded:
			if (LFReturnedIsMan(Record.Returned))
			{
				Card.Add(FString::Printf(TEXT("The phone: one cartridge for %s."), ManName(LFReturnedMan(Record.Returned))));
			}
			else if (Record.Returned == ELFReturned::OtherLine)
			{
				Card.Add(TEXT("The phone: one cartridge for the other line."));
			}
			else
			{
				Card.Add(TEXT("The phone: one cartridge in the slot."));
			}
			break;
		case ELFCallEnding::KeptRounds:
			Card.Add(TEXT("The phone: you kept your rounds."));
			break;
		case ELFCallEnding::NoRounds:
			Card.Add(TEXT("The phone: no rounds left to trade."));
			break;
		case ELFCallEnding::OperatorHungUp:
			Card.Add(TEXT("The phone: she hung up."));
			break;
		}

		// Who spoke for her, said once and outside the fiction: without it a call that ran on the
		// written lines looks the same as one the AI spoke.
		int32 OperatorLines = 0;
		int32 GeneratedLines = 0;
		for (const FLFCallLine& Said : Record.Call)
		{
			if (Said.Speaker == ELFCallSpeaker::Operator)
			{
				++OperatorLines;
				if (Said.bFromAI)
				{
					++GeneratedLines;
				}
			}
		}
		if (OperatorLines > 0)
		{
			if (GeneratedLines > 0)
			{
				Card.Add(FString::Printf(TEXT("The Operator: her own words on %d of %d lines."), GeneratedLines, OperatorLines));
			}
			else
			{
				Card.Add(TEXT("The Operator: written lines only."));
			}
		}

		if (Record.OtherLineTaken())
		{
			Card.Add(TEXT("Someone is home."));
		}

		return Card;
	}

	// --- For the forgetting test ---------------------------------------------

	void AllTownText(const FLFNightRecord& Record, TArray<FString>& Out)
	{
		Out.Reset();

		const FString Aside = PikeAside(Record);
		if (!Aside.IsEmpty()) Out.Add(Aside);

		// What the five townspeople say, and the name each line is shown under.
		for (int32 Index = 0; Index < LFTownspersonCount; ++Index)
		{
			const FLFTalk Said = Talk(static_cast<ELFTownsperson>(Index), Record);
			for (const FLFSpeech& Speech : Said.Lines)
			{
				if (!Speech.Speaker.IsEmpty())
				{
					Out.Add(Speech.Speaker);
				}
				Out.Add(Speech.Text);
			}
		}

		// What the four men say, if they are in town.
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			const TArray<FLFSpeech> Said = TalkToMan(LFManAt(Index), Record);
			for (const FLFSpeech& Speech : Said)
			{
				if (!Speech.Speaker.IsEmpty())
				{
					Out.Add(Speech.Speaker);
				}
				Out.Add(Speech.Text);
			}
		}

		// Everything that can be read or looked at in town. Every readable is searched unless it is
		// one of the four machines, so a new one is searched without anyone adding it here.
		for (int32 Index = 0; Index < LFStoryPrivate::ReadableCount; ++Index)
		{
			const ELFReadable What = static_cast<ELFReadable>(Index);
			if (LFStoryPrivate::IsMachine(What))
			{
				continue;
			}
			const TArray<FLFSpeech> Seen = Read(What, Record);
			for (const FLFSpeech& Speech : Seen)
			{
				Out.Add(Speech.Text);
			}
			const FString Painted = WorldText(What, Record);
			if (!Painted.IsEmpty())
			{
				Out.Add(Painted);
			}
		}

		// The prompts, and the lines on screen that can name a man.
		for (int32 Index = 0; Index < LFTownspersonCount; ++Index)
		{
			Out.Add(TalkPrompt(static_cast<ELFTownsperson>(Index)));
		}
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			const ELFMan Man = LFManAt(Index);
			Out.Add(TalkToManPrompt(Man, Record));
			Out.Add(SecretLearnedLine(Man, Record));
			Out.Add(ManBacksDownLine(Man, Record));
			Out.Add(ManDisarmedLine(Man, Record));
		}

		// Every fixed line the screen can show.
		for (int32 Index = 0; Index < LFScreenLineCount; ++Index)
		{
			Out.Add(ScreenLine(static_cast<ELFScreenLine>(Index)));
		}
	}

	TArray<FString> ForbiddenWhenForgotten(ELFMan Man)
	{
		TArray<FString> Words;
		switch (Man)
		{
		case ELFMan::Teague:
			Words.Add(TEXT("Teague"));
			Words.Add(TEXT("brother"));
			Words.Add(TEXT("father"));
			Words.Add(TEXT("pa"));
			break;
		case ELFMan::Pike:
			Words.Add(TEXT("Odell"));
			Words.Add(TEXT("son"));
			Words.Add(TEXT("boy"));
			break;
		case ELFMan::Marrow:
			Words.Add(TEXT("Wick"));
			Words.Add(TEXT("Marrow"));
			break;
		case ELFMan::Reese:
			Words.Add(TEXT("Jubal"));
			Words.Add(TEXT("Reese"));
			break;
		}
		return Words;
	}
}
