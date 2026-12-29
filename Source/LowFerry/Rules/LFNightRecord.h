#pragma once

#include "CoreMinimal.h"
#include "Rules/LFTypes.h"

/** How one round's line ended. */
enum class ELFShotEnd : uint8
{
	/** It stopped in something solid, or flew off the deck. */
	Nothing,
	/** It ended in a man. */
	Killed,
	/** It ended in a gun hand while he was drawing. */
	Disarmed
};

/** What one fired round did. */
struct FLFShotRecord
{
	/** Which chamber it came from, 0 to 4. */
	int32 Chamber = -1;
	bool bBent = false;
	int32 Bounces = 0;
	/** Every prop the line met, in order along the line. */
	TArray<ELFProp> Touched;
	/** True if this is the round that put the lamp out. */
	bool bPutOutLamp = false;
	/** True if this is the round that tripped the winch. */
	bool bTrippedWinch = false;
	ELFShotEnd End = ELFShotEnd::Nothing;
	/** Index of the man killed or disarmed, or -1. */
	int32 Man = -1;
};

/** The payphone in the laundromat. */
enum class ELFPhoneState : uint8
{
	/** Before the fight ends. */
	Silent,
	Ringing,
	InCall,
	/** The call is decided. Nobody is on the line. */
	Dead
};

/** How the call ended, for the card and the play log. */
enum class ELFCallEnding : uint8
{
	/** The phone was never picked up, or was put down and never picked up again. */
	NeverAnswered,
	/** A cartridge went in the slot. See Returned. */
	Traded,
	/** The player was offered the trade and kept the rounds. */
	KeptRounds,
	/** There were no live rounds, so there was nothing to trade. */
	NoRounds,
	/** She hung up. Nothing files this today: her hang-up is always for want of rounds, which is NoRounds. */
	OperatorHungUp
};

/**
 * The single record of the night. Everything in town, on screen and on the phone reads
 * from this and never keeps its own copy of a fact.
 *
 * All the rules about who is forgotten live in the query functions at the bottom.
 * Functions that change the record return false, and change nothing, when the change
 * is not allowed in the current phase.
 */
struct FLFNightRecord
{
	/** 1 for the first night, one higher each time the player steps through the last door. */
	int32 Night = 1;
	ELFPhase Phase = ELFPhase::Arrive;

	/** The unprompted remark after inspecting the family print has played this night. */
	bool bHeardPikeAside = false;

	/** Indexed by ELFMan. */
	bool bSecretKnown[LFManCount] = { false, false, false, false };
	ELFManFate Fate[LFManCount] = { ELFManFate::Standing, ELFManFate::Standing, ELFManFate::Standing, ELFManFate::Standing };

	/** Chambers 0 to 4 start Live. Chamber 5 is the missing sixth: Empty, always. */
	ELFChamber Chambers[LFChamberCount] = { ELFChamber::Live, ELFChamber::Live, ELFChamber::Live, ELFChamber::Live, ELFChamber::Live, ELFChamber::Empty };
	/** For a Spent chamber whose round killed a man: his index. Otherwise -1. Cleared when he is returned. */
	int32 CasingMan[LFChamberCount] = { -1, -1, -1, -1, -1, -1 };

	/** The rounds fired in the current try at the fight, oldest first. */
	TArray<FLFShotRecord> Shots;
	bool bLampOut = false;
	bool bWinchTripped = false;
	/** Hits the player has taken in the current try. */
	int32 HitsTaken = 0;
	/** 0 before the fight, 1 on the first try, one higher for each restart. */
	int32 FightAttempts = 0;
	/** Times the player went still and let go without firing or calling, over the whole night. */
	int32 BreathsHeld = 0;
	/** Of those, how many had a line that would have killed a man at some point in the breath. */
	int32 BreathsHeldWithKillLine = 0;

	ELFPhoneState Phone = ELFPhoneState::Silent;
	ELFCallEnding CallEnding = ELFCallEnding::NeverAnswered;
	ELFReturned Returned = ELFReturned::Nobody;
	/** True once she has put the offer up. A call picked up again starts from the offer. Trade and KeepRounds are refused until it is set. */
	bool bOfferMade = false;
	/** Every line of the call, in order, across put-downs. */
	TArray<FLFCallLine> Call;

	// --- The night ---------------------------------------------------------

	/** Resets everything to the start of a night. Only the night number is kept. */
	void StartNight(int32 InNight);

	/** Bray has given the job. Arrive -> AskAround. */
	bool TakeJob();

	/** Allowed in Arrive and AskAround. Returns true only if the secret was not already known. */
	bool LearnSecret(ELFMan Man);

	/** The player told Bray they are ready. AskAround -> Fight, first try. */
	bool BeginFight();

	// --- The fight ---------------------------------------------------------

	/**
	 * Starts the fight again from its first moment. Fight phase only.
	 * Restores: all four men Standing, five Live rounds and no casings, no shots,
	 * the lamp lit, the winch untripped, no hits taken. Keeps: the secrets, the night,
	 * BreathsHeld and BreathsHeldWithKillLine. Adds one to FightAttempts.
	 */
	bool RestartFight();

	/** Marks the lowest-numbered Live chamber Spent and returns its index, or -1 with nothing changed. Fight phase only. */
	int32 FireRound();

	/**
	 * Files what the round from Shot.Chamber did. Fight phase only.
	 * A kill sets the man's fate to Dead and writes his index on the casing.
	 * A disarm sets his fate to Disarmed. bPutOutLamp / bTrippedWinch set the matching flag.
	 * A man who is not Standing is left as he is (the shot is still filed).
	 */
	void RecordShot(const FLFShotRecord& Shot);

	/** A rattled man heard his secret. Standing -> BackedDown. Fight phase only. */
	bool BackDown(ELFMan Man);

	/** The player was hit. Returns the new count. Fight phase only: outside it nothing changes and the count is returned as it stands. */
	int32 TakeHit();

	/** Counts a breath that ended with no round fired and no call made. Fight phase only. */
	void NoteHeldBreath(bool bHadKillLine);

	/**
	 * If nobody is Standing, ends the fight: Fight -> Aftermath, and the phone starts ringing.
	 * Returns true if it ended the fight on this call.
	 */
	bool EndFightIfOver();

	// --- The call ----------------------------------------------------------

	/** Ringing -> InCall, phase Call. Aftermath phase only. */
	bool PickUpPhone();

	/** The player walked away mid-call. InCall -> Ringing, phase back to Aftermath. Nothing else changes. */
	bool PutDownPhone();

	/**
	 * What can be bought right now, in the order shown to the player: each man who is dead
	 * tonight (in ELFMan order), then OtherLine. Empty if CanTrade() is false.
	 * "Keep your rounds" is not in the list; it is always allowed.
	 */
	TArray<ELFReturned> TradeOptions() const;

	/**
	 * Spends one cartridge on a name. Allowed only while InCall, once the offer has been made
	 * (bOfferMade), and only for a value in TradeOptions().
	 * The lowest-numbered Live chamber becomes Empty. Returned is set. For a man, his casing
	 * loses its name (CasingMan -> -1) and stays Spent. Ends the call: CallEnding Traded,
	 * phone Dead, phase WalkHome.
	 */
	bool Trade(ELFReturned Who);

	/** The player was offered the trade and kept the rounds. Ends the call: KeptRounds, phone Dead, phase WalkHome. InCall only, and only once the offer has been made (bOfferMade). */
	bool KeepRounds();

	/** There was nothing to trade. Ends the call: NoRounds, phone Dead, phase WalkHome. InCall only, and only with no live round. */
	bool EndCallNoRounds();

	// --- What is true ------------------------------------------------------

	int32 LiveRounds() const;
	/** Rounds fired in the current try at the fight. */
	int32 RoundsFired() const;

	/** Every man is dead, backed down or disarmed. False before the fight. */
	bool FightOver() const;

	/** Killed tonight, whether or not the call brought him back. */
	bool IsDead(ELFMan Man) const;
	/** Brought back by the call. */
	bool IsReturned(ELFMan Man) const;
	/** Dead and not returned: the town has never heard of him. */
	bool IsForgotten(ELFMan Man) const;
	/** The fight is over and he is in town: he backed down, was disarmed, or was returned. */
	bool IsHere(ELFMan Man) const;

	int32 MenDead() const;
	int32 MenForgotten() const;
	int32 MenStanding() const;

	bool OtherLineTaken() const;

	/** LFTuning::StartingPopulation, minus each forgotten man, plus one if the other line was taken. */
	int32 Population() const;

	/** The fight is over, a round is live and nothing has been traded yet. */
	bool CanTrade() const;

	/** True once the fight is over: the closet leads somewhere and the ticket hut is unchained. */
	bool DoorsOpen() const;
};
