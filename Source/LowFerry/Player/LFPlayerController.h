#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Game/LFInteract.h"
#include "Story/LFStory.h"
#include "LFPlayerController.generated.h"

struct FLFHudModel;
class SLFHud;
class UInputAction;
class UInputMappingContext;

/**
 * The player's controller. It owns the screen (one FLFHudModel and the Slate widget that
 * draws it), the things that take over the screen (speech, cards, the call panel, fades),
 * and the E key: finding what the player is standing in front of and telling the game mode.
 *
 * Everything here that a key can do is also a public function, so a scripted play-through
 * calls the same code the keys do. A scripted run leaves the real keyboard and mouse alone
 * unless it was started with -AutoPlayRealInput: then every key is bound and live, as in
 * a played game, so key events the script injects are handled exactly as a person's would be.
 *
 * Nothing here uses timers: fades and banners run on real seconds in Tick.
 */
UCLASS()
class ALFPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ALFPlayerController();

	virtual void Tick(float DeltaSeconds) override;

	FLFHudModel& Hud() { return *HudModel; }

	/**
	 * False only in a scripted run (-AutoPlay=...) that was not also given -AutoPlayRealInput:
	 * the keys are then not bound, moving and looking are ignored and the cursor is left free.
	 * True in a played game, and in a scripted run that presses real keys.
	 */
	static bool IsRealInputLive();

	// --- Speech ---------------------------------------------------------------

	/** Shows the lines one at a time in the speech box. E, Enter or Space moves on; nothing else closes it. OnDone runs after the last line is dismissed. The player cannot move while it is open. An empty list calls OnDone at once. */
	void ShowSpeech(const TArray<FLFSpeech>& Lines, TFunction<void()> OnDone = nullptr, const FLFInteractPoint* Subject = nullptr);
	/** Moves to the next line, or closes the box after the last. */
	void AdvanceSpeech();
	bool IsSpeechOpen() const;

	// --- Cards -----------------------------------------------------------------

	/** Shows a card with numbered choices. Keys 1 to 4 (or a click) choose. The player cannot move while it is open. */
	void ShowCard(const FString& Title, const TArray<FString>& Lines, const TArray<FString>& Choices, TFunction<void(int32)> OnChoice);
	/** Chooses by index (0-based) and closes the card. Ignored if no card is open or the index is out of range. */
	void PickCardChoice(int32 Index);
	bool IsCardOpen() const;

	// --- Banner, hint, fades ----------------------------------------------------

	/** Shows one line near the top of the screen for Seconds. It replaces whatever line was up. */
	void Announce(const FString& Text, float Seconds = 6.0f);
	/** True while a line from Announce is still on screen. */
	bool IsBannerUp() const;
	void SetHint(const FString& Text);
	/** Fades the screen to Color over Seconds, runs AtDark while it is covered, then fades back over the same time. Input is ignored meanwhile. */
	void FadeThrough(const FLinearColor& Color, float Seconds, TFunction<void()> AtDark);
	/** Fades the screen to Color over Seconds and leaves it covered, then runs Then. */
	void FadeOut(const FLinearColor& Color, float Seconds, TFunction<void()> Then);
	bool IsFading() const { return FadePhase != 0; }
	/** A short red flash at the screen's edge. */
	void FlashHurt();

	// --- The call panel -----------------------------------------------------------

	/** Opens the call panel and gives the keyboard to its text box (UI-only input, cursor shown). */
	void OpenCallPanel();
	/** Closes it and gives the keyboard back to the game. */
	void CloseCallPanel();

	// --- The E key -------------------------------------------------------------------

	/**
	 * The nearest enabled interact point within LFTuning::InteractRange that the player is roughly
	 * facing and can see (nothing solid between his eyes and it), or null. Null while anything has
	 * taken over the screen, during the fight, or while fading. The phone is never the answer
	 * while it is quiet after being put down.
	 */
	const FLFInteractPoint* GetFocus() const;
	/** Presses E: advances speech if it is open, otherwise interacts with the focus. */
	void PressInteract();

	/** True while speech, a card, the call panel or a fade has the screen. Movement and looking are ignored. */
	bool IsScreenTaken() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;

private:
	void OnChoiceKey(int32 Index);
	/** Space: moves speech on, or fires the gun in the fight. */
	void OnSpaceKey();
	/** Escape or P: opens the pause card, or closes it. Does nothing while speech is open. */
	void OnPauseKey();
	void OnCombatSetting(int32 FunctionKey);
	void OnSwitchAnimation();
	void OnReplayDeck();
	void UpdateAnimationLabel();
	void ShowCombatSettings();
	void UpdatePrompt();
	void UpdateMoveLock();

	TSharedPtr<FLFHudModel> HudModel;
	TSharedPtr<SLFHud> HudWidget;

	TArray<FLFSpeech> SpeechLines;
	int32 SpeechIndex = 0;
	TFunction<void()> SpeechDone;
	TFunction<void(int32)> CardChoice;
	/** The card on screen is the pause card, which the pause key also closes. */
	bool bPauseCardUp = false;

	/** 0 none, 1 fading out, 2 holding dark for a frame, 3 fading in, 4 staying dark. */
	int32 FadePhase = 0;
	float FadeSeconds = 0.5f;
	bool bFadeBack = true;
	TFunction<void()> FadeAction;
	double HurtAt = -100.0;

	const FLFInteractPoint* Focus = nullptr;
	bool bMoveLocked = false;
	/** Ticks left before the keyboard is handed to the call's text box again: opening the panel moves focus to the whole screen layer at the end of that frame. 0 when not waiting. */
	int32 CallFocusTicks = 0;
	/** Real time (FPlatformTime::Seconds) before which the pause key is ignored: the Escape that put the phone down is still held as the game gets the keyboard back. */
	double PauseQuietUntil = 0.0;

	UPROPERTY()
	TObjectPtr<UInputMappingContext> UiContext;
	UPROPERTY()
	TArray<TObjectPtr<UInputAction>> UiActions;
};
