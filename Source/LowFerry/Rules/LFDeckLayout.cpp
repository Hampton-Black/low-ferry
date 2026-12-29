#include "Rules/LFDeckLayout.h"

#include "Rules/LFTuning.h"

/**
 * The ferry deck, laid out by hand. World space, cm: +X north, +Y east, Z up.
 *
 *            saloon wall (X = 5600)
 *      +-------------------------------+
 *      |              P          [WH]  |   P  the player, behind their own crate
 *      |   t2        ===        m2     |   WH the wheelhouse
 *      | p2                        r2  |   t/p/m/r 0..2  Teague, Pike, Marrow, Reese at their covers
 *      |                               |
 *      |          (bell)(lamp)         |   bell and lamp hang amidships
 *      |  p1   t1           m1   r1    |
 *      |                               |
 *      |  p0   t0           m0   r0    |
 *      | [== winch ==]    [= chain =]  |   metal along the stern rail, behind the men
 *      +-------------  G  -------------+   G  the gangway
 *            stern (X = 3000)
 *
 * How the lines work, so that nobody moves a crate and quietly breaks the fight:
 *
 * - Every cover stands on the line from the player's start to the man's feet, about a metre in
 *   front of him. A crouched man is hidden from the start. The metre is what lets a bent round
 *   come in beside the crate or over it.
 * - The winch and the anchor chain are flat metal facing north along the stern rail. A round
 *   fired between the crates of the far row comes back off them into a man's back, or into the
 *   hand he draws with. The winch serves the two men on the west side, the chain the two on the
 *   east. Their widths are chosen so that LFShotSolver::FindAim's own grid of aim points lands
 *   on those lines.
 * - A man who leans out at his first or second cover is in the open to the player's eye, and
 *   his own shot at the player's chest is stopped by the player's crate. From his last cover the
 *   angle is too wide for the crate: that line is clear.
 * - The bell is a ball, so it scatters. It hangs exactly where one of FindAim's aim points on it
 *   sends a round back through the lamp and into Pike's drawing hand at his last cover. That is
 *   why its centre is not a round number. Move the bell, the lamp, Pike's last cover, the
 *   player's start or the reach of a drawing hand, and that line has to be found again.
 *
 * All of this was searched and checked outside the engine before the numbers were written
 * down, and LowFerry.Rules.Deck checks it again on every test run.
 */
namespace LFDeckLayoutPrivate
{
	// --- The floor -----------------------------------------------------------

	constexpr double FloorMinX = 3000.0;
	constexpr double FloorMaxX = 5600.0;
	constexpr double FloorMinY = -800.0;
	constexpr double FloorMaxY = 800.0;

	constexpr double RailHeight = 90.0;
	constexpr double RailThickness = 10.0;

	constexpr double SaloonWallThickness = 40.0;
	constexpr double SaloonWallHeight = 400.0;

	// --- The player's end ------------------------------------------------------

	constexpr double PlayerStartX = 5300.0;
	constexpr double PlayerStartY = 0.0;

	/** The player's own crate: chest high, with its middle this far south of where they stand. */
	constexpr double PlayerCrateAhead = 90.0;
	constexpr double PlayerCrateSizeX = 60.0;
	constexpr double PlayerCrateSizeY = 140.0;
	constexpr double PlayerCrateHeight = 120.0;

	// --- Cover -----------------------------------------------------------------

	// Freight was loaded in separate lots. Shift the man's waiting and firing places
	// with the load. Keep the two end flanks (including Pike's bell line) anchored.
	struct FLoad
	{
		double ShiftX;
		double Yaw;
		double Height;
	};
	const FLoad Stowage[LFManCount][3] =
	{
		{{  25, -7, 128}, {-102,   9, 126}, {0,  -6, 133}},
		{{   0,  4, 125}, {  57,  -4, 128}, {0,   3, 130}},
		{{ -42,  5, 129}, {  85, -10, 136}, {0,   8, 127}},
		{{   0, -6, 129}, { -68,   5, 125}, {0,  -5, 132}}
	};

	/** One place to shelter: a crate, where the man crouches behind it, and where he steps out to shoot. */
	struct FSpot
	{
		/** Centre of the crate on the floor, and its size along X and Y. */
		double CoverX;
		double CoverY;
		double CoverSizeX;
		double CoverSizeY;
		double FeetX;
		double FeetY;
		double LeanX;
		double LeanY;
	};

	/**
	 * The two lanes of the west side, written with Y as a distance from the centre line.
	 * The east side is the same table mirrored. South to north: the far row, the middle row, the flank.
	 */
	const FSpot InnerLane[3] =
	{
		{ 3580.0, 316.0, 60.0, 120.0, 3450.0, 340.0, 3450.0, 240.0 },
		{ 4300.0, 348.0, 60.0, 120.0, 4180.0, 390.0, 4180.0, 290.0 },
		{ 5080.0, 380.0, 80.0, 80.0, 5032.0, 462.0, 5115.0, 510.0 }
	};

	const FSpot OuterLane[3] =
	{
		{ 3580.0, 595.0, 60.0, 120.0, 3450.0, 640.0, 3450.0, 540.0 },
		{ 4300.0, 536.0, 60.0, 120.0, 4180.0, 600.0, 4180.0, 700.0 },
		{ 5000.0, 600.0, 80.0, 80.0, 4958.0, 685.0, 5043.0, 728.0 }
	};

	/** Which lane a man takes and which side of the deck it is on (-1 west, +1 east). Indexed by ELFMan. */
	struct FLaneChoice
	{
		const FSpot* Lane;
		double Side;
	};

	const FLaneChoice LaneChoices[LFManCount] =
	{
		{ InnerLane, -1.0 },	// Teague
		{ OuterLane, -1.0 },	// Pike
		{ InnerLane, 1.0 },		// Marrow
		{ OuterLane, 1.0 }		// Reese
	};

	// --- Metal and glass -------------------------------------------------------
	// Plain numbers here, made into shapes when the table is built, so that nothing in this
	// file depends on the order in which globals come to life.

	/** The ship's bell: a ball. See the note at the top of the file before moving it. */
	constexpr double BellX = 4333.62;
	constexpr double BellY = -39.76;
	constexpr double BellHeight = 248.0;
	constexpr double BellRadius = 36.0;

	/** The lamp, on the line from the bell to Pike's last cover. */
	constexpr double LampX = 4419.0;
	constexpr double LampY = -118.0;
	constexpr double LampHeight = 238.0;
	constexpr double LampRadius = 22.0;

	/** The winch: a long drum along the stern rail, west of the gangway. Its north face is the mirror. */
	constexpr double WinchX = 3042.0;
	constexpr double WinchY = -448.0;
	constexpr double WinchSizeX = 60.0;
	constexpr double WinchSizeY = 364.0;
	constexpr double WinchSizeZ = 130.0;

	/** The anchor chain, hung in a long run along the stern rail, east of the gangway. */
	constexpr double ChainX = 3020.0;
	constexpr double ChainY = 436.5;
	constexpr double ChainSizeX = 12.0;
	constexpr double ChainSizeY = 355.0;
	constexpr double ChainSizeZ = 80.0;
	/** Height of the middle of the chain's run above the floor. */
	constexpr double ChainHeight = 65.0;

	/** The wheelhouse, in the north-east corner, out of every line that matters. */
	constexpr double WheelhouseX = 5420.0;
	constexpr double WheelhouseY = 620.0;
	constexpr double WheelhouseSizeXY = 300.0;
	constexpr double WheelhouseSizeZ = 300.0;

	// --- A drawing hand ----------------------------------------------------------

	/** How far behind him, away from the player's start, a man holds the hand he draws with. */
	constexpr double HandReach = 60.0;
	/** Height of that hand above his feet: at the hip of a crouched man. */
	constexpr double HandHipHeight = 50.0;

	// --- The gangway ---------------------------------------------------------------

	/** How far south of the deck's edge the gangway reaches the ground. */
	constexpr double GangwayRun = 500.0;

	/** The whole deck, built once. */
	struct FTable
	{
		TArray<FLFShape> Shapes;
		FLFManLane Lanes[LFManCount];
	};

	FTable BuildTable()
	{
		static_assert(LFTuning::CoversPerLane == 3, "FLFManLane holds three covers: the lane tables in this file must match LFTuning::CoversPerLane.");

		FTable Table;
		const double FloorZ = LFDeck::FloorZ;
		const double MidX = (FloorMinX + FloorMaxX) * 0.5;
		const double MidY = (FloorMinY + FloorMaxY) * 0.5;
		const double LengthX = FloorMaxX - FloorMinX;
		const double WidthY = FloorMaxY - FloorMinY;

		// The floor: one box from the ground up to the planks.
		Table.Shapes.Add(FLFShape::Box(FVector(MidX, MidY, FloorZ * 0.5), FVector(LengthX, WidthY, FloorZ), ELFSurface::Solid, ELFProp::Deck));

		// The saloon's south wall, standing on the deck's north edge.
		Table.Shapes.Add(FLFShape::Box(
			FVector(FloorMaxX + SaloonWallThickness * 0.5, MidY, FloorZ + SaloonWallHeight * 0.5),
			FVector(SaloonWallThickness, WidthY, SaloonWallHeight),
			ELFSurface::Solid, ELFProp::Other));

		Table.Shapes.Add(FLFShape::Box(
			FVector(WheelhouseX, WheelhouseY, FloorZ + WheelhouseSizeZ * 0.5),
			FVector(WheelhouseSizeXY, WheelhouseSizeXY, WheelhouseSizeZ),
			ELFSurface::Solid, ELFProp::Wheelhouse));

		// The player's own crate. It is the first Cover in the list.
		Table.Shapes.Add(FLFShape::Box(
			FVector(PlayerStartX - PlayerCrateAhead, PlayerStartY, FloorZ + PlayerCrateHeight * 0.5),
			FVector(PlayerCrateSizeX, PlayerCrateSizeY, PlayerCrateHeight),
			ELFSurface::Solid, ELFProp::Cover));

		// The men's lanes and the crates they shelter behind.
		for (int32 ManIndex = 0; ManIndex < LFManCount; ++ManIndex)
		{
			const FLaneChoice& Choice = LaneChoices[ManIndex];
			for (int32 CoverIndex = 0; CoverIndex < LFTuning::CoversPerLane; ++CoverIndex)
			{
				const FSpot& Spot = Choice.Lane[CoverIndex];
				const FLoad& Load = Stowage[ManIndex][CoverIndex];

				Table.Shapes.Add(FLFShape::Box(
					FVector(Spot.CoverX + Load.ShiftX, Spot.CoverY * Choice.Side, FloorZ + Load.Height * 0.5),
					FVector(Spot.CoverSizeX, Spot.CoverSizeY, Load.Height),
					ELFSurface::Solid, ELFProp::Cover, Load.Yaw));

				FLFCoverSpot& Out = Table.Lanes[ManIndex].Covers[CoverIndex];
				Out.Feet = FVector(Spot.FeetX + Load.ShiftX, Spot.FeetY * Choice.Side, FloorZ);
				Out.LeanFeet = FVector(Spot.LeanX + Load.ShiftX, Spot.LeanY * Choice.Side, FloorZ);
			}
		}

		// Low rails down both sides and across the stern, with a gap for the gangway.
		const double RailZ = FloorZ + RailHeight * 0.5;
		const double HalfRail = RailThickness * 0.5;
		const double HalfGap = LFDeck::GangwayWidth * 0.5;
		const double SternRailLength = FloorMaxY - HalfGap;
		const double SternRailMidY = (FloorMaxY + HalfGap) * 0.5;
		Table.Shapes.Add(FLFShape::Box(FVector(MidX, FloorMinY + HalfRail, RailZ), FVector(LengthX, RailThickness, RailHeight), ELFSurface::Solid, ELFProp::Cover));
		Table.Shapes.Add(FLFShape::Box(FVector(MidX, FloorMaxY - HalfRail, RailZ), FVector(LengthX, RailThickness, RailHeight), ELFSurface::Solid, ELFProp::Cover));
		Table.Shapes.Add(FLFShape::Box(FVector(FloorMinX + HalfRail, -SternRailMidY, RailZ), FVector(RailThickness, SternRailLength, RailHeight), ELFSurface::Solid, ELFProp::Cover));
		Table.Shapes.Add(FLFShape::Box(FVector(FloorMinX + HalfRail, SternRailMidY, RailZ), FVector(RailThickness, SternRailLength, RailHeight), ELFSurface::Solid, ELFProp::Cover));

		// Metal, then glass.
		Table.Shapes.Add(FLFShape::Sphere(FVector(BellX, BellY, FloorZ + BellHeight), BellRadius, ELFSurface::Metal, ELFProp::Bell));
		Table.Shapes.Add(FLFShape::Box(
			FVector(WinchX, WinchY, FloorZ + WinchSizeZ * 0.5),
			FVector(WinchSizeX, WinchSizeY, WinchSizeZ),
			ELFSurface::Metal, ELFProp::Winch));
		Table.Shapes.Add(FLFShape::Box(
			FVector(ChainX, ChainY, FloorZ + ChainHeight),
			FVector(ChainSizeX, ChainSizeY, ChainSizeZ),
			ELFSurface::Metal, ELFProp::AnchorChain));
		Table.Shapes.Add(FLFShape::Sphere(FVector(LampX, LampY, FloorZ + LampHeight), LampRadius, ELFSurface::Glass, ELFProp::Lamp));

		return Table;
	}

	const FTable& Table()
	{
		static const FTable TheTable = BuildTable();
		return TheTable;
	}
}

namespace LFDeck
{
	bool IsCargo(const FLFShape& Shape)
	{
		return Shape.Prop == ELFProp::Cover && !Shape.bSphere && Shape.HalfSize.Z * 2.0 > LFDeckLayoutPrivate::RailHeight;
	}

	FBox2D FloorBounds()
	{
		return FBox2D(
			FVector2D(LFDeckLayoutPrivate::FloorMinX, LFDeckLayoutPrivate::FloorMinY),
			FVector2D(LFDeckLayoutPrivate::FloorMaxX, LFDeckLayoutPrivate::FloorMaxY));
	}

	const TArray<FLFShape>& StaticShapes()
	{
		return LFDeckLayoutPrivate::Table().Shapes;
	}

	int32 FindProp(ELFProp Prop)
	{
		const TArray<FLFShape>& Shapes = StaticShapes();
		for (int32 Index = 0; Index < Shapes.Num(); ++Index)
		{
			if (Shapes[Index].Prop == Prop)
			{
				return Index;
			}
		}
		return -1;
	}

	FVector PropCentre(ELFProp Prop)
	{
		const int32 Index = FindProp(Prop);
		return Index >= 0 ? StaticShapes()[Index].Center : FVector::ZeroVector;
	}

	const FLFManLane& Lane(ELFMan Man)
	{
		const int32 Index = FMath::Clamp(LFIndex(Man), 0, LFManCount - 1);
		return LFDeckLayoutPrivate::Table().Lanes[Index];
	}

	FVector PlayerStartFeet()
	{
		return FVector(LFDeckLayoutPrivate::PlayerStartX, LFDeckLayoutPrivate::PlayerStartY, FloorZ);
	}

	double PlayerStartYaw()
	{
		return 180.0;
	}

	FVector GangwayTop()
	{
		return FVector(LFDeckLayoutPrivate::FloorMinX, 0.0, FloorZ);
	}

	FVector GangwayBottom()
	{
		return FVector(LFDeckLayoutPrivate::FloorMinX - LFDeckLayoutPrivate::GangwayRun, 0.0, 0.0);
	}

	FVector DrawingHand(const FVector& Feet)
	{
		// Level direction from the player's start to the man: his far side.
		const FVector Start = PlayerStartFeet();
		FVector Away(Feet.X - Start.X, Feet.Y - Start.Y, 0.0);
		if (!Away.Normalize())
		{
			// Standing on the player's start: south will do.
			Away = FVector(-1.0, 0.0, 0.0);
		}

		return Feet + Away * LFDeckLayoutPrivate::HandReach + FVector(0.0, 0.0, LFDeckLayoutPrivate::HandHipHeight);
	}
}
