#pragma once

#include "CoreMinimal.h"
#include "Rules/LFNightRecord.h"
#include "Rules/LFTypes.h"

/** What she may do on one turn, decided by rules before the AI is asked anything. */
struct FLFOperatorTurn
{
	/** The moves she may make now. Never empty. */
	TArray<ELFOperatorMove> Allowed;
	/** The move a written line is used for when the AI's answer can't be used. Always in Allowed. */
	ELFOperatorMove Fallback = ELFOperatorMove::Ask;
	/** False when the turn is fully written (a forced offer, a forced hang-up): the AI is not asked. */
	bool bGenerate = true;
};

/** One message of the conversation sent to the AI. Role is "system", "user" or "assistant". */
struct FLFChatMessage
{
	FString Role;
	FString Content;
};

/**
 * The rules of the call. The AI chooses a move from Allowed and writes one short line;
 * everything else is decided here, and her line is checked before anyone sees it.
 *
 * See the spec: "The Operator" and "The Operator, tightened".
 */
namespace LFOperator
{
	/** "ask", "challenge", "offer", "hang_up": the words used in the AI's answer. */
	const TCHAR* MoveWord(ELFOperatorMove Move);
	/** The reverse. Ignores case and surrounding spaces; also accepts "offer the trade", "offer_trade", "hangup" and "hang up". */
	bool ParseMoveWord(const FString& Word, ELFOperatorMove& OutMove);

	/**
	 * The moves allowed after the caller's PlayerLines-th line (1 for their first).
	 * bAsked is true once she has made at least one Ask in this call.
	 *
	 * With a live round (Record.CanTrade()):
	 *   - lines 1 to 3: Ask and Challenge; plus OfferTrade once bAsked is true and PlayerLines >= 2.
	 *     Generated. Fallback is Ask until she has asked, then Challenge on even lines and Ask on odd.
	 *   - line 4 (LFTuning::OfferByPlayerLine) and later: OfferTrade only, written, not generated.
	 *   HangUp is never allowed while a trade is still possible.
	 * With no live round:
	 *   - line 1: Ask and Challenge. Generated. Fallback Ask.
	 *   - lines 2 and 3: Ask, Challenge and HangUp. Generated. Fallback Challenge.
	 *   - line 4 and later: HangUp only, written.
	 */
	FLFOperatorTurn TurnFor(const FLFNightRecord& Record, int32 PlayerLines, bool bAsked);

	/**
	 * Tidies a generated line before it is checked: drops anything in [square] or (round) brackets
	 * or between asterisks, joins lines, collapses spaces, strips wrapping quotation marks and a
	 * leading "Operator:" label.
	 */
	FString CleanLine(const FString& Line);

	/**
	 * The check every generated line must pass before it is shown. Fails, with a reason, if:
	 *   - it is empty or longer than LFTuning::OperatorLineMaxChars;
	 *   - it contains a digit;
	 *   - it contains, as a whole word and ignoring case, the first or last name of one of the four
	 *     men who is not dead tonight (Record.IsDead), or the name of any townsperson other than
	 *     Nat, the Captain or Bray, unless her man is dead tonight ("Pike" is allowed whenever Odell is dead);
	 *   - it contains a number word from "two" to "ten" that is not the word for one of tonight's
	 *     counts: rounds fired, live rounds left, men dead ("one", "no" and "none" are always allowed);
	 *   - it contains a promise phrase, ignoring case: "bring him back", "bring her back",
	 *     "bring them back", "have him back", "have them back", "comes back", "come back",
	 *     "coming back", "is back", "he's back", "they're back", "returned", "for free", "no charge",
	 *     "on the house", "both of them", "all of them", "connecting you";
	 *   - it claims a different speaker: contains "haldane:" or "caller:".
	 */
	bool CheckLine(const FLFNightRecord& Record, const FString& Line, FString& OutWhyNot);

	/**
	 * The conversation to send to the AI for this turn.
	 * [0] system: who she is (the Operator at the Low Ferry exchange: calm, dry, short-spoken, hard
	 *     to fool; she keeps the people the town has forgotten), how she talks (one or two short
	 *     sentences, under 200 characters, no numerals, never promises anything, never says anyone is
	 *     coming back: only a cartridge does that), what the call must get right (facts, focus, power),
	 *     then "What you know about tonight:" followed by LFStory::NightFacts as a list, then
	 *     "That is all you know. Anything else the caller says, neither confirm nor deny.",
	 *     then the answer format: a JSON object {"move": "...", "line": "..."}.
	 * Then the call so far from Record.Call: her lines as "assistant", the caller's as "user",
	 *     narration left out. Each caller line is wrapped as: The caller says: "<their words>"
	 *     with any double quotes in their words turned into single quotes.
	 * The last message is the caller's newest line, in the same wrapping, followed on a new line by
	 *     "Allowed moves this turn: " and the allowed move words separated by ", ".
	 */
	TArray<FLFChatMessage> BuildMessages(const FLFNightRecord& Record, const FLFOperatorTurn& Turn);
}

/**
 * One phone call, as a small state machine with no network in it. The game feeds it the caller's
 * lines and the AI's answers (or their absence); it applies the rules, falls back to written
 * lines, and files everything in the record.
 */
class FLFCallSession
{
public:
	enum class EState : uint8
	{
		/** Not started, or the phone was put down. */
		Idle,
		/** Her line is up. The caller may type. */
		WaitingForCaller,
		/** The caller's line is sent. The game is asking the AI; call ResolveOperator when it answers or the wait runs out. */
		WaitingForOperator,
		/** The offer is up. Typing is closed. Only Choose answers. */
		OfferUp,
		/** The call is decided and the line is dead. */
		Over
	};

	/**
	 * Picks up the phone (Record.PickUpPhone()). Record must outlive the session.
	 * First pick-up of the night: narration, then LFStory::OperatorOpening(); state WaitingForCaller.
	 * A pick-up after a put-down (the record already holds call lines): narration, then
	 * LFStory::OperatorStillHere(), and straight to the offer (or, with no live round, straight to
	 * the written no-rounds line and the end of the call).
	 * Returns false and stays Idle if the phone cannot be picked up.
	 */
	bool Begin(FLFNightRecord& InRecord);

	EState State() const { return CurrentState; }

	/**
	 * The caller sends a line. Only in WaitingForCaller.
	 * A line that is empty after trimming is not sent and not counted: she answers with
	 * LFStory::OperatorTakeYourTime() once (not again until a real line is sent) and the state does not change.
	 * Otherwise the line is cut to LFTuning::PlayerLineMaxChars, filed, and the turn worked out with
	 * LFOperator::TurnFor. If the turn is written (bGenerate false), or UseAI() is false, it is
	 * resolved at once. Otherwise the state becomes WaitingForOperator.
	 * Returns true if a real line was filed.
	 */
	bool SubmitCallerLine(const FString& Text);

	/** The rules for the turn in progress. Meaningful in WaitingForOperator. */
	const FLFOperatorTurn& Turn() const { return CurrentTurn; }

	/**
	 * The AI answered, or did not. Only in WaitingForOperator.
	 * The answer is used if bGotAnswer is true, Move is in Turn().Allowed, and (for Ask and
	 * Challenge) LFOperator::CleanLine(Line) passes LFOperator::CheckLine. Otherwise it counts as
	 * a miss and the written line for Turn().Fallback is used.
	 * Whatever the source: an OfferTrade always shows the written LFStory::OperatorOffer and moves
	 * to OfferUp; a HangUp always shows the written LFStory::OperatorNoRounds and ends the call
	 * (Record.EndCallNoRounds()); an Ask or Challenge goes back to WaitingForCaller.
	 */
	void ResolveOperator(bool bGotAnswer, ELFOperatorMove Move, const FString& Line);

	/**
	 * The caller chooses. Only in OfferUp. Who must be Nobody (keep the rounds) or one of
	 * Record.TradeOptions(). Files the choice (Record.Trade or Record.KeepRounds), shows
	 * LFStory::OperatorLast(Who) and ends the call. Returns false if the choice is not allowed.
	 */
	bool Choose(ELFReturned Who);

	/** The caller walked away. In any state but Idle and Over: Record.PutDownPhone(), state Idle. */
	void PutDown();

	/** False once LFTuning::OperatorMaxMisses answers have been missed or rejected, or after SetWrittenOnly: the rest of the call is written. */
	bool UseAI() const { return !bWrittenOnly && Misses < MaxMisses(); }
	/** Call before Begin when there is no key or no network: the whole call runs on written lines. */
	void SetWrittenOnly() { bWrittenOnly = true; }

	int32 CallerLines() const { return CallerLineCount; }
	int32 MissCount() const { return Misses; }

private:
	static int32 MaxMisses();
	void Say(ELFCallSpeaker Speaker, const FString& Text, ELFOperatorMove Move = ELFOperatorMove::Ask, bool bFromAI = false);
	void PutOfferUp();
	void EndNoRounds();

	FLFNightRecord* Record = nullptr;
	EState CurrentState = EState::Idle;
	FLFOperatorTurn CurrentTurn;
	int32 CallerLineCount = 0;
	int32 Misses = 0;
	int32 AskCount = 0;
	int32 ChallengeCount = 0;
	bool bWrittenOnly = false;
	bool bSaidTakeYourTime = false;
};
