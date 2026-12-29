#pragma once

#include "CoreMinimal.h"
#include "Rules/LFShotScene.h"
#include "Rules/LFTypes.h"

/** One place a man can shelter. */
struct FLFCoverSpot
{
	/** Where his feet are while he hides here. On the deck floor. */
	FVector Feet = FVector::ZeroVector;
	/** Where his feet are while he leans out to shoot: clear of the cover, in the open. */
	FVector LeanFeet = FVector::ZeroVector;
};

/** The covers one man works through, from the far end of the deck toward the player. */
struct FLFManLane
{
	/** Index 0 is where he starts. The last one is the flank: from there he has the angle on the player's cover. */
	FLFCoverSpot Covers[3];
};

/**
 * The ferry deck as one table, in world space (cm; +X is north, toward the saloon; Z is up).
 *
 * The deck is the south part of the ferryboat. The saloon is at its north end. The gangway
 * comes up onto the deck at its south end, so the men arrive in the south and press north,
 * and the player starts in the north with the saloon wall behind them.
 *
 * The game builds the visible deck from StaticShapes() and the shot solver reads the same
 * list, so what you see is exactly what a round can meet.
 */
namespace LFDeck
{
	/** Height of the deck floor above the ground at Z = 0. */
	inline constexpr double FloorZ = 100.0;

	/** The walkable deck floor, as a rectangle in X and Y at FloorZ. */
	FBox2D FloorBounds();

	/**
	 * Every fixed thing a round can meet: the floor, the rails, the saloon's south wall,
	 * the wheelhouse, each piece of cover, the bell, the winch, the anchor chain and the lamp.
	 * The same list every call.
	 */
	const TArray<FLFShape>& StaticShapes();
	/** Cargo can be crossed. Never include a rail, gate or line of machinery. */
	bool IsCargo(const FLFShape& Shape);

	/** Index into StaticShapes() of the first shape with this prop, or -1. */
	int32 FindProp(ELFProp Prop);
	/** Centre of the first shape with this prop. */
	FVector PropCentre(ELFProp Prop);

	/** The covers this man works through. */
	const FLFManLane& Lane(ELFMan Man);

	/** Where the player stands when the fight starts: feet on the floor, behind their own cover. */
	FVector PlayerStartFeet();
	/** Which way the player faces when the fight starts, in degrees of yaw (180 = south, toward the men). */
	double PlayerStartYaw();

	/** Where the gangway meets the deck (top) and the ground (bottom). Along its centre line, at floor level. */
	FVector GangwayTop();
	FVector GangwayBottom();
	inline constexpr double GangwayWidth = 220.0;

	// --- The size of a man, for the solver and for drawing him ---------------

	/** Full size of a man's body while he stands, runs or leans out. */
	inline const FVector BodyStanding(45.0, 60.0, 175.0);
	/** Full size while he crouches behind cover. */
	inline const FVector BodyCrouched(55.0, 60.0, 105.0);
	inline constexpr double HandRadius = 16.0;
	/** Height of his chest above his feet while standing and while crouched. */
	inline constexpr double ChestStanding = 125.0;
	inline constexpr double ChestCrouched = 70.0;
	/** Height above his feet of the gun when he leans out to shoot. */
	inline constexpr double GunHeight = 135.0;

	/**
	 * Centre of his gun hand while he draws behind cover: beside his body on the side away
	 * from the player's start, at hip height, so a straight line from the player's start
	 * cannot reach it and a bounce can.
	 */
	FVector DrawingHand(const FVector& Feet);

	/** Height of the player's chest (where the men aim) and eyes (where rounds leave) above their feet. */
	inline constexpr double PlayerChest = 110.0;
	inline constexpr double PlayerEye = 160.0;
}
