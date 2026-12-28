#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Rules/LFOperatorRules.h"
#include "LFOperatorCall.generated.h"

class ALFGameMode;
class FLFVeniceClient;

/**
 * Runs the phone call on screen. The rules of the call live in FLFCallSession and the
 * network in FLFVeniceClient; this object joins them to the call panel.
 *
 * - PickUp: starts (or resumes) the session on the game mode's record and opens the panel.
 *   With no key configured the session is set to written-only before it begins.
 * - A line typed by the caller goes to the session. If the session then waits for her,
 *   the client is asked with LFOperator::BuildMessages and LFTuning::OperatorDeadlineSeconds;
 *   the panel shows the waiting line. Her answer (or the lack of one) goes to
 *   FLFCallSession::ResolveOperator. A written line appears after a short beat (0.6 s of
 *   real time) so the exchange doesn't feel instant.
 * - When the offer is up the panel shows one numbered choice per LFStory::TradeOptionLabel
 *   of the record's TradeOptions, and a last one for keeping the rounds.
 * - After the call is decided, her last line stays up until the caller puts the phone down
 *   (Escape, through the screen's OnCallEscape). Only a scripted run, which has nobody at the
 *   keys, still closes the panel by itself after three seconds.
 * - Escape puts the phone down (FLFCallSession::PutDown) and closes the panel.
 * - The screen's bOperatorLive is true while the open call may still use the AI: a key is
 *   set and she has not been given up on after too many unusable answers.
 * After every change the screen's call lines are copied from the record and
 * ALFGameMode::OnCallChanged is called. Every turn is written to the play log: the caller's
 * line, her move, whether it came from the AI or was written, and why an AI answer was
 * turned down (never the key). A call that ends with a key set and none of her answers
 * used logs one warning saying so, with the last reason.
 */
UCLASS()
class ULFOperatorCall : public UObject
{
	GENERATED_BODY()

public:
	void Init(ALFGameMode* InGameMode);

	/** Picks up the ringing phone. Returns false if it can't be picked up. */
	bool PickUp();
	/** The caller's line: from the panel's text box, or from a scripted run. */
	void SubmitCallerLine(const FString& Text);
	/** Chooses by index into the choices on screen (the last one is "keep your rounds"). */
	void ChooseOffer(int32 Index);
	/** Puts the phone down mid-call. Once the call is decided, this is what takes her last line off the screen. */
	void PutDown();
	/** Call every frame with real seconds. */
	void Tick(float RealDeltaSeconds);

	bool IsOpen() const { return bOpen; }
	const FLFCallSession& GetSession() const { return Session; }
	/** True while the AI is being waited for or a written line's short beat is running. */
	bool IsBusy() const;
	/** How many of her lines in this call came from the AI. */
	int32 CountAILines() const;

private:
	void SyncScreen();
	void AskClient();
	void Close();
	/** Hands the AI's answer, or the lack of one, to the session, logs the turn and shows what she said. */
	void ResolveTurn(bool bGotAnswer, ELFOperatorMove Move, const FString& Line, const FString& WhyNot);
	/** Ends the short beat: every line the record holds may be shown, and a decided call starts counting how long her last line has been up. */
	void RevealNow();

	TWeakObjectPtr<ALFGameMode> GameMode;
	FLFCallSession Session;
	TSharedPtr<FLFVeniceClient> Client;
	bool bOpen = false;
	/** Real seconds before a pending written resolution is applied. Negative when none. */
	float WrittenBeat = -1.0f;
	/** Real seconds her last line has been up since the call was decided. Negative while the call is not decided. */
	float LastLineUp = -1.0f;
	TArray<ELFReturned> ChoicesOnScreen;
	/** While WrittenBeat runs: how many of the record's call lines are on screen. Her newest are held back. */
	int32 ShownLines = 0;
	/** Real seconds spent waiting for the AI on the turn in progress. */
	float WaitedSeconds = 0.0f;
	/** Since the phone was picked up: how many times the AI was asked, and how many of its answers were used. */
	int32 AnswersAsked = 0;
	int32 AnswersUsed = 0;
	/** Why the latest unused answer was not used. Never holds the key. */
	FString LastTurnedDown;
};
