#pragma once

#include "CoreMinimal.h"
#include "Rules/LFNightRecord.h"
#include "Rules/LFShotScene.h"
#include "Rules/LFTypes.h"

/** The line a round would fly, and what it would do. Drawn while still; applied when fired. */
struct FLFShotPlan
{
	/** False when a bend was asked for and no curve is clear. An invalid plan cannot be fired. */
	bool bValid = false;
	bool bBent = false;
	/** The line to draw: the muzzle, then each point where it bounces or ends. A bent line has many points. */
	TArray<FVector> Points;
	/** Every prop the line met, in order. A prop met twice is listed twice. */
	TArray<ELFProp> Touched;
	int32 Bounces = 0;
	/** The line passes through the lamp's glass. */
	bool bThroughLamp = false;
	/** The line meets the winch. */
	bool bHitsWinch = false;
	ELFShotEnd End = ELFShotEnd::Nothing;
	/** The man killed or disarmed, or -1. */
	int32 Man = -1;
};

/**
 * Works out where a round goes. The rules, in order along the line:
 *
 * - Glass is passed through. It does not end the line and is not a bounce.
 * - Metal bounces the line (mirror reflection about the surface normal), up to
 *   LFTuning::MaxBounces times. Meeting metal after that ends the line there.
 * - A man's body ends the line and kills him. A gun hand ends the line and disarms him.
 *   (The fight only switches a hand shape on while its man is drawing.)
 * - Anything solid ends the line.
 * - Each straight stretch is at most LFTuning::MaxSegmentLength long. A stretch that meets
 *   nothing ends the line in the air.
 *
 * A bent line follows the same rules except that it never bounces: metal ends it.
 */
namespace LFShotSolver
{
	/** A straight shot: the round leaves Muzzle toward AimPoint and carries on past it. Always valid. */
	FLFShotPlan SolveStraight(const FLFShotScene& Scene, const FVector& Muzzle, const FVector& AimPoint);

	/**
	 * A bent shot to one man. Tries three curves from Muzzle to Chest, in this order: bowed to the
	 * left of the straight line, bowed to the right, bowed over the top. Each is a quadratic curve
	 * whose control point is the midpoint pushed sideways (or up) by half the distance, sampled as
	 * 24 straight pieces. The first curve whose first man or solid thing met is Man's own body wins:
	 * the plan is valid, bent, and ends by killing him. A curve that meets anything else solid,
	 * metal, another man or any gun hand first is rejected. Glass on the way is passed through
	 * and noted. If no curve works the plan is not valid and has no points.
	 */
	FLFShotPlan SolveBend(const FLFShotScene& Scene, const FVector& Muzzle, int32 Man, const FVector& Chest);

	/**
	 * Picks the man a call or a bend goes to: among the men marked eligible, the one whose
	 * chest makes the smallest angle with the aim, provided that angle is within ConeDegrees.
	 * Cover does not matter. Returns his index, or -1.
	 */
	int32 PickAimedMan(const FVector& AimOrigin, const FVector& AimDirection, TConstArrayView<FVector> Chests, TConstArrayView<bool> Eligible, float ConeDegrees);

	/**
	 * Looks for a straight-shot aim point whose plan satisfies Want. Used by unit tests (to prove
	 * the deck has the lines the design needs) and by the scripted play-throughs.
	 * Candidates, in order: the centre of every enabled shape; then, for every enabled Metal shape,
	 * a 9 x 9 x 9 grid of points filling its bounds. Returns the first match.
	 */
	bool FindAim(const FLFShotScene& Scene, const FVector& Muzzle, TFunctionRef<bool(const FLFShotPlan&)> Want, FVector& OutAimPoint);
}
