#include "Misc/AutomationTest.h"
#include "Rules/LFAimAssist.h"
#include "Rules/LFDeckLayout.h"
#include "Rules/LFTuning.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace LFAimAssistTestPrivate
{
	FLFShotScene AtCover(ELFMan Drawing, int32 Cover)
	{
		FLFShotScene Scene;
		Scene.Shapes = LFDeck::StaticShapes();
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			const bool bDraw = LFManAt(Index) == Drawing;
			const FVector Feet = LFDeck::Lane(LFManAt(Index)).Covers[bDraw ? Cover : 0].Feet;
			const FVector Size = LFDeck::BodyCrouched;
			FLFShape Body = FLFShape::Box(Feet + FVector(0.0, 0.0, Size.Z * 0.5), Size, ELFSurface::Man, ELFProp::None);
			Body.Man = Index;
			Scene.Add(Body);
			if (bDraw)
			{
				FLFShape Hand = FLFShape::Sphere(LFDeck::DrawingHand(Feet), LFDeck::HandRadius, ELFSurface::GunHand, ELFProp::None);
				Hand.Man = Index;
				Scene.Add(Hand);
			}
		}
		return Scene;
	}

	bool AimAt(FLFAimAssist& Assist, FLFShotPlan& Plan, const FLFShotScene& Scene,
		const FVector& Eye, const FVector& Muzzle, const FVector& Point)
	{
		const FVector Direction = (Point - Eye).GetSafeNormal();
		const FVector FarEnd = Eye + Direction * LFTuning::MaxSegmentLength;
		FLFSceneHit Hit;
		Plan = LFShotSolver::SolveStraight(Scene, Muzzle, Scene.Trace(Eye, FarEnd, Hit) ? Hit.Point : FarEnd);
		return Assist.TryAssist(Scene, Eye, Direction, Muzzle, Plan);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFAimAssistDeckTest, "LowFerry.Rules.Assist.Deck", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFAimAssistDeckTest::RunTest(const FString& Parameters)
{
	using namespace LFAimAssistTestPrivate;
	const FLFShotScene WinchScene = AtCover(ELFMan::Teague, 0);
	const FLFShotScene BellScene = AtCover(ELFMan::Pike, 2);
	const FVector Start = LFDeck::PlayerStartFeet();
	for (bool bShoulder : { false, true })
	{
		FLFAimAssist Assist;
		FLFShotPlan Plan;
		const FVector Eye = Start + (bShoulder ? FVector(280.0, -65.0, 177.0) : FVector(-10.0, -1.0, 160.0));
		const FVector Muzzle = Start + FVector(-30.0, -3.0, 160.0);
		const FVector Winch = LFDeck::PropCentre(ELFProp::Winch) + FVector(0.0, 127.0, 0.0);
		TestTrue(TEXT("loose aim by the inner end of the winch catches Teague's hand"),
			AimAt(Assist, Plan, WinchScene, Eye, Muzzle, Winch) && Plan.bHitsWinch
			&& Plan.End == ELFShotEnd::Disarmed && Plan.Man == LFIndex(ELFMan::Teague));
		const FVector BellEye = Start + (bShoulder ? FVector(280.0, -106.0, 145.0) : FVector(-10.0, 0.0, 160.0));
		const FVector BellMuzzle = Start + FVector(-30.0, 1.0, 160.0);
		const FVector Bell = LFDeck::PropCentre(ELFProp::Bell) + FVector(0.0, 8.0, 0.0);
		const TArray<ELFProp> Route = { ELFProp::Bell, ELFProp::Lamp };
		TestTrue(TEXT("loose bell aim goes through the glass and takes Pike's gun"),
			AimAt(Assist, Plan, BellScene, BellEye, BellMuzzle, Bell) && Plan.Bounces == 1 && Plan.Touched == Route
			&& Plan.End == ELFShotEnd::Disarmed && Plan.Man == LFIndex(ELFMan::Pike));
		if (Plan.Bounces == 1)
		{
			const FVector Contact = Plan.Points[1];
			const FLFShotPlan Replay = LFShotSolver::SolveStraight(BellScene, BellMuzzle, Contact);
			TestTrue(TEXT("the ordinary solver reproduces the assisted shot"), Replay.End == Plan.End
				&& Replay.Man == Plan.Man && Replay.Touched == Plan.Touched && Replay.Points.Last().Equals(Plan.Points.Last(), 0.01));
			TestTrue(TEXT("a slight tremor retains the contact"), AimAt(Assist, Plan, BellScene, BellEye, BellMuzzle, Bell + FVector(0.0, 3.0, 0.0))
				&& Plan.End == ELFShotEnd::Disarmed && Plan.Points[1].Equals(Contact, 0.01));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFAimAssistSafetyTest, "LowFerry.Rules.Assist.Visibility", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFAimAssistSafetyTest::RunTest(const FString& Parameters)
{
	using namespace LFAimAssistTestPrivate;
	const FVector Eye = LFDeck::PlayerStartFeet() + FVector(280.0, -106.0, 145.0);
	const FVector Muzzle = LFDeck::PlayerStartFeet() + FVector(-30.0, 1.0, 160.0);
	const FVector Bell = LFDeck::PropCentre(ELFProp::Bell);
	FLFShotScene Scene = AtCover(ELFMan::Pike, 2);
	FLFAimAssist Assist;
	FLFShotPlan Plan;
	for (const FVector& From : { Eye, Muzzle })
	{
		FLFShotScene Blocked = Scene;
		Blocked.Add(FLFShape::Box(From + (Bell - From).GetSafeNormal() * 70.0, FVector(40.0), ELFSurface::Solid, ELFProp::Cover));
		TestTrue(TEXT("start with a valid selection"), AimAt(Assist, Plan, Scene, Eye, Muzzle, Bell) && Plan.End == ELFShotEnd::Disarmed);
		TestFalse(TEXT("a new crate at the eye or muzzle breaks the selection"), AimAt(Assist, Plan, Blocked, Eye, Muzzle, Bell));
	}
	AimAt(Assist, Plan, Scene, Eye, Muzzle, Bell);
	for (FLFShape& Shape : Scene.Shapes)
	{
		if (Shape.Surface == ELFSurface::GunHand)
		{
			Shape.bEnabled = false;
		}
	}
	AimAt(Assist, Plan, Scene, Eye, Muzzle, Bell);
	TestTrue(TEXT("the lost hand cannot be disarmed from the cache"), Plan.End != ELFShotEnd::Disarmed);
	TestFalse(TEXT("looking well away from metal keeps free aim"), AimAt(Assist, Plan, Scene, Eye, Muzzle, Eye + FVector::UpVector));
	TestFalse(TEXT("aiming directly at glass keeps the ordinary line"), AimAt(Assist, Plan, Scene, Eye, Muzzle, LFDeck::PropCentre(ELFProp::Lamp)));

	// Slide along the same plate to a different lane with a clear, lethal reflection.
	const FVector FirstEye = LFDeck::PlayerStartFeet() + FVector(-10.0, -1.0, 160.0);
	const FVector FirstMuzzle = LFDeck::PlayerStartFeet() + FVector(-30.0, -3.0, 160.0);
	Scene = AtCover(ELFMan::Teague, 0);
	const FVector Winch = LFDeck::PropCentre(ELFProp::Winch);
	TestTrue(TEXT("a bank shot can take a gun"), AimAt(Assist, Plan, Scene, FirstEye, FirstMuzzle, Winch + FVector(0.0, 140.0, 0.0))
		&& Plan.End == ELFShotEnd::Disarmed && Plan.Man == LFIndex(ELFMan::Teague));
	TestTrue(TEXT("deliberate movement across the plate can select another physical outcome"),
		AimAt(Assist, Plan, Scene, FirstEye, FirstMuzzle, Winch - FVector(0.0, 100.0, 0.0))
		&& Plan.End == ELFShotEnd::Killed && Plan.Man == LFIndex(ELFMan::Pike));

	// No men in this lane. The bell still offers the lamp as an environmental shot.
	Scene.Shapes = LFDeck::StaticShapes();
	TestTrue(TEXT("a quiet bank through the lamp remains available"), AimAt(Assist, Plan, Scene, Eye, Muzzle, Bell)
		&& Plan.End == ELFShotEnd::Nothing && Plan.bThroughLamp && Plan.Bounces == 1);
	return true;
}

#endif
