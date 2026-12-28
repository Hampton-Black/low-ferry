#include "Misc/AutomationTest.h"

#include "Rules/LFShotScene.h"
#include "Rules/LFShotSolver.h"
#include "Rules/LFTuning.h"
#include "Rules/LFTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * Every scene here is built by hand in empty space, in round numbers, so that each expected
 * point can be worked out on paper. Distances are in cm and are checked to 0.01 cm.
 */
namespace LFShotSolverTestPrivate
{
	constexpr double Tolerance = 0.01;
	constexpr float VectorTolerance = 0.01f;

	/** A standing man's body, 60 x 60 x 180, centred on Center. */
	FLFShape ManBox(const FVector& Center, int32 Man)
	{
		FLFShape Shape = FLFShape::Box(Center, FVector(60.0, 60.0, 180.0), ELFSurface::Man, ELFProp::None);
		Shape.Man = Man;
		return Shape;
	}

	/** A man's gun hand: a ball of radius 16. */
	FLFShape HandBall(const FVector& Center, int32 Man)
	{
		FLFShape Shape = FLFShape::Sphere(Center, 16.0, ELFSurface::GunHand, ELFProp::None);
		Shape.Man = Man;
		return Shape;
	}

	/**
	 * A metal plate standing at (500, 0, 0), turned 45 degrees, 20 thick. A round flying along +X
	 * from the origin meets its near face at X = 500 - 10 * sqrt(2) and is turned to fly along -Y.
	 */
	FLFShape MirrorPlate(ELFProp Prop)
	{
		return FLFShape::Box(FVector(500.0, 0.0, 0.0), FVector(20.0, 200.0, 200.0), ELFSurface::Metal, Prop, 45.0);
	}

	/** A point Distance away from the origin, Degrees round from +X toward +Y, level. */
	FVector AtAngle(double Degrees, double Distance)
	{
		const double Radians = Degrees * (UE_DOUBLE_PI / 180.0);
		return FVector(Distance * FMath::Cos(Radians), Distance * FMath::Sin(Radians), 0.0);
	}
}

// ---------------------------------------------------------------------------------------------
// The scene: what a straight stretch meets.
// ---------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFShotTraceTest, "LowFerry.Rules.Shot.Trace",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFShotTraceTest::RunTest(const FString& Parameters)
{
	using LFShotSolverTestPrivate::Tolerance;
	using LFShotSolverTestPrivate::VectorTolerance;

	const double Root2 = FMath::Sqrt(2.0);
	const FVector Origin = FVector::ZeroVector;
	const FVector FarAlongX(1000.0, 0.0, 0.0);

	// A box square to the world, met end on, from above, and not reached.
	{
		FLFShotScene Scene;
		FLFShape Crate = FLFShape::Box(FVector(200.0, 0.0, 0.0), FVector(100.0, 100.0, 100.0), ELFSurface::Solid, ELFProp::Cover);
		Crate.Man = 3;
		const int32 CrateIndex = Scene.Add(Crate);
		TestEqual(TEXT("the first shape added has index 0"), CrateIndex, 0);

		FLFSceneHit Hit;
		TestTrue(TEXT("a stretch along +X meets the box"), Scene.Trace(Origin, FarAlongX, Hit));
		TestEqual(TEXT("box: shape index is the crate's"), Hit.ShapeIndex, CrateIndex);
		TestEqual(TEXT("box: hit point is (150, 0, 0), on the near face"), Hit.Point, FVector(150.0, 0.0, 0.0), VectorTolerance);
		TestEqual(TEXT("box: normal is -X, out of the near face"), Hit.Normal, FVector(-1.0, 0.0, 0.0), VectorTolerance);
		TestEqual(TEXT("box: distance is 150"), Hit.Distance, 150.0, Tolerance);
		TestEqual(TEXT("box: the hit carries the shape's surface, Solid"), Hit.Surface, ELFSurface::Solid);
		TestEqual(TEXT("box: the hit carries the shape's prop, Cover"), Hit.Prop, ELFProp::Cover);
		TestEqual(TEXT("box: the hit carries the shape's man index, 3"), Hit.Man, 3);

		FLFSceneHit FromAbove;
		TestTrue(TEXT("a stretch straight down meets the box"), Scene.Trace(FVector(200.0, 10.0, 300.0), FVector(200.0, 10.0, -300.0), FromAbove));
		TestEqual(TEXT("box from above: hit point is (200, 10, 50), on the top face"), FromAbove.Point, FVector(200.0, 10.0, 50.0), VectorTolerance);
		TestEqual(TEXT("box from above: normal is +Z"), FromAbove.Normal, FVector(0.0, 0.0, 1.0), VectorTolerance);
		TestEqual(TEXT("box from above: distance is 250"), FromAbove.Distance, 250.0, Tolerance);

		FLFSceneHit Short;
		TestFalse(TEXT("a stretch that stops at X = 100 does not reach a box that starts at X = 150"), Scene.Trace(Origin, FVector(100.0, 0.0, 0.0), Short));
		TestFalse(TEXT("a stretch that passes beside the box misses it"), Scene.Trace(FVector(0.0, 80.0, 0.0), FVector(1000.0, 80.0, 0.0), Short));
	}

	// The same box turned 45 degrees: its faces now look along the diagonals.
	{
		FLFShotScene Scene;
		Scene.Add(FLFShape::Box(FVector(200.0, 0.0, 0.0), FVector(100.0, 100.0, 100.0), ELFSurface::Solid, ELFProp::Cover, 45.0));

		// Along Y = 20 the round meets the face that looks toward -X and +Y.
		// That face is the plane Y - X = 50 * sqrt(2) - 200, so X = 220 - 50 * sqrt(2).
		const double ExpectedX = 220.0 - 50.0 * Root2;

		FLFSceneHit Hit;
		TestTrue(TEXT("a stretch along +X at Y = 20 meets the turned box"), Scene.Trace(FVector(0.0, 20.0, 0.0), FVector(1000.0, 20.0, 0.0), Hit));
		TestEqual(TEXT("turned box: hit point is (220 - 50 * sqrt(2), 20, 0)"), Hit.Point, FVector(ExpectedX, 20.0, 0.0), VectorTolerance);
		TestEqual(TEXT("turned box: normal is (-1, 1, 0) / sqrt(2)"), Hit.Normal, FVector(-0.5 * Root2, 0.5 * Root2, 0.0), VectorTolerance);
		TestEqual(TEXT("turned box: distance is 220 - 50 * sqrt(2)"), Hit.Distance, ExpectedX, Tolerance);
		TestEqual(TEXT("turned box: normal is unit length"), Hit.Normal.Size(), 1.0, 1.0e-6);

		// Square to the world the box reaches only as far as Y = 50. Turned, its corner reaches out to
		// 50 * sqrt(2) = 70.7, so a round along Y = 60 meets it and a round along Y = 75 does not.
		FLFSceneHit Corner;
		TestTrue(TEXT("turned box: its corner reaches Y = 60"), Scene.Trace(FVector(0.0, 60.0, 0.0), FVector(1000.0, 60.0, 0.0), Corner));
		TestFalse(TEXT("turned box: its corner does not reach Y = 75"), Scene.Trace(FVector(0.0, 75.0, 0.0), FVector(1000.0, 75.0, 0.0), Corner));

		// A point 60 short of the centre along X is outside the square box but inside the turned one.
		FLFSceneHit Inside;
		TestFalse(TEXT("a stretch starting inside the turned box does not hit it"), Scene.Trace(FVector(140.0, 0.0, 0.0), FVector(1000.0, 0.0, 0.0), Inside));
	}

	// Which way a box turns: a positive yaw carries its +X toward +Y. A plank 400 long and 20 wide,
	// turned 30 degrees, lies along (cos 30, sin 30), so it is under (100, 100 / sqrt(3)) and not
	// under the same point mirrored in Y.
	{
		FLFShotScene Scene;
		Scene.Add(FLFShape::Box(FVector::ZeroVector, FVector(400.0, 20.0, 100.0), ELFSurface::Solid, ELFProp::Cover, 30.0));

		const double OnThePlank = 100.0 / FMath::Sqrt(3.0);

		FLFSceneHit Hit;
		TestTrue(TEXT("plank at 30 degrees: a stretch straight down over (100, 57.7) meets it"), Scene.Trace(FVector(100.0, OnThePlank, 300.0), FVector(100.0, OnThePlank, -300.0), Hit));
		TestEqual(TEXT("plank at 30 degrees: hit point is on its top, Z = 50"), Hit.Point, FVector(100.0, OnThePlank, 50.0), VectorTolerance);
		TestEqual(TEXT("plank at 30 degrees: normal is +Z"), Hit.Normal, FVector(0.0, 0.0, 1.0), VectorTolerance);
		TestEqual(TEXT("plank at 30 degrees: distance is 250"), Hit.Distance, 250.0, Tolerance);

		FLFSceneHit Mirrored;
		TestFalse(TEXT("plank at 30 degrees: a stretch straight down over (100, -57.7) misses it"), Scene.Trace(FVector(100.0, -OnThePlank, 300.0), FVector(100.0, -OnThePlank, -300.0), Mirrored));

		// Along its length the plank's side face looks along (-sin 30, cos 30) = (-0.5, sqrt(3) / 2).
		// A round flying down that normal toward the plank's middle stops 10 short of the centre line.
		const FVector SideNormal(-0.5, 0.5 * FMath::Sqrt(3.0), 0.0);
		FLFSceneHit Side;
		TestTrue(TEXT("plank at 30 degrees: a stretch square on to its side meets it"), Scene.Trace(SideNormal * 200.0, SideNormal * -200.0, Side));
		TestEqual(TEXT("plank at 30 degrees: side hit point is 10 out from the centre line"), Side.Point, SideNormal * 10.0, VectorTolerance);
		TestEqual(TEXT("plank at 30 degrees: side normal is (-0.5, sqrt(3) / 2, 0)"), Side.Normal, SideNormal, VectorTolerance);
		TestEqual(TEXT("plank at 30 degrees: side distance is 190"), Side.Distance, 190.0, Tolerance);
	}

	// A ball, met dead centre and off centre.
	{
		FLFShotScene Scene;
		Scene.Add(FLFShape::Sphere(FVector(300.0, 0.0, 0.0), 50.0, ELFSurface::Metal, ELFProp::Bell));

		FLFSceneHit Hit;
		TestTrue(TEXT("a stretch along +X meets the ball"), Scene.Trace(Origin, FarAlongX, Hit));
		TestEqual(TEXT("ball: hit point is (250, 0, 0)"), Hit.Point, FVector(250.0, 0.0, 0.0), VectorTolerance);
		TestEqual(TEXT("ball: normal is -X"), Hit.Normal, FVector(-1.0, 0.0, 0.0), VectorTolerance);
		TestEqual(TEXT("ball: distance is 250"), Hit.Distance, 250.0, Tolerance);
		TestEqual(TEXT("ball: the hit carries the shape's surface, Metal"), Hit.Surface, ELFSurface::Metal);
		TestEqual(TEXT("ball: the hit carries the shape's prop, Bell"), Hit.Prop, ELFProp::Bell);
		TestEqual(TEXT("ball: no man on a prop, -1"), Hit.Man, -1);

		// 30 off centre on a radius of 50 is a 3-4-5 triangle: the round goes in 40 short of the centre.
		FLFSceneHit OffCentre;
		TestTrue(TEXT("a stretch along +X at Y = 30 meets the ball"), Scene.Trace(FVector(0.0, 30.0, 0.0), FVector(1000.0, 30.0, 0.0), OffCentre));
		TestEqual(TEXT("ball off centre: hit point is (260, 30, 0)"), OffCentre.Point, FVector(260.0, 30.0, 0.0), VectorTolerance);
		TestEqual(TEXT("ball off centre: normal is (-0.8, 0.6, 0)"), OffCentre.Normal, FVector(-0.8, 0.6, 0.0), VectorTolerance);
		TestEqual(TEXT("ball off centre: distance is 260"), OffCentre.Distance, 260.0, Tolerance);

		FLFSceneHit Miss;
		TestFalse(TEXT("a stretch at Y = 51 passes a ball of radius 50"), Scene.Trace(FVector(0.0, 51.0, 0.0), FVector(1000.0, 51.0, 0.0), Miss));
		TestFalse(TEXT("a stretch pointing away from the ball misses it"), Scene.Trace(Origin, FVector(-1000.0, 0.0, 0.0), Miss));
	}

	// A stretch that starts inside a shape does not hit that shape, but still hits the next one.
	{
		FLFShotScene Scene;
		Scene.Add(FLFShape::Box(FVector(200.0, 0.0, 0.0), FVector(100.0, 100.0, 100.0), ELFSurface::Solid, ELFProp::Cover));

		FLFSceneHit Hit;
		TestFalse(TEXT("a stretch starting inside the box does not hit it"), Scene.Trace(FVector(200.0, 0.0, 0.0), FarAlongX, Hit));
		TestFalse(TEXT("a stretch starting inside the box, off centre and at a slant, does not hit it"), Scene.Trace(FVector(160.0, 40.0, -40.0), FVector(1000.0, 500.0, 300.0), Hit));

		const int32 Ball = Scene.Add(FLFShape::Sphere(FVector(500.0, 0.0, 0.0), 50.0, ELFSurface::Solid, ELFProp::Other));
		TestTrue(TEXT("starting inside the box, the stretch still meets the ball beyond it"), Scene.Trace(FVector(200.0, 0.0, 0.0), FarAlongX, Hit));
		TestEqual(TEXT("it is the ball that is hit, not the box it started in"), Hit.ShapeIndex, Ball);
		TestEqual(TEXT("the ball is 250 from a start at X = 200"), Hit.Distance, 250.0, Tolerance);

		FLFSceneHit InBall;
		TestFalse(TEXT("a stretch starting inside the ball does not hit it"), Scene.Trace(FVector(500.0, 0.0, 0.0), FarAlongX, InBall));
	}

	// Nearest wins, whatever the order in the list; ties go to the lower index;
	// a shape that is switched off or on the ignore list is not there.
	{
		FLFShotScene Scene;
		const int32 FarBall = Scene.Add(FLFShape::Sphere(FVector(600.0, 0.0, 0.0), 50.0, ELFSurface::Solid, ELFProp::Other));
		const int32 NearBox = Scene.Add(FLFShape::Box(FVector(200.0, 0.0, 0.0), FVector(100.0, 100.0, 100.0), ELFSurface::Solid, ELFProp::Cover));
		const int32 SameBox = Scene.Add(FLFShape::Box(FVector(200.0, 0.0, 0.0), FVector(100.0, 100.0, 100.0), ELFSurface::Glass, ELFProp::Lamp));

		FLFSceneHit Hit;
		TestTrue(TEXT("a stretch through two shapes hits something"), Scene.Trace(Origin, FarAlongX, Hit));
		TestEqual(TEXT("the nearer box wins over the ball listed before it, and the lower index wins the exact tie"), Hit.ShapeIndex, NearBox);
		TestEqual(TEXT("nearest: distance is 150"), Hit.Distance, 150.0, Tolerance);

		const TArray<int32> IgnoreNear = { NearBox };
		TestTrue(TEXT("with the near box ignored the stretch still hits"), Scene.Trace(Origin, FarAlongX, Hit, IgnoreNear));
		TestEqual(TEXT("with the near box ignored, the box in the same place is hit"), Hit.ShapeIndex, SameBox);

		const TArray<int32> IgnoreBoxes = { NearBox, SameBox };
		TestTrue(TEXT("with both boxes ignored the stretch still hits"), Scene.Trace(Origin, FarAlongX, Hit, IgnoreBoxes));
		TestEqual(TEXT("with both boxes ignored, the ball is hit"), Hit.ShapeIndex, FarBall);
		TestEqual(TEXT("the ball is 550 away"), Hit.Distance, 550.0, Tolerance);

		const TArray<int32> IgnoreAll = { FarBall, NearBox, SameBox };
		TestFalse(TEXT("with every shape ignored nothing is hit"), Scene.Trace(Origin, FarAlongX, Hit, IgnoreAll));

		Scene.Shapes[NearBox].bEnabled = false;
		Scene.Shapes[SameBox].bEnabled = false;
		TestTrue(TEXT("with both boxes switched off the stretch still hits"), Scene.Trace(Origin, FarAlongX, Hit));
		TestEqual(TEXT("a switched-off shape is skipped: the ball is hit"), Hit.ShapeIndex, FarBall);

		Scene.Shapes[FarBall].bEnabled = false;
		TestFalse(TEXT("with every shape switched off nothing is hit"), Scene.Trace(Origin, FarAlongX, Hit));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFShotIsBlockedTest, "LowFerry.Rules.Shot.IsBlocked",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFShotIsBlockedTest::RunTest(const FString& Parameters)
{
	const FVector From = FVector::ZeroVector;
	const FVector To(1000.0, 0.0, 0.0);

	FLFShotScene Scene;
	TestFalse(TEXT("nothing blocks a line across an empty scene"), Scene.IsBlocked(From, To));

	const int32 Index = Scene.Add(FLFShape::Box(FVector(500.0, 0.0, 0.0), FVector(100.0, 100.0, 100.0), ELFSurface::Solid, ELFProp::Cover));

	Scene.Shapes[Index].Surface = ELFSurface::Solid;
	TestTrue(TEXT("Solid blocks"), Scene.IsBlocked(From, To));
	Scene.Shapes[Index].Surface = ELFSurface::Metal;
	TestTrue(TEXT("Metal blocks"), Scene.IsBlocked(From, To));
	Scene.Shapes[Index].Surface = ELFSurface::Glass;
	TestFalse(TEXT("Glass does not block"), Scene.IsBlocked(From, To));
	Scene.Shapes[Index].Surface = ELFSurface::Man;
	TestFalse(TEXT("a man's body does not block"), Scene.IsBlocked(From, To));
	Scene.Shapes[Index].Surface = ELFSurface::GunHand;
	TestFalse(TEXT("a gun hand does not block"), Scene.IsBlocked(From, To));

	Scene.Shapes[Index].Surface = ELFSurface::Solid;
	TestFalse(TEXT("a line that stops short of the cover is not blocked"), Scene.IsBlocked(From, FVector(400.0, 0.0, 0.0)));
	TestFalse(TEXT("a line that passes beside the cover is not blocked"), Scene.IsBlocked(FVector(0.0, 200.0, 0.0), FVector(1000.0, 200.0, 0.0)));
	TestTrue(TEXT("a line is blocked the other way round too"), Scene.IsBlocked(To, From));

	Scene.Shapes[Index].bEnabled = false;
	TestFalse(TEXT("cover that is switched off does not block"), Scene.IsBlocked(From, To));
	Scene.Shapes[Index].bEnabled = true;

	// Glass in front of cover: the glass lets the line through and the cover behind still stops it.
	Scene.Add(FLFShape::Sphere(FVector(200.0, 0.0, 0.0), 30.0, ELFSurface::Glass, ELFProp::Lamp));
	TestTrue(TEXT("cover behind glass still blocks"), Scene.IsBlocked(From, To));

	// A metal ball blocks as a box does.
	FLFShotScene Balls;
	Balls.Add(FLFShape::Sphere(FVector(500.0, 0.0, 0.0), 40.0, ELFSurface::Metal, ELFProp::Bell));
	TestTrue(TEXT("a metal ball blocks"), Balls.IsBlocked(From, To));
	TestFalse(TEXT("a metal ball beside the line does not block"), Balls.IsBlocked(FVector(0.0, 60.0, 0.0), FVector(1000.0, 60.0, 0.0)));

	return true;
}

// ---------------------------------------------------------------------------------------------
// The straight shot.
// ---------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFShotStraightEndsTest, "LowFerry.Rules.Shot.StraightEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFShotStraightEndsTest::RunTest(const FString& Parameters)
{
	using LFShotSolverTestPrivate::VectorTolerance;
	using LFShotSolverTestPrivate::ManBox;
	using LFShotSolverTestPrivate::HandBall;

	const FVector Muzzle = FVector::ZeroVector;
	// The aim point is well short of everything: the round carries on past it.
	const FVector Aim(100.0, 0.0, 0.0);

	// Into something solid: the line ends there and does nothing.
	{
		FLFShotScene Scene;
		Scene.Add(FLFShape::Box(FVector(500.0, 0.0, 0.0), FVector(100.0, 100.0, 100.0), ELFSurface::Solid, ELFProp::Cover));

		const FLFShotPlan Plan = LFShotSolver::SolveStraight(Scene, Muzzle, Aim);
		TestTrue(TEXT("solid: a straight plan is always valid"), Plan.bValid);
		TestFalse(TEXT("solid: a straight plan is not bent"), Plan.bBent);
		TestEqual(TEXT("solid: the line ends with Nothing"), Plan.End, ELFShotEnd::Nothing);
		TestEqual(TEXT("solid: no man, -1"), Plan.Man, -1);
		TestEqual(TEXT("solid: no bounces"), Plan.Bounces, 0);
		TestFalse(TEXT("solid: not through the lamp"), Plan.bThroughLamp);
		TestFalse(TEXT("solid: not the winch"), Plan.bHitsWinch);
		TestTrue(TEXT("solid: Touched lists the cover, once"), Plan.Touched == TArray<ELFProp>({ ELFProp::Cover }));
		if (TestEqual(TEXT("solid: two points, the muzzle and the end"), Plan.Points.Num(), 2))
		{
			TestEqual(TEXT("solid: the line starts at the muzzle"), Plan.Points[0], Muzzle, VectorTolerance);
			TestEqual(TEXT("solid: the line ends at (450, 0, 0), on the cover's near face"), Plan.Points[1], FVector(450.0, 0.0, 0.0), VectorTolerance);
		}
	}

	// Into a man: he is killed.
	{
		FLFShotScene Scene;
		Scene.Add(ManBox(FVector(500.0, 0.0, 0.0), 2));

		const FLFShotPlan Plan = LFShotSolver::SolveStraight(Scene, Muzzle, Aim);
		TestTrue(TEXT("man: the plan is valid"), Plan.bValid);
		TestEqual(TEXT("man: the line ends with Killed"), Plan.End, ELFShotEnd::Killed);
		TestEqual(TEXT("man: it is man 2"), Plan.Man, 2);
		TestEqual(TEXT("man: no bounces"), Plan.Bounces, 0);
		TestEqual(TEXT("man: a man is not a prop, so Touched is empty"), Plan.Touched.Num(), 0);
		if (TestEqual(TEXT("man: two points"), Plan.Points.Num(), 2))
		{
			TestEqual(TEXT("man: the line ends at (470, 0, 0), on his body"), Plan.Points[1], FVector(470.0, 0.0, 0.0), VectorTolerance);
		}
	}

	// Into a gun hand: he is disarmed, and the body behind the hand is not reached.
	{
		FLFShotScene Scene;
		Scene.Add(ManBox(FVector(600.0, 0.0, 0.0), 1));
		Scene.Add(HandBall(FVector(500.0, 0.0, 0.0), 1));

		const FLFShotPlan Plan = LFShotSolver::SolveStraight(Scene, Muzzle, Aim);
		TestTrue(TEXT("hand: the plan is valid"), Plan.bValid);
		TestEqual(TEXT("hand: the line ends with Disarmed"), Plan.End, ELFShotEnd::Disarmed);
		TestEqual(TEXT("hand: it is man 1"), Plan.Man, 1);
		if (TestEqual(TEXT("hand: two points"), Plan.Points.Num(), 2))
		{
			TestEqual(TEXT("hand: the line ends at (484, 0, 0), on the hand"), Plan.Points[1], FVector(484.0, 0.0, 0.0), VectorTolerance);
		}

		// With the hand switched off (he is not drawing) the same line kills him.
		Scene.Shapes[1].bEnabled = false;
		const FLFShotPlan NotDrawing = LFShotSolver::SolveStraight(Scene, Muzzle, Aim);
		TestEqual(TEXT("hand switched off: the line ends with Killed"), NotDrawing.End, ELFShotEnd::Killed);
		TestEqual(TEXT("hand switched off: it is man 1"), NotDrawing.Man, 1);
	}

	// A man standing behind cover is safe from a straight line.
	{
		FLFShotScene Scene;
		Scene.Add(ManBox(FVector(700.0, 0.0, 0.0), 0));
		Scene.Add(FLFShape::Box(FVector(500.0, 0.0, 0.0), FVector(100.0, 100.0, 100.0), ELFSurface::Solid, ELFProp::Cover));

		const FLFShotPlan Plan = LFShotSolver::SolveStraight(Scene, Muzzle, Aim);
		TestEqual(TEXT("behind cover: the line ends with Nothing"), Plan.End, ELFShotEnd::Nothing);
		TestEqual(TEXT("behind cover: no man, -1"), Plan.Man, -1);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFShotMeetsNothingTest, "LowFerry.Rules.Shot.MeetsNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFShotMeetsNothingTest::RunTest(const FString& Parameters)
{
	using LFShotSolverTestPrivate::Tolerance;
	using LFShotSolverTestPrivate::VectorTolerance;

	FLFShotScene Scene;
	// Something off to one side, so the scene is not simply empty.
	Scene.Add(FLFShape::Box(FVector(500.0, 500.0, 0.0), FVector(100.0, 100.0, 100.0), ELFSurface::Solid, ELFProp::Cover));

	const FVector Muzzle(10.0, 20.0, 30.0);
	const FLFShotPlan Up = LFShotSolver::SolveStraight(Scene, Muzzle, Muzzle + FVector(0.0, 0.0, 1.0));
	TestTrue(TEXT("air: the plan is valid"), Up.bValid);
	TestEqual(TEXT("air: the line ends with Nothing"), Up.End, ELFShotEnd::Nothing);
	TestEqual(TEXT("air: no man, -1"), Up.Man, -1);
	TestEqual(TEXT("air: no bounces"), Up.Bounces, 0);
	TestEqual(TEXT("air: nothing touched"), Up.Touched.Num(), 0);
	if (TestEqual(TEXT("air: two points, the muzzle and the far end"), Up.Points.Num(), 2))
	{
		TestEqual(TEXT("air: the line starts at the muzzle"), Up.Points[0], Muzzle, VectorTolerance);
		TestEqual(TEXT("air: the line ends MaxSegmentLength straight up"), Up.Points[1], Muzzle + FVector(0.0, 0.0, LFTuning::MaxSegmentLength), VectorTolerance);
	}

	// At a slant: 3-4-5 again, so the far end is at exact fractions of the full length.
	const FLFShotPlan Slant = LFShotSolver::SolveStraight(Scene, Muzzle, Muzzle + FVector(-3.0, 0.0, 4.0));
	if (TestEqual(TEXT("slant: two points"), Slant.Points.Num(), 2))
	{
		const FVector ExpectedEnd = Muzzle + FVector(-0.6, 0.0, 0.8) * LFTuning::MaxSegmentLength;
		TestEqual(TEXT("slant: the line ends MaxSegmentLength along the aim"), Slant.Points[1], ExpectedEnd, VectorTolerance);
		TestEqual(TEXT("slant: the line is MaxSegmentLength long"), FVector::Dist(Slant.Points[0], Slant.Points[1]), LFTuning::MaxSegmentLength, Tolerance);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFShotOneBounceTest, "LowFerry.Rules.Shot.OneBounce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFShotOneBounceTest::RunTest(const FString& Parameters)
{
	using LFShotSolverTestPrivate::VectorTolerance;
	using LFShotSolverTestPrivate::MirrorPlate;
	using LFShotSolverTestPrivate::ManBox;

	const double Root2 = FMath::Sqrt(2.0);
	// Where a round along +X meets the 45-degree plate.
	const double MirrorX = 500.0 - 10.0 * Root2;

	FLFShotScene Scene;
	Scene.Add(MirrorPlate(ELFProp::Bell));
	// A man down the -Y side, wide enough to stand under the bounce point. His near face is at Y = -370.
	Scene.Add(ManBox(FVector(490.0, -400.0, 0.0), 0));

	const FLFShotPlan Plan = LFShotSolver::SolveStraight(Scene, FVector::ZeroVector, FVector(100.0, 0.0, 0.0));
	TestTrue(TEXT("one bounce: the plan is valid"), Plan.bValid);
	TestFalse(TEXT("one bounce: the plan is not bent"), Plan.bBent);
	TestEqual(TEXT("one bounce: Bounces is 1"), Plan.Bounces, 1);
	TestEqual(TEXT("one bounce: the line ends with Killed"), Plan.End, ELFShotEnd::Killed);
	TestEqual(TEXT("one bounce: it is man 0"), Plan.Man, 0);
	TestTrue(TEXT("one bounce: Touched lists the bell, once"), Plan.Touched == TArray<ELFProp>({ ELFProp::Bell }));
	TestFalse(TEXT("one bounce: not through the lamp"), Plan.bThroughLamp);
	TestFalse(TEXT("one bounce: not the winch"), Plan.bHitsWinch);

	if (TestEqual(TEXT("one bounce: three points, muzzle, bounce and end"), Plan.Points.Num(), 3))
	{
		TestEqual(TEXT("one bounce: the line starts at the muzzle"), Plan.Points[0], FVector::ZeroVector, VectorTolerance);
		TestEqual(TEXT("one bounce: it bounces at (500 - 10 * sqrt(2), 0, 0)"), Plan.Points[1], FVector(MirrorX, 0.0, 0.0), VectorTolerance);
		TestEqual(TEXT("one bounce: it ends at (500 - 10 * sqrt(2), -370, 0), on the man"), Plan.Points[2], FVector(MirrorX, -370.0, 0.0), VectorTolerance);

		const FVector Reflected = (Plan.Points[2] - Plan.Points[1]).GetSafeNormal();
		TestEqual(TEXT("one bounce: a 45-degree mirror turns +X into exactly -Y"), Reflected, FVector(0.0, -1.0, 0.0), 1.0e-6f);
	}

	// With nobody standing there, the stretch after the bounce ends in the air,
	// MaxSegmentLength from the bounce point and no further.
	Scene.Shapes[1].bEnabled = false;
	const FLFShotPlan NoMan = LFShotSolver::SolveStraight(Scene, FVector::ZeroVector, FVector(100.0, 0.0, 0.0));
	TestEqual(TEXT("nobody there: Bounces is 1"), NoMan.Bounces, 1);
	TestEqual(TEXT("nobody there: the line ends with Nothing"), NoMan.End, ELFShotEnd::Nothing);
	if (TestEqual(TEXT("nobody there: three points"), NoMan.Points.Num(), 3))
	{
		TestEqual(TEXT("nobody there: the line ends MaxSegmentLength down -Y from the bounce"), NoMan.Points[2], FVector(MirrorX, -LFTuning::MaxSegmentLength, 0.0), VectorTolerance);
	}
	Scene.Shapes[1].bEnabled = true;

	// The stretch after a bounce starts only a hair off the metal: a man standing 5 cm from the
	// bounce point (his near face at Y = -5) is still met, not stepped over.
	{
		FLFShotScene CloseScene;
		CloseScene.Add(MirrorPlate(ELFProp::Bell));
		CloseScene.Add(ManBox(FVector(MirrorX, -35.0, 0.0), 2));

		const FLFShotPlan ClosePlan = LFShotSolver::SolveStraight(CloseScene, FVector::ZeroVector, FVector(100.0, 0.0, 0.0));
		TestEqual(TEXT("man close to the bell: Bounces is 1"), ClosePlan.Bounces, 1);
		TestEqual(TEXT("man close to the bell: the line ends with Killed"), ClosePlan.End, ELFShotEnd::Killed);
		TestEqual(TEXT("man close to the bell: it is man 2"), ClosePlan.Man, 2);
		if (TestEqual(TEXT("man close to the bell: three points"), ClosePlan.Points.Num(), 3))
		{
			TestEqual(TEXT("man close to the bell: the line ends at (500 - 10 * sqrt(2), -5, 0)"), ClosePlan.Points[2], FVector(MirrorX, -5.0, 0.0), VectorTolerance);
		}
	}

	// Without the plate there is nothing along +X at all.
	Scene.Shapes[0].bEnabled = false;
	const FLFShotPlan NoMirror = LFShotSolver::SolveStraight(Scene, FVector::ZeroVector, FVector(100.0, 0.0, 0.0));
	TestEqual(TEXT("no mirror: the line ends with Nothing"), NoMirror.End, ELFShotEnd::Nothing);
	TestEqual(TEXT("no mirror: Bounces is 0"), NoMirror.Bounces, 0);
	if (TestEqual(TEXT("no mirror: two points"), NoMirror.Points.Num(), 2))
	{
		TestEqual(TEXT("no mirror: the line ends MaxSegmentLength along +X"), NoMirror.Points[1], FVector(LFTuning::MaxSegmentLength, 0.0, 0.0), VectorTolerance);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFShotTwoBouncesTest, "LowFerry.Rules.Shot.TwoBounces",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFShotTwoBouncesTest::RunTest(const FString& Parameters)
{
	using LFShotSolverTestPrivate::VectorTolerance;

	TestEqual(TEXT("the design allows two bounces a round"), LFTuning::MaxBounces, 2);

	// A corridor of metal: one wall with its face at Y = +100, the other at Y = -100.
	// A round fired along the diagonal zig-zags down it: (100, 100), (300, -100), (500, 100), ...
	FLFShotScene Scene;
	Scene.Add(FLFShape::Box(FVector(1000.0, 150.0, 0.0), FVector(4000.0, 100.0, 200.0), ELFSurface::Metal, ELFProp::Bell));
	Scene.Add(FLFShape::Box(FVector(1000.0, -150.0, 0.0), FVector(4000.0, 100.0, 200.0), ELFSurface::Metal, ELFProp::Winch));

	const FVector Muzzle = FVector::ZeroVector;
	const FVector Aim(50.0, 50.0, 0.0);

	// Two bounces, and the third meeting with metal ends the line.
	{
		const FLFShotPlan Plan = LFShotSolver::SolveStraight(Scene, Muzzle, Aim);
		TestTrue(TEXT("third metal: the plan is valid"), Plan.bValid);
		TestEqual(TEXT("third metal: Bounces is 2"), Plan.Bounces, 2);
		TestEqual(TEXT("third metal: the line ends with Nothing"), Plan.End, ELFShotEnd::Nothing);
		TestEqual(TEXT("third metal: no man, -1"), Plan.Man, -1);
		TestTrue(TEXT("third metal: the winch is met"), Plan.bHitsWinch);
		TestFalse(TEXT("third metal: not through the lamp"), Plan.bThroughLamp);
		TestTrue(TEXT("third metal: Touched lists bell, winch, bell (a prop met twice is listed twice)"),
			Plan.Touched == TArray<ELFProp>({ ELFProp::Bell, ELFProp::Winch, ELFProp::Bell }));
		if (TestEqual(TEXT("third metal: four points, muzzle, two bounces and the end"), Plan.Points.Num(), 4))
		{
			TestEqual(TEXT("third metal: first bounce at (100, 100, 0)"), Plan.Points[1], FVector(100.0, 100.0, 0.0), VectorTolerance);
			TestEqual(TEXT("third metal: second bounce at (300, -100, 0)"), Plan.Points[2], FVector(300.0, -100.0, 0.0), VectorTolerance);
			TestEqual(TEXT("third metal: the line ends at (500, 100, 0), on the metal it may not bounce off"), Plan.Points[3], FVector(500.0, 100.0, 0.0), VectorTolerance);
		}
	}

	// Both bounces are real ones: a man standing on the third leg is killed.
	// His box runs from Y = -10 to 30, so the leg Y = X - 400 goes in by its lower face at (390, -10).
	{
		Scene.Add(FLFShape::Box(FVector(400.0, 10.0, 0.0), FVector(40.0, 40.0, 40.0), ELFSurface::Man, ELFProp::None));
		Scene.Shapes.Last().Man = 3;

		const FLFShotPlan Plan = LFShotSolver::SolveStraight(Scene, Muzzle, Aim);
		TestEqual(TEXT("two bounces: Bounces is 2"), Plan.Bounces, 2);
		TestEqual(TEXT("two bounces: the line ends with Killed"), Plan.End, ELFShotEnd::Killed);
		TestEqual(TEXT("two bounces: it is man 3"), Plan.Man, 3);
		TestTrue(TEXT("two bounces: Touched lists bell then winch"), Plan.Touched == TArray<ELFProp>({ ELFProp::Bell, ELFProp::Winch }));
		if (TestEqual(TEXT("two bounces: four points"), Plan.Points.Num(), 4))
		{
			TestEqual(TEXT("two bounces: the line ends at (390, -10, 0), on the man"), Plan.Points[3], FVector(390.0, -10.0, 0.0), VectorTolerance);
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFShotGlassTest, "LowFerry.Rules.Shot.Glass",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFShotGlassTest::RunTest(const FString& Parameters)
{
	using LFShotSolverTestPrivate::VectorTolerance;
	using LFShotSolverTestPrivate::ManBox;

	const FVector Muzzle = FVector::ZeroVector;
	const FVector Aim(100.0, 0.0, 0.0);

	// The lamp is a ball of glass, with a man standing behind it.
	{
		FLFShotScene Scene;
		Scene.Add(FLFShape::Sphere(FVector(300.0, 0.0, 0.0), 30.0, ELFSurface::Glass, ELFProp::Lamp));
		Scene.Add(ManBox(FVector(600.0, 0.0, 0.0), 1));

		const FLFShotPlan Plan = LFShotSolver::SolveStraight(Scene, Muzzle, Aim);
		TestTrue(TEXT("lamp: the plan is valid"), Plan.bValid);
		TestEqual(TEXT("lamp: glass is not a bounce, so Bounces is 0"), Plan.Bounces, 0);
		TestTrue(TEXT("lamp: the line passes through the lamp"), Plan.bThroughLamp);
		TestFalse(TEXT("lamp: not the winch"), Plan.bHitsWinch);
		TestEqual(TEXT("lamp: the line carries on and ends with Killed"), Plan.End, ELFShotEnd::Killed);
		TestEqual(TEXT("lamp: it is man 1"), Plan.Man, 1);
		TestTrue(TEXT("lamp: Touched lists the lamp, once"), Plan.Touched == TArray<ELFProp>({ ELFProp::Lamp }));
		if (TestEqual(TEXT("lamp: two points only, because passing glass adds no point"), Plan.Points.Num(), 2))
		{
			TestEqual(TEXT("lamp: the line ends at (570, 0, 0), on the man behind it"), Plan.Points[1], FVector(570.0, 0.0, 0.0), VectorTolerance);
		}
	}

	// A lamp built as a box of glass behaves the same, and two panes in a row are each listed.
	{
		FLFShotScene Scene;
		Scene.Add(FLFShape::Box(FVector(300.0, 0.0, 0.0), FVector(60.0, 60.0, 60.0), ELFSurface::Glass, ELFProp::Lamp));
		Scene.Add(FLFShape::Box(FVector(400.0, 0.0, 0.0), FVector(10.0, 200.0, 200.0), ELFSurface::Glass, ELFProp::Other));
		Scene.Add(FLFShape::Box(FVector(800.0, 0.0, 0.0), FVector(100.0, 100.0, 100.0), ELFSurface::Solid, ELFProp::Wheelhouse));

		const FLFShotPlan Plan = LFShotSolver::SolveStraight(Scene, Muzzle, Aim);
		TestEqual(TEXT("panes: Bounces is 0"), Plan.Bounces, 0);
		TestTrue(TEXT("panes: the line passes through the lamp"), Plan.bThroughLamp);
		TestEqual(TEXT("panes: the line ends with Nothing, in the wheelhouse"), Plan.End, ELFShotEnd::Nothing);
		TestTrue(TEXT("panes: Touched lists lamp, the other pane, then the wheelhouse"),
			Plan.Touched == TArray<ELFProp>({ ELFProp::Lamp, ELFProp::Other, ELFProp::Wheelhouse }));
		if (TestEqual(TEXT("panes: two points"), Plan.Points.Num(), 2))
		{
			TestEqual(TEXT("panes: the line ends at (750, 0, 0)"), Plan.Points[1], FVector(750.0, 0.0, 0.0), VectorTolerance);
		}
	}

	// Glass that is not the lamp is passed without putting anything out.
	{
		FLFShotScene Scene;
		Scene.Add(FLFShape::Box(FVector(400.0, 0.0, 0.0), FVector(10.0, 200.0, 200.0), ELFSurface::Glass, ELFProp::Other));

		const FLFShotPlan Plan = LFShotSolver::SolveStraight(Scene, Muzzle, Aim);
		TestFalse(TEXT("plain glass: not through the lamp"), Plan.bThroughLamp);
		TestEqual(TEXT("plain glass: the line ends with Nothing"), Plan.End, ELFShotEnd::Nothing);
		if (TestEqual(TEXT("plain glass: two points"), Plan.Points.Num(), 2))
		{
			TestEqual(TEXT("plain glass: the stretch is still MaxSegmentLength long from the muzzle"), Plan.Points[1], FVector(LFTuning::MaxSegmentLength, 0.0, 0.0), VectorTolerance);
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFShotShowcaseTest, "LowFerry.Rules.Shot.Showcase",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFShotShowcaseTest::RunTest(const FString& Parameters)
{
	using LFShotSolverTestPrivate::VectorTolerance;
	using LFShotSolverTestPrivate::MirrorPlate;
	using LFShotSolverTestPrivate::HandBall;
	using LFShotSolverTestPrivate::ManBox;

	// The design's one round: off the bell, through the lamp, and the gun out of a man's hand.
	const double Root2 = FMath::Sqrt(2.0);
	const double MirrorX = 500.0 - 10.0 * Root2;
	const int32 Reese = LFIndex(ELFMan::Reese);

	FLFShotScene Scene;
	Scene.Add(MirrorPlate(ELFProp::Bell));
	Scene.Add(FLFShape::Sphere(FVector(MirrorX, -200.0, 0.0), 30.0, ELFSurface::Glass, ELFProp::Lamp));
	Scene.Add(HandBall(FVector(MirrorX, -400.0, 0.0), Reese));
	// His body, further on: the hand is met first.
	Scene.Add(ManBox(FVector(MirrorX, -460.0, 0.0), Reese));
	// Cover between the muzzle and the man, to show a straight line could not have done it.
	Scene.Add(FLFShape::Box(FVector(240.0, -200.0, 0.0), FVector(40.0, 300.0, 200.0), ELFSurface::Solid, ELFProp::Cover));

	const FLFShotPlan Plan = LFShotSolver::SolveStraight(Scene, FVector::ZeroVector, FVector(100.0, 0.0, 0.0));
	TestTrue(TEXT("showcase: the plan is valid"), Plan.bValid);
	TestFalse(TEXT("showcase: the plan is not bent"), Plan.bBent);
	TestEqual(TEXT("showcase: Bounces is 1 (the bell; the lamp is not a bounce)"), Plan.Bounces, 1);
	TestTrue(TEXT("showcase: the line passes through the lamp"), Plan.bThroughLamp);
	TestFalse(TEXT("showcase: not the winch"), Plan.bHitsWinch);
	TestEqual(TEXT("showcase: the line ends with Disarmed"), Plan.End, ELFShotEnd::Disarmed);
	TestEqual(TEXT("showcase: it is Reese"), Plan.Man, Reese);
	TestTrue(TEXT("showcase: Touched lists the bell then the lamp"), Plan.Touched == TArray<ELFProp>({ ELFProp::Bell, ELFProp::Lamp }));
	if (TestEqual(TEXT("showcase: three points, muzzle, bell and hand"), Plan.Points.Num(), 3))
	{
		TestEqual(TEXT("showcase: it bounces off the bell at (500 - 10 * sqrt(2), 0, 0)"), Plan.Points[1], FVector(MirrorX, 0.0, 0.0), VectorTolerance);
		TestEqual(TEXT("showcase: it ends at (500 - 10 * sqrt(2), -384, 0), on the hand"), Plan.Points[2], FVector(MirrorX, -384.0, 0.0), VectorTolerance);
	}

	// A straight line at the same hand stops in the cover.
	const FLFShotPlan Direct = LFShotSolver::SolveStraight(Scene, FVector::ZeroVector, FVector(MirrorX, -400.0, 0.0));
	TestEqual(TEXT("showcase: a straight line at the hand ends with Nothing"), Direct.End, ELFShotEnd::Nothing);
	TestEqual(TEXT("showcase: a straight line at the hand does not bounce"), Direct.Bounces, 0);

	return true;
}

// ---------------------------------------------------------------------------------------------
// The bent shot.
// ---------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFShotBendTest, "LowFerry.Rules.Shot.Bend",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFShotBendTest::RunTest(const FString& Parameters)
{
	using LFShotSolverTestPrivate::VectorTolerance;
	using LFShotSolverTestPrivate::ManBox;
	using LFShotSolverTestPrivate::HandBall;

	// The round flies along +X toward a man 1000 away, so its left is -Y and its right is +Y.
	// With the control point pushed out by half the distance, each curve is
	//   along = 1000 t,  bow = 1000 t (1 - t),
	// which is 250 out at half way. The last of the 24 pieces runs from t = 23/24, where the
	// curve is 958.33 along and 39.93 out, straight to his chest; it crosses the near face of
	// his body (X = 970) 28.75 out.
	const FVector Muzzle = FVector::ZeroVector;
	const FVector Chest(1000.0, 0.0, 0.0);
	const int32 Man = LFIndex(ELFMan::Pike);
	const int32 PointsOnACurve = 25;

	// A man behind a block. The straight line stops in the block; the left curve goes round it.
	FLFShotScene Scene;
	Scene.Add(ManBox(Chest, Man));
	Scene.Add(FLFShape::Box(FVector(800.0, 0.0, 0.0), FVector(40.0, 200.0, 200.0), ELFSurface::Solid, ELFProp::Cover));

	{
		const FLFShotPlan Straight = LFShotSolver::SolveStraight(Scene, Muzzle, Chest);
		TestTrue(TEXT("straight at a covered man: the plan is valid"), Straight.bValid);
		TestFalse(TEXT("straight at a covered man: not bent"), Straight.bBent);
		TestEqual(TEXT("straight at a covered man: the line ends with Nothing"), Straight.End, ELFShotEnd::Nothing);
		if (TestEqual(TEXT("straight at a covered man: two points"), Straight.Points.Num(), 2))
		{
			TestEqual(TEXT("straight at a covered man: the line stops at (780, 0, 0), on the block"), Straight.Points[1], FVector(780.0, 0.0, 0.0), VectorTolerance);
		}

		const FLFShotPlan Bend = LFShotSolver::SolveBend(Scene, Muzzle, Man, Chest);
		TestTrue(TEXT("bend round a block: the plan is valid"), Bend.bValid);
		TestTrue(TEXT("bend round a block: the plan is bent"), Bend.bBent);
		TestEqual(TEXT("bend round a block: the line ends with Killed"), Bend.End, ELFShotEnd::Killed);
		TestEqual(TEXT("bend round a block: it is the man asked for"), Bend.Man, Man);
		TestEqual(TEXT("bend round a block: a bent line never bounces"), Bend.Bounces, 0);
		TestEqual(TEXT("bend round a block: nothing touched"), Bend.Touched.Num(), 0);
		if (TestEqual(TEXT("bend round a block: 25 points, the muzzle, 23 joints and the hit"), Bend.Points.Num(), PointsOnACurve))
		{
			TestEqual(TEXT("bend round a block: the line starts at the muzzle"), Bend.Points[0], Muzzle, VectorTolerance);
			TestEqual(TEXT("bend round a block: the left curve is tried first, 250 to the left at half way"), Bend.Points[12], FVector(500.0, -250.0, 0.0), VectorTolerance);
			TestEqual(TEXT("bend round a block: a quarter of the way along it is 187.5 out"), Bend.Points[6], FVector(250.0, -187.5, 0.0), VectorTolerance);
			TestEqual(TEXT("bend round a block: the line ends where it meets his body, (970, -28.75, 0)"), Bend.Points.Last(), FVector(970.0, -28.75, 0.0), VectorTolerance);
		}
	}

	// Close the left: the right curve is taken.
	Scene.Add(FLFShape::Box(FVector(500.0, -250.0, 0.0), FVector(100.0, 100.0, 100.0), ELFSurface::Solid, ELFProp::Cover));
	{
		const FLFShotPlan Bend = LFShotSolver::SolveBend(Scene, Muzzle, Man, Chest);
		TestTrue(TEXT("left closed: the plan is valid"), Bend.bValid);
		TestEqual(TEXT("left closed: the line ends with Killed"), Bend.End, ELFShotEnd::Killed);
		TestEqual(TEXT("left closed: nothing touched, the rejected curve leaves no trace"), Bend.Touched.Num(), 0);
		if (TestEqual(TEXT("left closed: 25 points"), Bend.Points.Num(), PointsOnACurve))
		{
			TestEqual(TEXT("left closed: the right curve is taken, 250 to the right at half way"), Bend.Points[12], FVector(500.0, 250.0, 0.0), VectorTolerance);
			TestEqual(TEXT("left closed: the line ends at (970, 28.75, 0)"), Bend.Points.Last(), FVector(970.0, 28.75, 0.0), VectorTolerance);
		}
	}

	// Close the right as well: the curve over the top is taken.
	Scene.Add(FLFShape::Box(FVector(500.0, 250.0, 0.0), FVector(100.0, 100.0, 100.0), ELFSurface::Solid, ELFProp::Cover));
	{
		const FLFShotPlan Bend = LFShotSolver::SolveBend(Scene, Muzzle, Man, Chest);
		TestTrue(TEXT("left and right closed: the plan is valid"), Bend.bValid);
		TestEqual(TEXT("left and right closed: the line ends with Killed"), Bend.End, ELFShotEnd::Killed);
		if (TestEqual(TEXT("left and right closed: 25 points"), Bend.Points.Num(), PointsOnACurve))
		{
			TestEqual(TEXT("left and right closed: the curve over the top is taken, 250 up at half way"), Bend.Points[12], FVector(500.0, 0.0, 250.0), VectorTolerance);
			TestEqual(TEXT("left and right closed: the line ends at (970, 0, 28.75)"), Bend.Points.Last(), FVector(970.0, 0.0, 28.75), VectorTolerance);
		}
	}

	// Close the top too: boxed in on the left, the right and above, there is no line.
	Scene.Add(FLFShape::Box(FVector(500.0, 0.0, 250.0), FVector(100.0, 100.0, 100.0), ELFSurface::Solid, ELFProp::Cover));
	{
		const FLFShotPlan Bend = LFShotSolver::SolveBend(Scene, Muzzle, Man, Chest);
		TestFalse(TEXT("boxed in: the plan is not valid"), Bend.bValid);
		TestEqual(TEXT("boxed in: an invalid plan has no points"), Bend.Points.Num(), 0);
		TestEqual(TEXT("boxed in: an invalid plan ends with Nothing"), Bend.End, ELFShotEnd::Nothing);
		TestEqual(TEXT("boxed in: an invalid plan names no man, -1"), Bend.Man, -1);
		TestEqual(TEXT("boxed in: an invalid plan touched nothing"), Bend.Touched.Num(), 0);
		TestFalse(TEXT("boxed in: an invalid plan is not through the lamp"), Bend.bThroughLamp);
	}

	// A bent line never bounces: a wall of metal across all three curves leaves no line,
	// though a straight round bounces off the same wall.
	{
		FLFShotScene Metal;
		Metal.Add(ManBox(Chest, Man));
		Metal.Add(FLFShape::Box(FVector(900.0, 0.0, 0.0), FVector(20.0, 2000.0, 2000.0), ELFSurface::Metal, ELFProp::AnchorChain));

		const FLFShotPlan Bend = LFShotSolver::SolveBend(Metal, Muzzle, Man, Chest);
		TestFalse(TEXT("metal in the way: the bent plan is not valid"), Bend.bValid);
		TestEqual(TEXT("metal in the way: no points"), Bend.Points.Num(), 0);
		TestEqual(TEXT("metal in the way: Bounces is 0"), Bend.Bounces, 0);

		const FLFShotPlan Straight = LFShotSolver::SolveStraight(Metal, Muzzle, FVector(1000.0, 100.0, 0.0));
		TestEqual(TEXT("metal in the way: a straight round does bounce off it"), Straight.Bounces, 1);
	}

	// A bent line passes glass. The lamp hangs where the left curve is widest, and is 60 across,
	// so the curve goes in on one piece, has two joints inside it and comes out on a later piece:
	// it is still listed once.
	{
		FLFShotScene Glass;
		Glass.Add(ManBox(Chest, Man));
		Glass.Add(FLFShape::Box(FVector(800.0, 0.0, 0.0), FVector(40.0, 200.0, 200.0), ELFSurface::Solid, ELFProp::Cover));
		Glass.Add(FLFShape::Sphere(FVector(500.0, -250.0, 0.0), 60.0, ELFSurface::Glass, ELFProp::Lamp));

		const FLFShotPlan Bend = LFShotSolver::SolveBend(Glass, Muzzle, Man, Chest);
		TestTrue(TEXT("lamp on the curve: the plan is valid"), Bend.bValid);
		TestTrue(TEXT("lamp on the curve: the plan is bent"), Bend.bBent);
		TestEqual(TEXT("lamp on the curve: the line ends with Killed"), Bend.End, ELFShotEnd::Killed);
		TestEqual(TEXT("lamp on the curve: it is the man asked for"), Bend.Man, Man);
		TestTrue(TEXT("lamp on the curve: the line passes through the lamp"), Bend.bThroughLamp);
		TestTrue(TEXT("lamp on the curve: Touched lists the lamp, once"), Bend.Touched == TArray<ELFProp>({ ELFProp::Lamp }));
		TestEqual(TEXT("lamp on the curve: Bounces is 0"), Bend.Bounces, 0);
		if (TestEqual(TEXT("lamp on the curve: 25 points, because passing glass adds no point"), Bend.Points.Num(), PointsOnACurve))
		{
			TestEqual(TEXT("lamp on the curve: it is still the left curve"), Bend.Points[12], FVector(500.0, -250.0, 0.0), VectorTolerance);
			TestEqual(TEXT("lamp on the curve: the line ends at (970, -28.75, 0)"), Bend.Points.Last(), FVector(970.0, -28.75, 0.0), VectorTolerance);
		}
	}

	// Another man, or any gun hand, standing on a curve rejects that curve: a bent round is for one man.
	{
		const int32 Other = LFIndex(ELFMan::Marrow);

		FLFShotScene Crowd;
		Crowd.Add(ManBox(Chest, Man));
		Crowd.Add(ManBox(FVector(500.0, -250.0, 0.0), Other));

		const FLFShotPlan PastAnother = LFShotSolver::SolveBend(Crowd, Muzzle, Man, Chest);
		TestTrue(TEXT("another man on the left curve: the plan is valid"), PastAnother.bValid);
		TestEqual(TEXT("another man on the left curve: it kills the man asked for, not the one in the way"), PastAnother.Man, Man);
		if (TestEqual(TEXT("another man on the left curve: 25 points"), PastAnother.Points.Num(), PointsOnACurve))
		{
			TestEqual(TEXT("another man on the left curve: the right curve is taken"), PastAnother.Points[12], FVector(500.0, 250.0, 0.0), VectorTolerance);
		}

		Crowd.Add(HandBall(FVector(500.0, 250.0, 0.0), Man));
		const FLFShotPlan PastAHand = LFShotSolver::SolveBend(Crowd, Muzzle, Man, Chest);
		TestTrue(TEXT("a gun hand on the right curve: the plan is valid"), PastAHand.bValid);
		TestEqual(TEXT("a gun hand on the right curve: a bent round kills, it never disarms"), PastAHand.End, ELFShotEnd::Killed);
		if (TestEqual(TEXT("a gun hand on the right curve: 25 points"), PastAHand.Points.Num(), PointsOnACurve))
		{
			TestEqual(TEXT("a gun hand on the right curve: the curve over the top is taken"), PastAHand.Points[12], FVector(500.0, 0.0, 250.0), VectorTolerance);
		}
	}

	// With nothing in the way at all, the left curve is still the one drawn.
	{
		FLFShotScene Open;
		Open.Add(ManBox(Chest, Man));

		const FLFShotPlan Bend = LFShotSolver::SolveBend(Open, Muzzle, Man, Chest);
		TestTrue(TEXT("open ground: the plan is valid"), Bend.bValid);
		if (TestEqual(TEXT("open ground: 25 points"), Bend.Points.Num(), PointsOnACurve))
		{
			TestEqual(TEXT("open ground: the left curve is the first tried"), Bend.Points[12], FVector(500.0, -250.0, 0.0), VectorTolerance);
		}

		// The curve is to the chest of the man asked for. Asked for a man who is not standing there, there is no line.
		const FLFShotPlan WrongMan = LFShotSolver::SolveBend(Open, Muzzle, LFIndex(ELFMan::Teague), Chest);
		TestFalse(TEXT("the wrong man: the plan is not valid"), WrongMan.bValid);
		TestEqual(TEXT("the wrong man: no points"), WrongMan.Points.Num(), 0);
	}

	return true;
}

// ---------------------------------------------------------------------------------------------
// Who the aim is on, and finding an aim.
// ---------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFShotPickAimedManTest, "LowFerry.Rules.Shot.PickAimedMan",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFShotPickAimedManTest::RunTest(const FString& Parameters)
{
	using LFShotSolverTestPrivate::AtAngle;

	const FVector Origin = FVector::ZeroVector;
	const FVector Aim = FVector::ForwardVector;
	const float Cone = LFTuning::AimConeDegrees;

	TestEqual(TEXT("the design's cone is 7 degrees"), Cone, 7.0f, 0.0001f);

	// Four men: 5 degrees one side, 3 the other, 1 degree off, and 20 degrees off.
	// The nearest by angle is also the furthest away, to show that distance does not count.
	TArray<FVector> Chests;
	Chests.Add(AtAngle(5.0, 400.0));
	Chests.Add(AtAngle(-3.0, 900.0));
	Chests.Add(AtAngle(1.0, 2000.0));
	Chests.Add(AtAngle(20.0, 300.0));

	TArray<bool> Eligible = { true, true, true, true };
	TestEqual(TEXT("all eligible: the man 1 degree off the aim is picked"), LFShotSolver::PickAimedMan(Origin, Aim, Chests, Eligible, Cone), 2);

	Eligible = { true, true, false, true };
	TestEqual(TEXT("the nearest man is not eligible: the man 3 degrees off is picked"), LFShotSolver::PickAimedMan(Origin, Aim, Chests, Eligible, Cone), 1);

	Eligible = { true, false, false, true };
	TestEqual(TEXT("only the men at 5 and 20 degrees are eligible: the man at 5 is picked"), LFShotSolver::PickAimedMan(Origin, Aim, Chests, Eligible, Cone), 0);

	Eligible = { false, false, false, true };
	TestEqual(TEXT("only the man 20 degrees off is eligible: he is outside the cone, so -1"), LFShotSolver::PickAimedMan(Origin, Aim, Chests, Eligible, Cone), -1);

	Eligible = { false, false, false, false };
	TestEqual(TEXT("nobody eligible: -1"), LFShotSolver::PickAimedMan(Origin, Aim, Chests, Eligible, Cone), -1);

	TestEqual(TEXT("nobody at all: -1"), LFShotSolver::PickAimedMan(Origin, Aim, TConstArrayView<FVector>(), TConstArrayView<bool>(), Cone), -1);

	// The edge of the cone, a tenth of a degree either side.
	{
		TArray<FVector> Edge;
		Edge.Add(AtAngle(Cone + 0.1, 500.0));
		const TArray<bool> EdgeEligible = { true };
		TestEqual(TEXT("a man 0.1 degrees outside the cone is not picked"), LFShotSolver::PickAimedMan(Origin, Aim, Edge, EdgeEligible, Cone), -1);

		Edge[0] = AtAngle(Cone - 0.1, 500.0);
		TestEqual(TEXT("a man 0.1 degrees inside the cone is picked"), LFShotSolver::PickAimedMan(Origin, Aim, Edge, EdgeEligible, Cone), 0);

		// A wider cone takes in the man the design's cone leaves out.
		const TArray<bool> OnlyTheFarOne = { false, false, false, true };
		TestEqual(TEXT("with a 25 degree cone the man 20 degrees off is picked"), LFShotSolver::PickAimedMan(Origin, Aim, Chests, OnlyTheFarOne, 25.0f), 3);
	}

	// The angle is measured from where the aim starts, and the aim need not be unit length.
	{
		const FVector Eye(100.0, 200.0, 160.0);
		TArray<FVector> Above;
		Above.Add(Eye + FVector(0.0, 0.0, 500.0));
		Above.Add(Eye + FVector(500.0, 0.0, 0.0));
		const TArray<bool> Both = { true, true };
		TestEqual(TEXT("aiming straight up from the eye picks the man overhead"), LFShotSolver::PickAimedMan(Eye, FVector(0.0, 0.0, 25.0), Above, Both, Cone), 0);
		TestEqual(TEXT("aiming along +X from the eye picks the man ahead"), LFShotSolver::PickAimedMan(Eye, FVector(3.0, 0.0, 0.0), Above, Both, Cone), 1);
		TestEqual(TEXT("aiming the other way picks nobody: a man behind the aim is not in the cone"), LFShotSolver::PickAimedMan(Eye, FVector(-1.0, 0.0, 0.0), Above, Both, Cone), -1);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFShotFindAimTest, "LowFerry.Rules.Shot.FindAim",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFShotFindAimTest::RunTest(const FString& Parameters)
{
	using LFShotSolverTestPrivate::Tolerance;
	using LFShotSolverTestPrivate::VectorTolerance;
	using LFShotSolverTestPrivate::ManBox;

	const FVector Muzzle = FVector::ZeroVector;
	const int32 Man = LFIndex(ELFMan::Teague);
	const FVector ManCentre(1000.0, 0.0, 0.0);

	// A block hides the man from every straight line. A metal wall runs along one side, its face
	// at Y = 300: a round aimed at (500, 300) on it comes off toward (1000, 0), where he stands.
	FLFShotScene Scene;
	Scene.Add(FLFShape::Box(FVector(500.0, 0.0, 0.0), FVector(100.0, 300.0, 300.0), ELFSurface::Solid, ELFProp::Cover));
	Scene.Add(FLFShape::Box(FVector(500.0, 350.0, 0.0), FVector(1000.0, 100.0, 200.0), ELFSurface::Metal, ELFProp::Bell));
	Scene.Add(ManBox(ManCentre, Man));

	const FLFShotPlan Direct = LFShotSolver::SolveStraight(Scene, Muzzle, ManCentre);
	TestEqual(TEXT("hidden man: a straight line at him ends with Nothing"), Direct.End, ELFShotEnd::Nothing);
	TestEqual(TEXT("hidden man: a straight line at him does not bounce"), Direct.Bounces, 0);

	const auto KillsHim = [Man](const FLFShotPlan& Plan)
	{
		return Plan.End == ELFShotEnd::Killed && Plan.Man == Man;
	};

	FVector AimPoint = FVector::ZeroVector;
	const bool bFound = LFShotSolver::FindAim(Scene, Muzzle, KillsHim, AimPoint);
	TestTrue(TEXT("hidden man: FindAim finds a line that kills him"), bFound);
	if (bFound)
	{
		const FLFShotPlan Plan = LFShotSolver::SolveStraight(Scene, Muzzle, AimPoint);
		TestTrue(TEXT("hidden man: the plan for the aim found is valid"), Plan.bValid);
		TestEqual(TEXT("hidden man: the plan for the aim found ends with Killed"), Plan.End, ELFShotEnd::Killed);
		TestEqual(TEXT("hidden man: the plan for the aim found kills the man asked for"), Plan.Man, Man);
		TestEqual(TEXT("hidden man: the line found has one bounce"), Plan.Bounces, 1);
		TestTrue(TEXT("hidden man: the line found comes off the bell"), Plan.Touched == TArray<ELFProp>({ ELFProp::Bell }));
		if (TestEqual(TEXT("hidden man: three points, muzzle, bounce and end"), Plan.Points.Num(), 3))
		{
			// From the muzzle the only face of the wall a round can reach is the one at Y = 300.
			TestEqual(TEXT("hidden man: the bounce is on the wall's face, Y = 300"), Plan.Points[1].Y, 300.0, Tolerance);
			// His body runs from X = 970 to 1030 and from Y = -30 to 30.
			const FVector LineEnd = Plan.Points[2];
			TestTrue(TEXT("hidden man: the line ends on his body, X from 970 to 1030"), LineEnd.X >= 970.0 - Tolerance && LineEnd.X <= 1030.0 + Tolerance);
			TestTrue(TEXT("hidden man: the line ends on his body, Y from -30 to 30"), LineEnd.Y >= -30.0 - Tolerance && LineEnd.Y <= 30.0 + Tolerance);
		}
	}

	// Nothing in this scene can disarm anybody, and FindAim says so.
	FVector NoHand = FVector::ZeroVector;
	const bool bFoundDisarm = LFShotSolver::FindAim(Scene, Muzzle,
		[](const FLFShotPlan& Plan) { return Plan.End == ELFShotEnd::Disarmed; }, NoHand);
	TestFalse(TEXT("no hand in the scene: FindAim finds no line that disarms"), bFoundDisarm);

	// With the metal switched off there is no way round the block.
	Scene.Shapes[1].bEnabled = false;
	FVector NoWay = FVector::ZeroVector;
	TestFalse(TEXT("metal switched off: FindAim finds no line that kills him"), LFShotSolver::FindAim(Scene, Muzzle, KillsHim, NoWay));
	Scene.Shapes[1].bEnabled = true;

	// The centres of the shapes are tried first: a man in the open is found at his own centre.
	Scene.Shapes[0].bEnabled = false;
	FVector OpenAim = FVector::ZeroVector;
	TestTrue(TEXT("block switched off: FindAim finds a line that kills him"), LFShotSolver::FindAim(Scene, Muzzle, KillsHim, OpenAim));
	TestEqual(TEXT("block switched off: the aim found is his own centre"), OpenAim, ManCentre, VectorTolerance);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
