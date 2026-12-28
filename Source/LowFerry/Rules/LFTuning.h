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

	// --- The shot ----------------------------------------------------------

	inline constexpr int32 MaxBounces = 2;
	/** How far a round flies along one straight stretch, in cm. */
	inline constexpr double MaxSegmentLength = 8000.0;
	/** A call or a bend goes to the man within this many degrees of the aim. */
	inline constexpr float AimConeDegrees = 7.0f;
	/** How fast the round is seen to fly once you let go, in cm/s. */
	inline constexpr float BulletSpeed = 9000.0f;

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
}
