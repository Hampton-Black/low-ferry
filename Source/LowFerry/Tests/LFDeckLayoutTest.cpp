#include "Misc/AutomationTest.h"
#include "Rules/LFDeckLayout.h"
#include "Rules/LFShotScene.h"
#include "Rules/LFShotSolver.h"
#include "Rules/LFTuning.h"
#include "Rules/LFTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Helpers for this file only. The build merges .cpp files together, so they live in a
 * namespace named after the file.
 *
 * These tests prove the deck has the lines the design needs. Every scene is put together the
 * way FLFFightSim puts it together, so a line found here is a line the player can fire.
 */
namespace LFDeckLayoutTestPrivate
{
	/** Slack for comparing positions, in cm. */
	constexpr double Near = 0.01;

	const TCHAR* ManName(int32 Index)
	{
		static const TCHAR* const Names[LFManCount] = { TEXT("Teague"), TEXT("Pike"), TEXT("Marrow"), TEXT("Reese") };
		return LFIsManIndex(Index) ? Names[Index] : TEXT("nobody");
	}

	/** Where rounds leave from when the player has not moved since the fight began. */
	FVector StartEye()
	{
		return LFDeck::PlayerStartFeet() + FVector(0.0, 0.0, LFDeck::PlayerEye);
	}

	/** Where the men aim when the player has not moved since the fight began. */
	FVector StartChest()
	{
		return LFDeck::PlayerStartFeet() + FVector(0.0, 0.0, LFDeck::PlayerChest);
	}

	/** How one man stands in a scene. */
	struct FPose
	{
		FVector Feet = FVector::ZeroVector;
		bool bCrouched = true;
		/** His gun hand can be hit. */
		bool bDrawing = false;

		FVector Chest() const
		{
			return Feet + FVector(0.0, 0.0, bCrouched ? LFDeck::ChestCrouched : LFDeck::ChestStanding);
		}
	};

	/** All four men, indexed by ELFMan. */
	struct FLineUp
	{
		FPose Men[LFManCount];
	};

	/** Every man crouched behind the same numbered cover of his own lane. */
	FLineUp EveryoneAt(int32 Cover, bool bDrawing)
	{
		FLineUp LineUp;
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			LineUp.Men[Index].Feet = LFDeck::Lane(LFManAt(Index)).Covers[Cover].Feet;
			LineUp.Men[Index].bDrawing = bDrawing;
		}
		return LineUp;
	}

	/** The deck, then each man's body and hand: the same table FLFFightSim::Scene() gives. */
	FLFShotScene SceneWith(const FLineUp& LineUp)
	{
		FLFShotScene Scene;
		Scene.Shapes = LFDeck::StaticShapes();
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			const FPose& Pose = LineUp.Men[Index];
			const FVector& Size = Pose.bCrouched ? LFDeck::BodyCrouched : LFDeck::BodyStanding;

			FLFShape Body = FLFShape::Box(Pose.Feet + FVector(0.0, 0.0, Size.Z * 0.5), Size, ELFSurface::Man, ELFProp::None);
			Body.Man = Index;
			Scene.Add(Body);

			FLFShape Hand = FLFShape::Sphere(LFDeck::DrawingHand(Pose.Feet), LFDeck::HandRadius, ELFSurface::GunHand, ELFProp::None);
			Hand.Man = Index;
			Hand.bEnabled = Pose.bDrawing;
			Scene.Add(Hand);
		}
		return Scene;
	}

	/** The box around a shape, whatever its kind or turn. */
	FBox BoundsOf(const FLFShape& Shape)
	{
		if (Shape.bSphere)
		{
			return FBox(Shape.Center - FVector(Shape.Radius), Shape.Center + FVector(Shape.Radius));
		}

		const double YawRadians = Shape.YawDegrees * (UE_DOUBLE_PI / 180.0);
		const double CosYaw = FMath::Abs(FMath::Cos(YawRadians));
		const double SinYaw = FMath::Abs(FMath::Sin(YawRadians));
		const FVector Half(
			Shape.HalfSize.X * CosYaw + Shape.HalfSize.Y * SinYaw,
			Shape.HalfSize.X * SinYaw + Shape.HalfSize.Y * CosYaw,
			Shape.HalfSize.Z);
		return FBox(Shape.Center - Half, Shape.Center + Half);
	}

	/** The room a man's body takes with his feet at Feet. */
	FBox BodyBox(const FVector& Feet, bool bCrouched)
	{
		const FVector& Size = bCrouched ? LFDeck::BodyCrouched : LFDeck::BodyStanding;
		return FBox(Feet - FVector(Size.X * 0.5, Size.Y * 0.5, 0.0), Feet + FVector(Size.X * 0.5, Size.Y * 0.5, Size.Z));
	}

	/** True if the two boxes share some room. Touching faces do not count. */
	bool Overlap(const FBox& A, const FBox& B)
	{
		return A.Min.X < B.Max.X && B.Min.X < A.Max.X
			&& A.Min.Y < B.Max.Y && B.Min.Y < A.Max.Y
			&& A.Min.Z < B.Max.Z && B.Min.Z < A.Max.Z;
	}

	/** How far inside the floor rectangle a point is, in cm. Negative when it is outside. */
	double FloorMargin(const FVector& Point)
	{
		const FBox2D Floor = LFDeck::FloorBounds();
		return FMath::Min(
			FMath::Min(Point.X - Floor.Min.X, Floor.Max.X - Point.X),
			FMath::Min(Point.Y - Floor.Min.Y, Floor.Max.Y - Point.Y));
	}

	/** True if Body, placed at Feet, shares room with any fixed thing on the deck other than the floor it stands on. */
	bool StandsInsideSomething(const FVector& Feet, bool bCrouched)
	{
		const FBox Body = BodyBox(Feet, bCrouched);
		for (const FLFShape& Shape : LFDeck::StaticShapes())
		{
			if (Shape.Prop != ELFProp::Deck && Overlap(Body, BoundsOf(Shape)))
			{
				return true;
			}
		}
		return false;
	}
}

// --- The table itself ----------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFDeckTableTest, "LowFerry.Rules.Deck.Table", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFDeckTableTest::RunTest(const FString& Parameters)
{
	using namespace LFDeckLayoutTestPrivate;

	const TArray<FLFShape>& Shapes = LFDeck::StaticShapes();
	const FBox2D Floor = LFDeck::FloorBounds();
	const double FloorZ = LFDeck::FloorZ;

	TestTrue(TEXT("StaticShapes() gives the same list on every call"), &LFDeck::StaticShapes() == &Shapes);
	TestTrue(TEXT("the deck has shapes"), Shapes.Num() > 0);

	// The floor rectangle the design asks for.
	TestEqual(TEXT("the floor starts at X = 3000"), Floor.Min.X, 3000.0, Near);
	TestEqual(TEXT("the floor ends at X = 5600"), Floor.Max.X, 5600.0, Near);
	TestEqual(TEXT("the floor starts at Y = -800"), Floor.Min.Y, -800.0, Near);
	TestEqual(TEXT("the floor ends at Y = 800"), Floor.Max.Y, 800.0, Near);
	TestEqual(TEXT("the deck floor is 100 cm above the ground"), FloorZ, 100.0, Near);

	// Every prop the fight names is on the deck, and nothing has no prop at all.
	const ELFProp Wanted[] = { ELFProp::Bell, ELFProp::Winch, ELFProp::AnchorChain, ELFProp::Lamp, ELFProp::Wheelhouse, ELFProp::Cover, ELFProp::Deck, ELFProp::Other };
	for (const ELFProp Prop : Wanted)
	{
		const int32 Index = LFDeck::FindProp(Prop);
		if (TestTrue(*FString::Printf(TEXT("prop %d is on the deck"), static_cast<int32>(Prop)), Shapes.IsValidIndex(Index)))
		{
			TestEqual(*FString::Printf(TEXT("FindProp(%d) finds a shape with that prop"), static_cast<int32>(Prop)), Shapes[Index].Prop, Prop);
			TestEqual(*FString::Printf(TEXT("PropCentre(%d) is the centre of that shape"), static_cast<int32>(Prop)), LFDeck::PropCentre(Prop), Shapes[Index].Center, 0.01f);
			for (int32 Earlier = 0; Earlier < Index; ++Earlier)
			{
				TestTrue(*FString::Printf(TEXT("FindProp(%d) finds the first shape with that prop"), static_cast<int32>(Prop)), Shapes[Earlier].Prop != Prop);
			}
		}
	}
	TestEqual(TEXT("FindProp(None) finds nothing: every fixed shape has a prop"), LFDeck::FindProp(ELFProp::None), -1);

	int32 FloorCount = 0;
	for (const FLFShape& Shape : Shapes)
	{
		TestTrue(TEXT("every fixed shape is switched on"), Shape.bEnabled);
		TestEqual(TEXT("no fixed shape belongs to a man"), Shape.Man, -1);
		TestTrue(TEXT("no fixed shape is a man or a gun hand"), Shape.Surface != ELFSurface::Man && Shape.Surface != ELFSurface::GunHand);
		if (Shape.Prop == ELFProp::Deck)
		{
			++FloorCount;
		}
	}
	TestEqual(TEXT("the floor is one shape"), FloorCount, 1);

	// The floor: one solid box whose top is the deck and whose edges are the floor rectangle.
	const int32 FloorIndex = LFDeck::FindProp(ELFProp::Deck);
	if (Shapes.IsValidIndex(FloorIndex))
	{
		const FLFShape& FloorShape = Shapes[FloorIndex];
		const FBox Bounds = BoundsOf(FloorShape);
		TestFalse(TEXT("the floor is a box"), FloorShape.bSphere);
		TestEqual(TEXT("the floor is solid"), FloorShape.Surface, ELFSurface::Solid);
		TestEqual(TEXT("the top of the floor is at FloorZ"), Bounds.Max.Z, FloorZ, Near);
		TestEqual(TEXT("the floor box starts where the floor rectangle starts, in X"), Bounds.Min.X, Floor.Min.X, Near);
		TestEqual(TEXT("the floor box ends where the floor rectangle ends, in X"), Bounds.Max.X, Floor.Max.X, Near);
		TestEqual(TEXT("the floor box starts where the floor rectangle starts, in Y"), Bounds.Min.Y, Floor.Min.Y, Near);
		TestEqual(TEXT("the floor box ends where the floor rectangle ends, in Y"), Bounds.Max.Y, Floor.Max.Y, Near);
	}

	// The saloon's south wall runs along the north edge of the floor.
	const int32 WallIndex = LFDeck::FindProp(ELFProp::Other);
	if (Shapes.IsValidIndex(WallIndex))
	{
		const FBox Bounds = BoundsOf(Shapes[WallIndex]);
		TestEqual(TEXT("the saloon wall is solid"), Shapes[WallIndex].Surface, ELFSurface::Solid);
		TestEqual(TEXT("the saloon wall's south face is the north edge of the floor"), Bounds.Min.X, Floor.Max.X, Near);
		TestEqual(TEXT("the saloon wall starts at the west edge"), Bounds.Min.Y, Floor.Min.Y, Near);
		TestEqual(TEXT("the saloon wall ends at the east edge"), Bounds.Max.Y, Floor.Max.Y, Near);
		TestTrue(TEXT("the saloon wall stands well over head height"), Bounds.Max.Z >= FloorZ + 300.0);
	}

	// Metal and glass.
	const int32 BellIndex = LFDeck::FindProp(ELFProp::Bell);
	if (Shapes.IsValidIndex(BellIndex))
	{
		TestTrue(TEXT("the bell is a ball"), Shapes[BellIndex].bSphere);
		TestEqual(TEXT("the bell is metal"), Shapes[BellIndex].Surface, ELFSurface::Metal);
		TestTrue(TEXT("the bell hangs over head height, 200 to 260 cm above the floor"),
			Shapes[BellIndex].Center.Z >= FloorZ + 200.0 && Shapes[BellIndex].Center.Z <= FloorZ + 260.0);
	}

	const int32 LampIndex = LFDeck::FindProp(ELFProp::Lamp);
	if (Shapes.IsValidIndex(LampIndex))
	{
		TestTrue(TEXT("the lamp is a ball"), Shapes[LampIndex].bSphere);
		TestEqual(TEXT("the lamp is glass"), Shapes[LampIndex].Surface, ELFSurface::Glass);
		TestEqual(TEXT("the lamp's radius is 22 cm"), Shapes[LampIndex].Radius, 22.0, Near);
		TestTrue(TEXT("the lamp hangs 220 to 260 cm above the floor"),
			Shapes[LampIndex].Center.Z >= FloorZ + 220.0 && Shapes[LampIndex].Center.Z <= FloorZ + 260.0);
		TestTrue(TEXT("the lamp hangs near the middle of the deck"),
			FMath::Abs(Shapes[LampIndex].Center.X - Floor.GetCenter().X) <= 400.0 && FMath::Abs(Shapes[LampIndex].Center.Y - Floor.GetCenter().Y) <= 400.0);
	}

	const int32 WinchIndex = LFDeck::FindProp(ELFProp::Winch);
	if (Shapes.IsValidIndex(WinchIndex))
	{
		TestFalse(TEXT("the winch is a box"), Shapes[WinchIndex].bSphere);
		TestEqual(TEXT("the winch is metal"), Shapes[WinchIndex].Surface, ELFSurface::Metal);
	}

	const int32 ChainIndex = LFDeck::FindProp(ELFProp::AnchorChain);
	if (Shapes.IsValidIndex(ChainIndex))
	{
		const FVector Size = BoundsOf(Shapes[ChainIndex]).GetSize();
		TestFalse(TEXT("the anchor chain is a box"), Shapes[ChainIndex].bSphere);
		TestEqual(TEXT("the anchor chain is metal"), Shapes[ChainIndex].Surface, ELFSurface::Metal);
		TestTrue(TEXT("the anchor chain is long and thin: at least ten times longer than it is thick"),
			FMath::Max(Size.X, Size.Y) >= 10.0 * FMath::Min(Size.X, Size.Y));
	}

	const int32 WheelhouseIndex = LFDeck::FindProp(ELFProp::Wheelhouse);
	if (Shapes.IsValidIndex(WheelhouseIndex))
	{
		TestFalse(TEXT("the wheelhouse is a box"), Shapes[WheelhouseIndex].bSphere);
		TestEqual(TEXT("the wheelhouse is solid"), Shapes[WheelhouseIndex].Surface, ELFSurface::Solid);
	}

	// The player's end.
	const FVector Start = LFDeck::PlayerStartFeet();
	TestEqual(TEXT("the player starts on the floor"), Start.Z, FloorZ, Near);
	TestTrue(TEXT("the player starts inside the floor rectangle, at least 100 cm from every edge"), FloorMargin(Start) >= 100.0);
	TestTrue(TEXT("the player starts in the north quarter of the deck"), Start.X >= Floor.Max.X - (Floor.Max.X - Floor.Min.X) * 0.25);
	TestEqual(TEXT("the player starts facing south: yaw 180"), LFDeck::PlayerStartYaw(), 180.0, Near);
	TestFalse(TEXT("the player does not start inside anything"), StandsInsideSomething(Start, false));

	// The player's own crate is the first Cover in the list: chest high, just south of the start.
	const int32 CrateIndex = LFDeck::FindProp(ELFProp::Cover);
	if (Shapes.IsValidIndex(CrateIndex))
	{
		const FBox Bounds = BoundsOf(Shapes[CrateIndex]);
		TestEqual(TEXT("the player's crate is solid"), Shapes[CrateIndex].Surface, ELFSurface::Solid);
		TestEqual(TEXT("the top of the player's crate is 120 cm above the floor"), Bounds.Max.Z, FloorZ + 120.0, Near);
		TestEqual(TEXT("the player's crate stands on the floor"), Bounds.Min.Z, FloorZ, Near);
		TestTrue(TEXT("the player's crate is south of the player, within 150 cm"), Bounds.Max.X < Start.X && Bounds.Min.X > Start.X - 150.0);
		TestTrue(TEXT("the player's crate is in front of the player, not to one side"), Bounds.Min.Y < Start.Y && Bounds.Max.Y > Start.Y);
		TestTrue(TEXT("the player's crate is lower than the player's eye"), Bounds.Max.Z < Start.Z + LFDeck::PlayerEye);
		TestTrue(TEXT("the player's crate is higher than the player's chest"), Bounds.Max.Z > Start.Z + LFDeck::PlayerChest);
	}

	// The gangway.
	TestEqual(TEXT("the gangway meets the deck at (3000, 0, FloorZ)"), LFDeck::GangwayTop(), FVector(3000.0, 0.0, FloorZ), 0.01f);
	TestEqual(TEXT("the gangway reaches the ground"), LFDeck::GangwayBottom().Z, 0.0, Near);
	TestEqual(TEXT("the gangway runs straight south"), LFDeck::GangwayBottom().Y, LFDeck::GangwayTop().Y, Near);
	TestTrue(TEXT("the foot of the gangway is 400 to 600 cm south of the deck"),
		LFDeck::GangwayTop().X - LFDeck::GangwayBottom().X >= 400.0 && LFDeck::GangwayTop().X - LFDeck::GangwayBottom().X <= 600.0);

	// The rails: low, all the way round the open sides, with a gap where the gangway comes up.
	{
		FLFShotScene Scene;
		Scene.Shapes = Shapes;

		const double RailHigh = FloorZ + 45.0;
		const double OverRail = FloorZ + 110.0;
		const double HalfGap = LFDeck::GangwayWidth * 0.5;
		const double MidX = Floor.GetCenter().X;

		TestTrue(TEXT("the west rail stops a line at knee height"), Scene.IsBlocked(FVector(MidX, Floor.Min.Y + 100.0, RailHigh), FVector(MidX, Floor.Min.Y - 100.0, RailHigh)));
		TestTrue(TEXT("the east rail stops a line at knee height"), Scene.IsBlocked(FVector(MidX, Floor.Max.Y - 100.0, RailHigh), FVector(MidX, Floor.Max.Y + 100.0, RailHigh)));
		TestFalse(TEXT("the west rail is low: a line 110 cm above the floor passes over it"), Scene.IsBlocked(FVector(MidX, Floor.Min.Y + 100.0, OverRail), FVector(MidX, Floor.Min.Y - 100.0, OverRail)));
		TestFalse(TEXT("the east rail is low: a line 110 cm above the floor passes over it"), Scene.IsBlocked(FVector(MidX, Floor.Max.Y - 100.0, OverRail), FVector(MidX, Floor.Max.Y + 100.0, OverRail)));

		for (const double Side : { -1.0, 1.0 })
		{
			const double JustOutsideGap = Side * (HalfGap + 5.0);
			const double JustInsideGap = Side * (HalfGap - 5.0);
			const double NearCorner = Side * (Floor.Max.Y - 50.0);
			TestTrue(TEXT("the stern rail stops a line just beside the gangway gap"),
				Scene.IsBlocked(FVector(Floor.Min.X + 100.0, JustOutsideGap, RailHigh), FVector(Floor.Min.X - 100.0, JustOutsideGap, RailHigh)));
			TestTrue(TEXT("the stern rail stops a line near the corner"),
				Scene.IsBlocked(FVector(Floor.Min.X + 100.0, NearCorner, RailHigh), FVector(Floor.Min.X - 100.0, NearCorner, RailHigh)));
			TestFalse(TEXT("the gangway gap is open right up to its edge"),
				Scene.IsBlocked(FVector(Floor.Min.X + 100.0, JustInsideGap, RailHigh), FVector(Floor.Min.X - 100.0, JustInsideGap, RailHigh)));
		}
		TestFalse(TEXT("the gangway gap is open down its middle"),
			Scene.IsBlocked(FVector(Floor.Min.X + 100.0, 0.0, RailHigh), FVector(Floor.Min.X - 100.0, 0.0, RailHigh)));
	}

	return true;
}

// --- Everything is on the deck, with room to walk --------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFDeckBoundsTest, "LowFerry.Rules.Deck.Bounds", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFDeckBoundsTest::RunTest(const FString& Parameters)
{
	using namespace LFDeckLayoutTestPrivate;

	const TArray<FLFShape>& Shapes = LFDeck::StaticShapes();
	const FBox2D Floor = LFDeck::FloorBounds();
	const double FloorZ = LFDeck::FloorZ;

	for (int32 Index = 0; Index < Shapes.Num(); ++Index)
	{
		const FLFShape& Shape = Shapes[Index];
		const FBox Bounds = BoundsOf(Shape);

		TestTrue(*FString::Printf(TEXT("shape %d has some size"), Index), Bounds.GetSize().GetMin() > 0.0);
		TestTrue(*FString::Printf(TEXT("shape %d does not go below the ground"), Index), Bounds.Min.Z >= -Near);
		TestTrue(*FString::Printf(TEXT("shape %d is no higher than 500 cm above the floor"), Index), Bounds.Max.Z <= FloorZ + 500.0 + Near);
		TestTrue(*FString::Printf(TEXT("shape %d stays between the west and east edges of the floor"), Index),
			Bounds.Min.Y >= Floor.Min.Y - Near && Bounds.Max.Y <= Floor.Max.Y + Near);
		TestTrue(*FString::Printf(TEXT("shape %d does not go south of the floor"), Index), Bounds.Min.X >= Floor.Min.X - Near);

		if (Shape.Prop == ELFProp::Other)
		{
			// The saloon wall stands on the floor's north edge, outside the rectangle.
			TestTrue(*FString::Printf(TEXT("shape %d, the saloon wall, is within 100 cm of the floor's north edge"), Index), Bounds.Max.X <= Floor.Max.X + 100.0);
		}
		else
		{
			TestTrue(*FString::Printf(TEXT("shape %d does not go north of the floor"), Index), Bounds.Max.X <= Floor.Max.X + Near);
		}

		if (Shape.Prop != ELFProp::Deck)
		{
			TestTrue(*FString::Printf(TEXT("shape %d is on or above the floor, not sunk into it"), Index), Bounds.Min.Z >= FloorZ - Near);
		}
	}

	// The men's lanes.
	for (int32 Man = 0; Man < LFManCount; ++Man)
	{
		const FLFManLane& Lane = LFDeck::Lane(LFManAt(Man));
		for (int32 Cover = 0; Cover < LFTuning::CoversPerLane; ++Cover)
		{
			const FLFCoverSpot& Spot = Lane.Covers[Cover];
			const FVector Hand = LFDeck::DrawingHand(Spot.Feet);

			TestEqual(*FString::Printf(TEXT("%s at cover %d hides with his feet on the floor"), ManName(Man), Cover), Spot.Feet.Z, FloorZ, Near);
			TestEqual(*FString::Printf(TEXT("%s at cover %d leans out with his feet on the floor"), ManName(Man), Cover), Spot.LeanFeet.Z, FloorZ, Near);
			TestTrue(*FString::Printf(TEXT("%s at cover %d hides at least 40 cm inside the floor"), ManName(Man), Cover), FloorMargin(Spot.Feet) >= 40.0);
			TestTrue(*FString::Printf(TEXT("%s at cover %d leans out at least 40 cm inside the floor"), ManName(Man), Cover), FloorMargin(Spot.LeanFeet) >= 40.0);
			TestTrue(*FString::Printf(TEXT("%s at cover %d draws with his hand at least 40 cm inside the floor"), ManName(Man), Cover), FloorMargin(Hand) >= 40.0);
			TestTrue(*FString::Printf(TEXT("%s at cover %d draws with his hand above the floor"), ManName(Man), Cover), Hand.Z - LFDeck::HandRadius > FloorZ);
			TestTrue(*FString::Printf(TEXT("%s at cover %d steps at least 50 cm to lean out"), ManName(Man), Cover), FVector::Dist(Spot.Feet, Spot.LeanFeet) >= 50.0);

			TestFalse(*FString::Printf(TEXT("%s at cover %d does not crouch inside anything"), ManName(Man), Cover), StandsInsideSomething(Spot.Feet, true));
			TestFalse(*FString::Printf(TEXT("%s at cover %d does not lean out into anything"), ManName(Man), Cover), StandsInsideSomething(Spot.LeanFeet, false));

			// The hand is held on the far side of him from the player's start.
			const FVector Start = LFDeck::PlayerStartFeet();
			TestTrue(*FString::Printf(TEXT("%s at cover %d holds his drawing hand further from the player's start than his feet are"), ManName(Man), Cover),
				FVector::Dist2D(Hand, Start) > FVector::Dist2D(Spot.Feet, Start));

			if (Cover > 0)
			{
				TestTrue(*FString::Printf(TEXT("%s's cover %d is north of his cover %d: the lane presses toward the player"), ManName(Man), Cover, Cover - 1),
					Spot.Feet.X > Lane.Covers[Cover - 1].Feet.X);
			}
		}

		// The men come up from the south and the player waits in the north.
		TestTrue(*FString::Printf(TEXT("%s starts in the south half of the deck"), ManName(Man)), Lane.Covers[0].Feet.X < Floor.GetCenter().X);
		TestTrue(*FString::Printf(TEXT("%s's last cover is south of the player's start"), ManName(Man)),
			Lane.Covers[LFTuning::CoversPerLane - 1].Feet.X < LFDeck::PlayerStartFeet().X);
	}

	// Men do not share covers: no two men ever hide within reach of each other.
	for (int32 A = 0; A < LFManCount; ++A)
	{
		for (int32 B = A + 1; B < LFManCount; ++B)
		{
			for (int32 CoverA = 0; CoverA < LFTuning::CoversPerLane; ++CoverA)
			{
				for (int32 CoverB = 0; CoverB < LFTuning::CoversPerLane; ++CoverB)
				{
					const double Apart = FVector::Dist(LFDeck::Lane(LFManAt(A)).Covers[CoverA].Feet, LFDeck::Lane(LFManAt(B)).Covers[CoverB].Feet);
					TestTrue(*FString::Printf(TEXT("%s at cover %d and %s at cover %d hide at least 150 cm apart"), ManName(A), CoverA, ManName(B), CoverB), Apart >= 150.0);
				}
			}
		}
	}

	// The lanes are spread across the width: two men on each side of the centre line at every cover.
	for (int32 Cover = 0; Cover < LFTuning::CoversPerLane; ++Cover)
	{
		int32 West = 0;
		int32 East = 0;
		double MinY = Floor.Max.Y;
		double MaxY = Floor.Min.Y;
		for (int32 Man = 0; Man < LFManCount; ++Man)
		{
			const double Y = LFDeck::Lane(LFManAt(Man)).Covers[Cover].Feet.Y;
			West += Y < Floor.GetCenter().Y ? 1 : 0;
			East += Y > Floor.GetCenter().Y ? 1 : 0;
			MinY = FMath::Min(MinY, Y);
			MaxY = FMath::Max(MaxY, Y);
		}
		TestEqual(*FString::Printf(TEXT("at cover %d two men are west of the centre line"), Cover), West, 2);
		TestEqual(*FString::Printf(TEXT("at cover %d two men are east of the centre line"), Cover), East, 2);
		TestTrue(*FString::Printf(TEXT("at cover %d the men are spread over more than half the deck's width"), Cover), MaxY - MinY > (Floor.Max.Y - Floor.Min.Y) * 0.5);
	}

	return true;
}

// --- A crouched man is safe from a straight line ---------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFDeckHiddenTest, "LowFerry.Rules.Deck.Hidden", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFDeckHiddenTest::RunTest(const FString& Parameters)
{
	using namespace LFDeckLayoutTestPrivate;

	const FVector Eye = StartEye();

	for (int32 Cover = 0; Cover < LFTuning::CoversPerLane; ++Cover)
	{
		// Everyone drawing, so that a hand in the open would be found too.
		const FLineUp LineUp = EveryoneAt(Cover, true);
		const FLFShotScene Scene = SceneWith(LineUp);

		for (int32 Man = 0; Man < LFManCount; ++Man)
		{
			const FLFShotPlan AtChest = LFShotSolver::SolveStraight(Scene, Eye, LineUp.Men[Man].Chest());
			TestTrue(*FString::Printf(TEXT("%s crouched at cover %d: a straight line at his chest is a valid plan"), ManName(Man), Cover), AtChest.bValid);
			TestEqual(*FString::Printf(TEXT("%s crouched at cover %d: a straight line at his chest ends in nothing"), ManName(Man), Cover), AtChest.End, ELFShotEnd::Nothing);
			TestEqual(*FString::Printf(TEXT("%s crouched at cover %d: a straight line at his chest hits nobody"), ManName(Man), Cover), AtChest.Man, -1);
			TestEqual(*FString::Printf(TEXT("%s crouched at cover %d: a straight line at his chest does not bounce"), ManName(Man), Cover), AtChest.Bounces, 0);
			TestTrue(*FString::Printf(TEXT("%s crouched at cover %d: a straight line at his chest stops in cover"), ManName(Man), Cover),
				AtChest.Touched == TArray<ELFProp>({ ELFProp::Cover }));

			const FLFShotPlan AtHand = LFShotSolver::SolveStraight(Scene, Eye, LFDeck::DrawingHand(LineUp.Men[Man].Feet));
			TestEqual(*FString::Printf(TEXT("%s drawing at cover %d: a straight line at his hand ends in nothing"), ManName(Man), Cover), AtHand.End, ELFShotEnd::Nothing);
		}
	}

	return true;
}

// --- Every man can be reached off metal -------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFDeckBounceTest, "LowFerry.Rules.Deck.Bounce", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFDeckBounceTest::RunTest(const FString& Parameters)
{
	using namespace LFDeckLayoutTestPrivate;

	const FVector Eye = StartEye();

	// The deck as the fight has it when the men first show themselves: all four behind their
	// first cover, drawing.
	const FLFShotScene Drawing = SceneWith(EveryoneAt(0, true));
	// And a moment earlier, with nobody's hand out.
	const FLFShotScene Waiting = SceneWith(EveryoneAt(0, false));

	TestEqual(TEXT("the design allows two bounces"), LFTuning::MaxBounces, 2);

	for (int32 Man = 0; Man < LFManCount; ++Man)
	{
		for (const FLFShotScene* Scene : { &Drawing, &Waiting })
		{
			const TCHAR* When = Scene == &Drawing ? TEXT("while the men draw") : TEXT("while the men wait");

			FVector KillAim = FVector::ZeroVector;
			const bool bKill = LFShotSolver::FindAim(*Scene, Eye,
				[Man](const FLFShotPlan& Plan) { return Plan.End == ELFShotEnd::Killed && Plan.Man == Man && Plan.Bounces >= 1 && Plan.Bounces <= LFTuning::MaxBounces; },
				KillAim);
			if (TestTrue(*FString::Printf(TEXT("%s crouched at cover 0, %s: FindAim finds a one-or-two-bounce line that kills him"), ManName(Man), When), bKill))
			{
				const FLFShotPlan Plan = LFShotSolver::SolveStraight(*Scene, Eye, KillAim);
				TestTrue(*FString::Printf(TEXT("%s, %s: the kill line found is a valid plan"), ManName(Man), When), Plan.bValid);
				TestFalse(*FString::Printf(TEXT("%s, %s: the kill line found is not bent"), ManName(Man), When), Plan.bBent);
				TestEqual(*FString::Printf(TEXT("%s, %s: the kill line found ends with Killed"), ManName(Man), When), Plan.End, ELFShotEnd::Killed);
				TestEqual(*FString::Printf(TEXT("%s, %s: the kill line found kills him and nobody else"), ManName(Man), When), Plan.Man, Man);
				TestTrue(*FString::Printf(TEXT("%s, %s: the kill line found bounces once or twice"), ManName(Man), When), Plan.Bounces >= 1 && Plan.Bounces <= LFTuning::MaxBounces);
				TestEqual(*FString::Printf(TEXT("%s, %s: the kill line found touches one prop for each bounce"), ManName(Man), When), Plan.Touched.Num(), Plan.Bounces);
			}
		}

		FVector HandAim = FVector::ZeroVector;
		const bool bHand = LFShotSolver::FindAim(Drawing, Eye,
			[Man](const FLFShotPlan& Plan) { return Plan.End == ELFShotEnd::Disarmed && Plan.Man == Man && Plan.Bounces >= 1; },
			HandAim);
		if (TestTrue(*FString::Printf(TEXT("%s drawing at cover 0: FindAim finds a bounce line into his drawing hand"), ManName(Man)), bHand))
		{
			const FLFShotPlan Plan = LFShotSolver::SolveStraight(Drawing, Eye, HandAim);
			TestEqual(*FString::Printf(TEXT("%s: the hand line found ends with Disarmed"), ManName(Man)), Plan.End, ELFShotEnd::Disarmed);
			TestEqual(*FString::Printf(TEXT("%s: the hand line found disarms him and nobody else"), ManName(Man)), Plan.Man, Man);
			TestTrue(*FString::Printf(TEXT("%s: the hand line found bounces once or twice"), ManName(Man)), Plan.Bounces >= 1 && Plan.Bounces <= LFTuning::MaxBounces);
		}
	}

	// A hand can only be hit while its man is drawing.
	FVector NoAim = FVector::ZeroVector;
	TestFalse(TEXT("while nobody draws, FindAim finds no line that disarms anybody"),
		LFShotSolver::FindAim(Waiting, Eye, [](const FLFShotPlan& Plan) { return Plan.End == ELFShotEnd::Disarmed; }, NoAim));

	return true;
}

// --- Leaning out at the first two covers ---------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFDeckLeanTest, "LowFerry.Rules.Deck.Lean", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFDeckLeanTest::RunTest(const FString& Parameters)
{
	using namespace LFDeckLayoutTestPrivate;

	const FVector Eye = StartEye();
	const FVector Chest = StartChest();

	FLFShotScene Deck;
	Deck.Shapes = LFDeck::StaticShapes();

	// The player's own crate is the first Cover in the table. On its own it must be enough.
	FLFShotScene CrateOnly;
	const int32 CrateIndex = LFDeck::FindProp(ELFProp::Cover);
	if (!TestTrue(TEXT("the deck has a first Cover: the player's crate"), Deck.Shapes.IsValidIndex(CrateIndex)))
	{
		return true;
	}
	CrateOnly.Add(Deck.Shapes[CrateIndex]);

	const int32 LastCover = LFTuning::CoversPerLane - 1;
	for (int32 Man = 0; Man < LFManCount; ++Man)
	{
		for (int32 Cover = 0; Cover < LastCover; ++Cover)
		{
			const FVector LeanFeet = LFDeck::Lane(LFManAt(Man)).Covers[Cover].LeanFeet;
			const FVector Gun = LeanFeet + FVector(0.0, 0.0, LFDeck::GunHeight);

			TestTrue(*FString::Printf(TEXT("%s leaned out at cover %d: his line to the player's chest is blocked"), ManName(Man), Cover), Deck.IsBlocked(Gun, Chest));
			TestTrue(*FString::Printf(TEXT("%s leaned out at cover %d: the player's crate alone blocks his line to the player's chest"), ManName(Man), Cover), CrateOnly.IsBlocked(Gun, Chest));

			// And while he is out there, the player's eye line over the crate reaches him.
			FLineUp LineUp = EveryoneAt(0, false);
			LineUp.Men[Man].Feet = LeanFeet;
			LineUp.Men[Man].bCrouched = false;
			const FLFShotScene Scene = SceneWith(LineUp);

			const FLFShotPlan Plan = LFShotSolver::SolveStraight(Scene, Eye, LineUp.Men[Man].Chest());
			TestEqual(*FString::Printf(TEXT("%s leaned out at cover %d: a straight line from the player's eye at his chest ends with Killed"), ManName(Man), Cover), Plan.End, ELFShotEnd::Killed);
			TestEqual(*FString::Printf(TEXT("%s leaned out at cover %d: that line kills him and nobody else"), ManName(Man), Cover), Plan.Man, Man);
			TestEqual(*FString::Printf(TEXT("%s leaned out at cover %d: that line does not bounce"), ManName(Man), Cover), Plan.Bounces, 0);
			TestEqual(*FString::Printf(TEXT("%s leaned out at cover %d: that line touches nothing on the way"), ManName(Man), Cover), Plan.Touched.Num(), 0);
		}
	}

	return true;
}

// --- The last cover is the flank ------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFDeckFlankTest, "LowFerry.Rules.Deck.Flank", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFDeckFlankTest::RunTest(const FString& Parameters)
{
	using namespace LFDeckLayoutTestPrivate;

	const FVector Eye = StartEye();
	const FVector Chest = StartChest();

	FLFShotScene Deck;
	Deck.Shapes = LFDeck::StaticShapes();

	const int32 LastCover = LFTuning::CoversPerLane - 1;
	for (int32 Man = 0; Man < LFManCount; ++Man)
	{
		const FVector LeanFeet = LFDeck::Lane(LFManAt(Man)).Covers[LastCover].LeanFeet;
		const FVector Gun = LeanFeet + FVector(0.0, 0.0, LFDeck::GunHeight);

		TestFalse(*FString::Printf(TEXT("%s leaned out at his last cover: his line to the player's chest is clear"), ManName(Man)), Deck.IsBlocked(Gun, Chest));

		// He has the angle from a little either way too: the flank is not a single lucky spot.
		for (const double Nudge : { -20.0, 20.0 })
		{
			TestFalse(*FString::Printf(TEXT("%s leaned out at his last cover, %d cm along the deck: his line to the player's chest is clear"), ManName(Man), static_cast<int32>(Nudge)),
				Deck.IsBlocked(Gun + FVector(Nudge, 0.0, 0.0), Chest));
			TestFalse(*FString::Printf(TEXT("%s leaned out at his last cover, %d cm across the deck: his line to the player's chest is clear"), ManName(Man), static_cast<int32>(Nudge)),
				Deck.IsBlocked(Gun + FVector(0.0, Nudge, 0.0), Chest));
		}

		// The player can answer: out there he is open to a straight line.
		FLineUp LineUp = EveryoneAt(0, false);
		LineUp.Men[Man].Feet = LeanFeet;
		LineUp.Men[Man].bCrouched = false;
		const FLFShotPlan Plan = LFShotSolver::SolveStraight(SceneWith(LineUp), Eye, LineUp.Men[Man].Chest());
		TestEqual(*FString::Printf(TEXT("%s leaned out at his last cover: a straight line from the player's eye at his chest ends with Killed"), ManName(Man)), Plan.End, ELFShotEnd::Killed);
		TestEqual(*FString::Printf(TEXT("%s leaned out at his last cover: that line kills him and nobody else"), ManName(Man)), Plan.Man, Man);
	}

	return true;
}

// --- The showcase: off the bell, through the lamp, into a hand -------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFDeckShowcaseTest, "LowFerry.Rules.Deck.Showcase", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFDeckShowcaseTest::RunTest(const FString& Parameters)
{
	using namespace LFDeckLayoutTestPrivate;

	const FVector Eye = StartEye();
	const TArray<ELFProp> BellThenLamp({ ELFProp::Bell, ELFProp::Lamp });

	// Somewhere on the deck one man, drawing behind one of his covers, can be disarmed by a round
	// that comes off the bell and through the lamp. The others wait behind their first cover.
	int32 Found = 0;
	for (int32 Man = 0; Man < LFManCount; ++Man)
	{
		for (int32 Cover = 0; Cover < LFTuning::CoversPerLane; ++Cover)
		{
			FLineUp LineUp = EveryoneAt(0, false);
			LineUp.Men[Man].Feet = LFDeck::Lane(LFManAt(Man)).Covers[Cover].Feet;
			LineUp.Men[Man].bDrawing = true;
			const FLFShotScene Scene = SceneWith(LineUp);

			FVector Aim = FVector::ZeroVector;
			const bool bFound = LFShotSolver::FindAim(Scene, Eye,
				[&BellThenLamp](const FLFShotPlan& Plan) { return Plan.End == ELFShotEnd::Disarmed && Plan.Touched == BellThenLamp; },
				Aim);
			if (!bFound)
			{
				continue;
			}

			++Found;
			const FLFShotPlan Plan = LFShotSolver::SolveStraight(Scene, Eye, Aim);
			TestTrue(*FString::Printf(TEXT("showcase, %s at cover %d: the line found is a valid straight plan"), ManName(Man), Cover), Plan.bValid && !Plan.bBent);
			TestEqual(*FString::Printf(TEXT("showcase, %s at cover %d: the line ends with Disarmed"), ManName(Man), Cover), Plan.End, ELFShotEnd::Disarmed);
			TestEqual(*FString::Printf(TEXT("showcase, %s at cover %d: the man disarmed is the man drawing"), ManName(Man), Cover), Plan.Man, Man);
			TestEqual(*FString::Printf(TEXT("showcase, %s at cover %d: the line bounces once, off the bell"), ManName(Man), Cover), Plan.Bounces, 1);
			TestTrue(*FString::Printf(TEXT("showcase, %s at cover %d: the line touches the bell and then the lamp, and nothing else"), ManName(Man), Cover), Plan.Touched == BellThenLamp);
			TestTrue(*FString::Printf(TEXT("showcase, %s at cover %d: the line goes through the lamp, so firing it puts the lamp out"), ManName(Man), Cover), Plan.bThroughLamp);
			TestFalse(*FString::Printf(TEXT("showcase, %s at cover %d: the line does not meet the winch"), ManName(Man), Cover), Plan.bHitsWinch);
			TestEqual(*FString::Printf(TEXT("showcase, %s at cover %d: the plan has three points: muzzle, bell, hand"), ManName(Man), Cover), Plan.Points.Num(), 3);
		}
	}
	TestTrue(TEXT("for at least one man, FindAim finds a line off the bell, through the lamp and into his drawing hand"), Found >= 1);

	// The deck was laid out so that this is Pike, drawing behind his last cover.
	{
		const int32 Pike = LFIndex(ELFMan::Pike);
		const int32 LastCover = LFTuning::CoversPerLane - 1;

		FLineUp LineUp = EveryoneAt(0, false);
		LineUp.Men[Pike].Feet = LFDeck::Lane(ELFMan::Pike).Covers[LastCover].Feet;
		LineUp.Men[Pike].bDrawing = true;
		const FLFShotScene Scene = SceneWith(LineUp);

		FVector Aim = FVector::ZeroVector;
		const bool bFound = LFShotSolver::FindAim(Scene, Eye,
			[&BellThenLamp, Pike](const FLFShotPlan& Plan) { return Plan.End == ELFShotEnd::Disarmed && Plan.Man == Pike && Plan.Touched == BellThenLamp; },
			Aim);
		TestTrue(TEXT("Pike drawing at his last cover: FindAim finds the line off the bell, through the lamp and into his hand"), bFound);

		if (bFound)
		{
			// The same line, whatever the other three are doing: it passes over all of them.
			for (int32 OthersCover = 0; OthersCover < LFTuning::CoversPerLane; ++OthersCover)
			{
				FLineUp Others = EveryoneAt(OthersCover, false);
				Others.Men[Pike] = LineUp.Men[Pike];
				const FLFShotPlan Plan = LFShotSolver::SolveStraight(SceneWith(Others), Eye, Aim);
				TestTrue(*FString::Printf(TEXT("Pike's showcase line still disarms him with the other three at cover %d"), OthersCover),
					Plan.End == ELFShotEnd::Disarmed && Plan.Man == Pike && Plan.Touched == BellThenLamp);
			}
		}
		else
		{
			// Say whether the line is on the deck at all, to tell a moved bell from a changed search.
			// The window on the bell is well under a centimetre wide, so look closely around where
			// the round has to strike it: the side facing the player, a little toward Pike.
			const int32 BellIndex = LFDeck::FindProp(ELFProp::Bell);
			bool bNearby = false;
			if (Scene.Shapes.IsValidIndex(BellIndex))
			{
				const FLFShape& Bell = Scene.Shapes[BellIndex];
				const FVector Middle = Bell.Center + FVector(-Bell.Radius, -Bell.Radius * 0.5, 0.0);
				for (int32 StepY = -100; StepY <= 100 && !bNearby; ++StepY)
				{
					for (int32 StepZ = -100; StepZ <= 100 && !bNearby; ++StepZ)
					{
						const FLFShotPlan Plan = LFShotSolver::SolveStraight(Scene, Eye, Middle + FVector(0.0, StepY * 0.05, StepZ * 0.05));
						bNearby = Plan.End == ELFShotEnd::Disarmed && Plan.Man == Pike && Plan.Touched == BellThenLamp;
					}
				}
			}
			AddInfo(bNearby
				? TEXT("The bell-lamp-hand line to Pike is still on the deck, within 5 cm of where it was, but no FindAim aim point lands on it.")
				: TEXT("The bell-lamp-hand line to Pike is gone: the bell, the lamp, Pike's last cover or the drawing hand has moved."));
		}
	}

	return true;
}

// --- The two things that rattle everyone ----------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFDeckLampAndWinchTest, "LowFerry.Rules.Deck.LampAndWinch", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFDeckLampAndWinchTest::RunTest(const FString& Parameters)
{
	using namespace LFDeckLayoutTestPrivate;

	const FVector Eye = StartEye();

	for (int32 Cover = 0; Cover < LFTuning::CoversPerLane; ++Cover)
	{
		const FLFShotScene Scene = SceneWith(EveryoneAt(Cover, false));

		// The lamp can be shot out from the start, and that shot is free of blood.
		const FLFShotPlan Lamp = LFShotSolver::SolveStraight(Scene, Eye, LFDeck::PropCentre(ELFProp::Lamp));
		TestTrue(*FString::Printf(TEXT("men at cover %d: a straight line at the lamp's centre goes through the lamp"), Cover), Lamp.bThroughLamp);
		TestTrue(*FString::Printf(TEXT("men at cover %d: a straight line at the lamp's centre touches the lamp and nothing else"), Cover), Lamp.Touched == TArray<ELFProp>({ ELFProp::Lamp }));
		TestEqual(*FString::Printf(TEXT("men at cover %d: a straight line at the lamp's centre ends in nothing"), Cover), Lamp.End, ELFShotEnd::Nothing);
		TestEqual(*FString::Printf(TEXT("men at cover %d: a straight line at the lamp's centre does not bounce"), Cover), Lamp.Bounces, 0);

		// So can the winch be tripped without killing anyone.
		FVector WinchAim = FVector::ZeroVector;
		const bool bWinch = LFShotSolver::FindAim(Scene, Eye,
			[](const FLFShotPlan& Plan) { return Plan.bHitsWinch && Plan.End == ELFShotEnd::Nothing; },
			WinchAim);
		TestTrue(*FString::Printf(TEXT("men at cover %d: FindAim finds a line that meets the winch and hits nobody"), Cover), bWinch);
	}

	return true;
}

// --- A bent round can reach every man ---------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFDeckBendTest, "LowFerry.Rules.Deck.Bend", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFDeckBendTest::RunTest(const FString& Parameters)
{
	using namespace LFDeckLayoutTestPrivate;

	const FVector Eye = StartEye();

	for (int32 Cover = 0; Cover < LFTuning::CoversPerLane; ++Cover)
	{
		for (const bool bDrawing : { false, true })
		{
			const FLineUp LineUp = EveryoneAt(Cover, bDrawing);
			const FLFShotScene Scene = SceneWith(LineUp);
			const TCHAR* When = bDrawing ? TEXT("drawing") : TEXT("waiting");

			for (int32 Man = 0; Man < LFManCount; ++Man)
			{
				const FLFShotPlan Plan = LFShotSolver::SolveBend(Scene, Eye, Man, LineUp.Men[Man].Chest());
				TestTrue(*FString::Printf(TEXT("%s %s at cover %d: a bend from the player's start to his chest is clear"), ManName(Man), When, Cover), Plan.bValid);
				TestTrue(*FString::Printf(TEXT("%s %s at cover %d: the bend is a bent plan"), ManName(Man), When, Cover), Plan.bBent);
				TestEqual(*FString::Printf(TEXT("%s %s at cover %d: the bend ends with Killed"), ManName(Man), When, Cover), Plan.End, ELFShotEnd::Killed);
				TestEqual(*FString::Printf(TEXT("%s %s at cover %d: the bend kills him and nobody else"), ManName(Man), When, Cover), Plan.Man, Man);
				TestFalse(*FString::Printf(TEXT("%s %s at cover %d: the bend does not put the lamp out on the way"), ManName(Man), When, Cover), Plan.bThroughLamp);
			}
		}
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
