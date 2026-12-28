#pragma once

#include "CoreMinimal.h"

/**
 * Every number the design doc calls a starting guess, in one place.
 * Change them here and nowhere else.
 */
namespace LFTuning
{
	// --- Going still -------------------------------------------------------

	/** How fast the world runs while the player is still (1 = normal). */
	inline constexpr float StillTimeScale = 0.05f;
	/** One held breath, in real seconds. */
	inline constexpr float BreathSeconds = 6.0f;
	/** Real seconds before the player can go still again. */
	inline constexpr float BreathRecoverySeconds = 2.5f;
	/** Moving faster than this (cm/s) ends the stillness. */
	inline constexpr float StillMaxSpeed = 20.0f;

	// The playable trial. Keep the original numbers above for Classic comparisons.
	inline constexpr float TrialTimeScale = 0.02f;
	inline constexpr float TrialBreath = 10.0f;
	inline constexpr float ExtendedBreath = 12.0f;
	inline constexpr float FireRecovery = 1.5f;
	inline constexpr float CancelRecovery = 0.3f;
	inline constexpr float TrialAimDegrees = 12.0f;
	inline constexpr float LongWarning = 15.0f;
	inline constexpr int32 CallsPerWarning = 3;
	inline constexpr float FirstDrawSeconds = 2.5f;
	inline constexpr float OpeningStagger = 1.0f;
	inline constexpr double ReselectDegrees = 0.65;

	// --- The shot ----------------------------------------------------------

	inline constexpr int32 MaxBounces = 2;
	/** How far a round flies along one straight stretch, in cm. */
	inline constexpr double MaxSegmentLength = 8000.0;
	/** A call or a bend goes to the man within this many degrees of the aim. */
	inline constexpr float AimConeDegrees = 7.0f;
	/** How fast the round is seen to fly once you let go, in cm/s. */
	inline constexpr float BulletSpeed = 9000.0f;

	// While looking at metal, let the hand occupy more of the surface than a lethal shot.
	inline constexpr double AssistHandDegrees = 3.6;
	inline constexpr double AssistWarningDegrees = 1.8;
	inline constexpr double AssistBodyDegrees = 0.85;
	/** Maximum correction when the reticle has just missed the edge of the metal. */
	inline constexpr double AssistEdgeDegrees = 0.95;
	/** Keep a verified line steady through small hand movements. */
	inline constexpr double AssistHoldDegrees = 0.32;

	// --- The men -----------------------------------------------------------

	/** Game seconds a man stays rattled. */
	inline constexpr float RattledSeconds = 9.0f;
	inline constexpr float HideMinSeconds = 2.5f;
	inline constexpr float HideMaxSeconds = 4.5f;
	/** Game seconds a man shows what he is about to do before he does it. */
	inline constexpr float TelegraphSeconds = 1.2f;
	/** Chance a man's shot hits a player standing in the open. */
	inline constexpr float HitChance = 0.5f;
	/** Multiplier on HitChance once the lamp is out. */
	inline constexpr float DarkHitScale = 0.5f;
	/** Game seconds a man is leaned out of cover when he shoots. He fires at LeanFireAt. */
	inline constexpr float LeanSeconds = 0.8f;
	inline constexpr float LeanFireAt = 0.4f;
	/** How fast a man runs between covers, in cm/s. */
	inline constexpr float ManRunSpeed = 420.0f;
	/** After this many shots from one cover, a man runs to the next one. */
	inline constexpr int32 ShotsPerCover = 2;
	/** Covers in each man's lane. From the last one he has the angle on the player. */
	inline constexpr int32 CoversPerLane = 3;

	// --- The player --------------------------------------------------------

	/** Hits the player survives. One more restarts the fight. */
	inline constexpr int32 HitsSurvived = 2;
	/** Real seconds of "empty and stuck" before the fight restarts. */
	inline constexpr float StuckRestartSeconds = 2.0f;

	// --- The town ----------------------------------------------------------

	/** What the population sign reads before anyone is forgotten. */
	inline constexpr int32 StartingPopulation = 9;
	/** How close you must be to talk to someone or read something, in cm. */
	inline constexpr float InteractRange = 280.0f;

	// --- The call ----------------------------------------------------------

	/** The Operator offers the trade no later than the player's Nth line. */
	inline constexpr int32 OfferByPlayerLine = 4;
	/** Longest line the Operator may say, in characters. Enforced in code. */
	inline constexpr int32 OperatorLineMaxChars = 200;
	/** After this many missed or rejected answers, the rest of the call is written. */
	inline constexpr int32 OperatorMaxMisses = 2;
	/** Real seconds before a put-down phone rings again. */
	inline constexpr float PhoneRingAgainSeconds = 3.0f;
	/** Real seconds to wait for the AI before a written line is used. */
	inline constexpr float OperatorDeadlineSeconds = 7.0f;
	/** Longest line the player may type. */
	inline constexpr int32 PlayerLineMaxChars = 200;

	// Ferry dressing. None of these change time in the shot solver or the men's clocks.
	inline constexpr float FerryGlassSeconds = 1.08f;
	inline constexpr float FerryBellSeconds = 2.65f;
	inline constexpr float FerryDrumSeconds = 1.35f;
	inline constexpr float FerryBreathBlend = 0.24f;
	inline constexpr int32 FerryShards = 15;

	// Deck and gangway mix. The drop is the fall to the boards after a man lets go.
	inline constexpr float FerryWindLevel = 0.45f;
	inline constexpr float FerryWindReach = 1660.0f;
	inline constexpr float FerryPulseLevel = 0.39f;
	inline constexpr float FerryStepLevel = 0.34f;
	inline constexpr float FerryDropSeconds = 0.36f;
	inline constexpr double SaloonDepth = 1000.0;

	// Shot presentation. The simulated result remains fixed on the firing tick.
	inline constexpr float StraightTravelSeconds = 0.14f;
	inline constexpr float TrickTravelSeconds = 0.34f;
	inline constexpr float ShotAfterglowSeconds = 0.19f;
	inline constexpr float RecoilSeconds = 0.25f;
	inline constexpr float LowerToSpeakSeconds = 0.80f;
	inline constexpr float TakeBlendSeconds = 0.12f;
	inline constexpr float CapturedLowerSeconds = 0.43f;
	inline constexpr float DrawSeconds = 0.50f;
	inline constexpr float HolsterSeconds = 1.20f;
	inline constexpr float RaiseSeconds = 0.30f;
	inline constexpr float RecockSeconds = 0.50f;
	inline constexpr float EmptySeconds = 1.0f;
	inline constexpr float AimLoopSeconds = 6.0f;
	inline constexpr float PlayerSpeed = 420.0f;
	inline constexpr float WalkSpeed = 165.0f;
	inline constexpr float PivotSeconds = 0.64f;
	inline constexpr float PivotDegrees = 38.0f;
	inline constexpr float JogStartSpeed = 190.0f;
	inline constexpr float JogFullSpeed = 350.0f;
}
