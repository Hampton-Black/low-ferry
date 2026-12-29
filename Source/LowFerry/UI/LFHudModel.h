#pragma once

#include "CoreMinimal.h"
#include "Rules/LFTuning.h"
#include "Rules/LFTypes.h"

/** The word over one man's head in the fight, e.g. "Teague - rattled", and where on screen his head is. */
struct FLFHudManWord
{
	/** Where the word sits, in viewport pixels from the top left. */
	FVector2D Screen = FVector2D::ZeroVector;
	FString Text;
	/** A known, rattled man gets a shrinking white rule through recovery. */
	bool bRattled = false;
	bool bListening = false;
	bool bAimed = false;
	float Listening01 = 0.0f;
	bool bShown = false;
};

/**
 * Everything the screen shows, as plain data. The game writes it; the Slate widget
 * (SLFHud) reads it every frame and never keeps state of its own beyond animation.
 * One instance lives on the player controller.
 *
 * Times are real seconds on the FPlatformTime::Seconds() clock, so nothing here slows
 * down with the game.
 */
struct FLFHudModel
{
	// Only the pause card shows these controls. The controller owns the settings.
	bool bPauseHelp = false;
	/** The real-time showdown draws its own guns. */
	bool bShowdown = false;
	bool bClassic = false;
	bool bToggle = false;
	bool bExtended = false;
	bool bAssist = true;
	bool bLongWarning = true;
	TFunction<void(int32)> OnCombatSetting;

	// --- The gun: six chambers, bottom right ---------------------------------
	ELFChamber Chambers[LFChamberCount] = { ELFChamber::Live, ELFChamber::Live, ELFChamber::Live, ELFChamber::Live, ELFChamber::Live, ELFChamber::Empty };
	/** A name under a spent chamber, or "". */
	FString CasingNames[LFChamberCount];
	/** True during the fight: the cylinder is drawn brighter. */
	bool bGunDrawn = false;
	int32 Night = 1;
	FString AnimationLabel;
	bool bAnimationCompare = false;

	// --- Prompt, bottom centre: "E   Talk to Captain Bray" -------------------
	/** Empty for none. */
	FString Prompt;

	// --- Banner: one line that fades in near the top and out again -----------
	FString Banner;
	double BannerShownAt = 0.0;
	double BannerUntil = 0.0;
	/** A smaller standing line under the banner, e.g. how to go still. Empty for none. */
	FString Hint;

	// --- Speech box, lower third ----------------------------------------------
	bool bSpeechOpen = false;
	/** The same print currently on the shelf. The town retains the texture. */
	TWeakObjectPtr<class UTexture2D> Photograph;
	/** Empty for narration (shown in italics, no name). */
	FString Speaker;
	FString SpeechText;

	// --- Card with choices, centre: "ready?", the night card, the pause card --
	bool bCardOpen = false;
	FString CardTitle;
	TArray<FString> CardLines;
	/** Shown as "1  Step through", "2  Not yet". */
	TArray<FString> CardChoices;

	// --- The fight --------------------------------------------------------------
	bool bInFight = false;
	/** One short description of the actual path, including any warning before its endpoint. */
	FString ShotReadout;
	bool bDisarm = false;
	/** Where the last segment crosses the edge of the viewport, in fractions of its size. */
	FVector2D HandEdge = FVector2D::ZeroVector;
	FString HandLabel;
	bool bLethal = false;
	bool bWarning = false;
	bool bAssistedShot = false;
	bool bHasRound = false;
	/** The instruction to follow a warning, shown while the breath recovers. */
	FString NextBreath;
	bool bStill = false;
	/** 1 = full breath, 0 = out. */
	float Breath01 = 1.0f;
	/** 1 = just breathed out, 0 = ready to go still again. */
	float Recovery01 = 0.0f;
	int32 Hits = 0;
	/** While still: the name of the man in the aim if his secret is known, else "". */
	FString AimedName;
	/** A call now would back him down. */
	bool bCanCall = false;
	/** Why a call would not work, shown beside the call key: "not rattled", "you don't know him". Empty when it would. */
	FString CallHint;
	bool bCanBend = false;
	bool bBending = false;
	bool bReleaseShift = false;
	/** False when a bend was asked for and no curve is clear: the crosshair shows it. */
	bool bLineValid = true;
	bool bShowCrosshair = false;
	/** The words over the men's heads, drawn at one size however far off the man is. The fight fills them every frame. */
	TArray<FLFHudManWord> ManWords;

	// --- The call ----------------------------------------------------------------
	bool bCallOpen = false;
	TArray<FLFCallLine> CallLines;
	/** She is "thinking": a waiting line is shown and typing is closed. */
	bool bCallWaiting = false;
	/** The caller may type. */
	bool bCallCanType = false;
	/** The offer is up: OfferChoices are shown as buttons, numbered from 1. */
	bool bOfferUp = false;
	TArray<FString> OfferChoices;
	/** When this changes, the widget puts the text into the box (used by scripted runs so screenshots show the typed line). */
	FString CallDraft;
	int32 CallDraftSerial = 0;
	/** True while the open call is using the AI, false when she speaks written lines. A small mark in the panel's heading says which. */
	bool bOperatorLive = false;

	// --- Overlays ------------------------------------------------------------------
	/** 0 = clear, 1 = fully covered. */
	float FadeAlpha = 0.0f;
	FLinearColor FadeColor = FLinearColor::Black;
	/** Red edge flash when hit. 0 to 1. */
	float HurtAlpha = 0.0f;

	// --- From the widget back to the game ------------------------------------------
	/** The caller pressed Enter on a line. */
	TFunction<void(const FString&)> OnCallerLine;
	/** A numbered offer choice was clicked or its number pressed (0-based). */
	TFunction<void(int32)> OnOfferChoice;
	/** Escape was pressed in the call panel. */
	TFunction<void()> OnCallEscape;
	/** A numbered card choice was clicked (0-based). Number keys reach the game through the controller instead. */
	TFunction<void(int32)> OnCardChoice;
};
