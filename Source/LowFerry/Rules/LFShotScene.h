#pragma once

#include "CoreMinimal.h"
#include "Rules/LFTypes.h"

/**
 * One thing a round can meet: a box (which may be turned about the vertical axis) or a ball.
 * All positions are world space, in centimetres. Z is up.
 */
struct FLFShape
{
	bool bSphere = false;
	FVector Center = FVector::ZeroVector;
	/** Box only: half the full size along its own X, Y and Z, before turning. */
	FVector HalfSize = FVector(50.0);
	/** Box only: turn about Z, in degrees. */
	double YawDegrees = 0.0;
	/** Sphere only. */
	double Radius = 50.0;

	ELFSurface Surface = ELFSurface::Solid;
	ELFProp Prop = ELFProp::Other;
	/** For Surface Man and GunHand: the man's index. Otherwise -1. */
	int32 Man = -1;
	/** A shape that is switched off is never hit. */
	bool bEnabled = true;

	static FLFShape Box(const FVector& InCenter, const FVector& FullSize, ELFSurface InSurface, ELFProp InProp, double InYawDegrees = 0.0);
	static FLFShape Sphere(const FVector& InCenter, double InRadius, ELFSurface InSurface, ELFProp InProp);
};

/** Where a straight stretch of a round's flight first meets something. */
struct FLFSceneHit
{
	/** Index into FLFShotScene::Shapes. */
	int32 ShapeIndex = -1;
	FVector Point = FVector::ZeroVector;
	/** Unit vector pointing out of the surface at Point. */
	FVector Normal = FVector::UpVector;
	/** Distance from the start of the stretch, in cm. */
	double Distance = 0.0;
	ELFSurface Surface = ELFSurface::Solid;
	ELFProp Prop = ELFProp::None;
	int32 Man = -1;
};

/**
 * Everything a round can meet, as plain shapes. The game draws these shapes and the
 * shot solver reads them, so the line on screen and the result can never disagree,
 * and a unit test can fire the same shots a player can.
 */
class FLFShotScene
{
public:
	TArray<FLFShape> Shapes;

	/**
	 * Finds the nearest enabled shape the segment From -> To enters from outside.
	 * A segment that starts inside a shape does not hit that shape.
	 * Shapes whose index is in Ignore are skipped. Returns false if nothing is hit.
	 */
	bool Trace(const FVector& From, const FVector& To, FLFSceneHit& OutHit, TConstArrayView<int32> Ignore = TConstArrayView<int32>()) const;

	/**
	 * True if a straight line From -> To is stopped by something that stops a man's shot:
	 * any enabled Solid or Metal shape. Glass, men and gun hands do not block.
	 */
	bool IsBlocked(const FVector& From, const FVector& To) const;

	/** Adds a shape and returns its index. */
	int32 Add(const FLFShape& Shape);
};
