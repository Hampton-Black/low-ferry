#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Game/LFInteract.h"
#include "Rules/LFNightRecord.h"
#include "LFGameMode.generated.h"

class ALFTown;
class ALFFightDirector;
class ALFShowdown;
class ALFPlayerController;
class ALFPlayerCharacter;
class ULFOperatorCall;
class ULFSessionSubsystem;

/**
 * Runs one night at Low Ferry. It owns the night's record (a plain struct, so every
 * night starts clean when the level reloads) and is the only thing that moves the
 * night from one beat to the next. Everything else reads the record.
 *
 * The beats: Arrive -> (Bray) AskAround -> (ready) Fight -> Aftermath -> (phone) Call
 * -> WalkHome -> (ticket hut) the level reloads as the next night.
 */
UCLASS()
class ALFGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ALFGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual APawn* SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform) override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	FLFNightRecord& GetRecord() { return Record; }
	const FLFNightRecord& GetRecord() const { return Record; }
	ALFTown* GetTown() const { return Town; }
	ALFFightDirector* GetFightDirector() const { return FightDirector; }
	/** The real-time showdown, or null in an ordinary night. */
	ALFShowdown* GetShowdown() const { return Showdown; }
	ULFOperatorCall* GetOperatorCall() const { return OperatorCall; }
	ULFSessionSubsystem* GetSession() const;
	ALFPlayerController* GetLFController() const;
	ALFPlayerCharacter* GetLFPlayer() const;

	/**
	 * The player pressed E on something. Does whatever that means right now:
	 * - Townsperson: shows LFStory::Talk as speech, then applies its effects: TakeJob;
	 *   LearnSecret (with a banner saying you know something about him now); or the
	 *   "ready?" card, whose yes answer calls StartFight.
	 * - Man: shows LFStory::TalkToMan.
	 * - Readable: shows LFStory::Read, except that once the record's DoorsOpen() is true the
	 *   closet door calls EnterLaundromat and the ticket hut door calls ShowNightCard.
	 * - Phone: picks up if it is ringing (and not quiet: see IsPhoneQuiet); says the line is
	 *   dead if it is.
	 * - LaundromatExit: LeaveLaundromat.
	 * Every interaction is written to the play log.
	 */
	void Interact(const FLFInteractPoint& Point);

	/** Ready. Night falls, the player is put at the fight's start on the deck with the gun out, and the men are there. */
	void StartFight();
	/** The same deck, with the two guns, Ka-Focus and four men in real time. Started by -LFShowdown. */
	void StartShowdown();
	/** Called by the fight director a beat after the last man is dealt with. */
	void OnFightWon();

	/** Through the closet: fade, and the player is standing in the laundromat. */
	void EnterLaundromat();
	/** Back through the door: fade, and the player is behind the telegraph counter. */
	void LeaveLaundromat();
	bool IsInLaundromat() const { return bInLaundromat; }

	/** Called by the operator call whenever the record changed (a line was said, a trade made, the phone put down). */
	void OnCallChanged();
	/**
	 * True for LFTuning::PhoneRingAgainSeconds after the receiver went down mid-call: the phone
	 * will ring again but cannot be picked up yet, so nothing should offer it. Real seconds.
	 */
	bool IsPhoneQuiet() const;

	/** Shows the card at the landing with "Step through" and "Not yet", and writes the night's summary to the play log. */
	void ShowNightCard();
	/** The last door: writes the summary, counts the night, fades out and reloads the level. */
	void StepThroughLastDoor();

	/** Re-reads the record into the town and the screen's cylinder. Cheap; call after any change. */
	void RefreshWorld();

private:
	FLFNightRecord Record;

	UPROPERTY()
	TObjectPtr<ALFTown> Town;
	UPROPERTY()
	TObjectPtr<ALFFightDirector> FightDirector;
	UPROPERTY()
	TObjectPtr<ALFShowdown> Showdown;
	UPROPERTY()
	TObjectPtr<ULFOperatorCall> OperatorCall;

	bool bInLaundromat = false;
	bool bLeaving = false;
	/** Real time (FPlatformTime::Seconds) before which a put-down phone can't be picked up. */
	double PhoneQuietUntil = 0.0;
	/** The phone as it stood when the call last reported a change, to notice the receiver going down. */
	ELFPhoneState LastPhone = ELFPhoneState::Silent;
	bool bSaidArrival = false;
	/** The barred-gangway line has been shown for this walk up to the bar. Cleared when the player steps back from it. */
	bool bSaidGangwayBarred = false;
	/** Real seconds the phone has gone on ringing unanswered since the screen last said so. */
	float PhoneUnsaidSeconds = 0.0f;

	/** Active only in the short silence after closing the Pike photograph. */
	float ByPhotograph = -1.f;
	FVector PhotographFeet = FVector::ZeroVector;
};
