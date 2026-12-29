#include "Rules/LFAimAssist.h"

#include "Rules/LFTuning.h"

namespace LFAimAssistPrivate
{
	double DegreesApart(const FVector& A, const FVector& B)
	{
		return FMath::RadiansToDegrees(FMath::Atan2(FVector::CrossProduct(A, B).Size(), FVector::DotProduct(A, B)));
	}

	// A visible contact must be the near face, including on the curved bell. Trace slightly
	// past it to avoid dropping a valid point to roundoff at the end of the segment.
	bool Visible(const FLFShotScene& Scene, const FVector& Eye, const FVector& Point, ELFProp Prop)
	{
		FLFSceneHit Hit;
		return Scene.Trace(Eye, Point + (Point - Eye).GetSafeNormal() * 0.1, Hit)
			&& Hit.Surface == ELFSurface::Metal && Hit.Prop == Prop && Hit.Point.Equals(Point, 0.1);
	}

	// Aim backwards from a possible destination. A flat stern plate mirrors the target.
	// On the bell the normal bisects the two rays, so refine that normal on the sphere.
	// These are guesses only. The ordinary solver checks all contacts in order.
	bool BankPoint(const FLFShape& Metal, const FVector& Muzzle, const FVector& Target, FVector& Point)
	{
		if (Metal.bSphere)
		{
			Point = Metal.Center;
			for (int32 Step = 0; Step < 4; ++Step)
			{
				const FVector Normal = ((Muzzle - Point).GetSafeNormal() + (Target - Point).GetSafeNormal()).GetSafeNormal();
				Point = Metal.Center + Normal * Metal.Radius;
			}
			return true;
		}

		// The winch and anchor chain both face north (+X).
		const double Face = Metal.Center.X + Metal.HalfSize.X;
		const double Near = Muzzle.X - Face;
		const double Far = Target.X - Face;
		if (Near <= 0.0 || Far <= 0.0)
		{
			return false;
		}
		Point = Muzzle + (Target - Muzzle) * (Near / (Near + Far));
		Point.X = Face;
		return FMath::Abs(Point.Y - Metal.Center.Y) <= Metal.HalfSize.Y
			&& FMath::Abs(Point.Z - Metal.Center.Z) <= Metal.HalfSize.Z;
	}
}

void FLFAimAssist::Reset()
{
	Previous = FLFShotPlan();
	AcquiredDirection = FVector::ZeroVector;
}

bool FLFAimAssist::TryAssist(const FLFShotScene& Scene, const FVector& Origin, const FVector& Direction,
	const FVector& Muzzle, FLFShotPlan& InOutPlan, bool bLampLit)
{
	using namespace LFAimAssistPrivate;
	const FVector Aim = Direction.GetSafeNormal();
	FLFSceneHit UnderAim;
	Scene.Trace(Origin, Origin + Aim * LFTuning::MaxSegmentLength, UnderAim);
	if (Aim.IsZero() || InOutPlan.bBent || !InOutPlan.bValid || (InOutPlan.bThroughLamp && InOutPlan.Bounces == 0)
		|| UnderAim.Surface == ELFSurface::Man || UnderAim.Surface == ELFSurface::GunHand || UnderAim.Surface == ELFSurface::Glass
		|| (InOutPlan.Bounces == 0 && InOutPlan.End != ELFShotEnd::Nothing))
	{
		Reset();
		return false;
	}

	// Retain a selection through a little input noise without redoing the whole search.
	// Don't keep a warning when a new hand appears while the player watches the surface.
	if (Previous.Bounces > 0 && Previous.End == ELFShotEnd::Disarmed
		&& DegreesApart(Aim, AcquiredDirection) <= LFTuning::AssistHoldDegrees
		&& (UnderAim.Surface != ELFSurface::Metal || UnderAim.Prop == Previous.Touched[0])
		&& DegreesApart(Aim, Previous.Points[1] - Origin) <= LFTuning::AssistHandDegrees + LFTuning::AssistHoldDegrees
		&& Visible(Scene, Origin, Previous.Points[1], Previous.Touched[0]))
	{
		FLFShotPlan Again = LFShotSolver::SolveStraight(Scene, Muzzle, Previous.Points[1]);
		if (Again.End == Previous.End && Again.Man == Previous.Man && Again.Touched == Previous.Touched && Again.Bounces == Previous.Bounces)
		{
			InOutPlan = MoveTemp(Again);
			return true;
		}
	}

	FLFShotPlan Best;
	double BestScore = TNumericLimits<double>::Max();
	for (const FLFShape& Metal : Scene.Shapes)
	{
		if (!Metal.bEnabled || Metal.Surface != ELFSurface::Metal || Metal.Prop == ELFProp::None)
		{
			continue;
		}
		const bool bLookingAt = UnderAim.Prop == Metal.Prop && UnderAim.Surface == ELFSurface::Metal;
		if (!bLookingAt && UnderAim.Surface == ELFSurface::Metal)
		{
			continue;
		}
		const FVector ToCenter = Metal.Center - Origin;
		const double Size = Metal.bSphere ? Metal.Radius : Metal.HalfSize.Size();
		if (FVector::DotProduct(ToCenter, Aim) <= 0.0 ||
			FVector::CrossProduct(ToCenter, Aim).Size() > Size + ToCenter.Size() * FMath::Sin(FMath::DegreesToRadians(LFTuning::AssistEdgeDegrees)))
		{
			continue;
		}

		// At most four bodies, four hands and a lamp on this deck. No volume grid.
		for (const FLFShape& Target : Scene.Shapes)
		{
			const bool bHand = Target.Surface == ELFSurface::GunHand;
			const bool bBody = Target.Surface == ELFSurface::Man;
			if (!Target.bEnabled || (!bHand && !bBody && Target.Prop != ELFProp::Lamp))
			{
				continue;
			}
			const double Radius = bHand ? LFTuning::AssistHandDegrees : bBody ? LFTuning::AssistBodyDegrees : LFTuning::AssistWarningDegrees;
			const double Limit = bLookingAt ? Radius : FMath::Min(Radius, LFTuning::AssistEdgeDegrees);
			// The shoulder camera can see only a sliver of plate beside a crate. Try both
			// edges of the actual hand if the reflection to its centre is hidden.
			constexpr double Side[] = { 0.0, 0.94, -0.94 };
			for (int32 Probe = 0; Probe < (bHand ? 3 : 1); ++Probe)
			{
				FVector Point;
				if (!BankPoint(Metal, Muzzle, Target.Center + FVector(0.0, Side[Probe] * Target.Radius, 0.0), Point))
				{
					continue;
				}
				const double Angle = DegreesApart(Aim, Point - Origin);
				if (Angle > Limit || !Visible(Scene, Origin, Point, Metal.Prop))
				{
					continue;
				}

				FLFShotPlan Plan = LFShotSolver::SolveStraight(Scene, Muzzle, Point);
				const ELFShotEnd Wanted = bHand ? ELFShotEnd::Disarmed : bBody ? ELFShotEnd::Killed : ELFShotEnd::Nothing;
				if (Plan.Bounces == 0 || Plan.Touched.IsEmpty() || Plan.Touched[0] != Metal.Prop
					|| !Plan.Points[1].Equals(Point, 0.1) || Plan.End != Wanted
					|| (bHand || bBody ? Plan.Man != Target.Man : !Plan.bThroughLamp))
				{
					continue;
				}
				const bool bSame = Previous.End == Plan.End && Previous.Man == Plan.Man && Previous.Touched == Plan.Touched;
				// Compare fractions of the allowed correction so a reachable hand is easier
				// to select. Use a little hysteresis where two choices overlap.
				// Two drawing hands at the rail can be a fraction of a degree apart on the bell.
				// Favour the two contacts on a loose aim. A precise hit still costs zero.
				const bool bBellAndLamp = bLampLit && bLookingAt && Metal.Prop == ELFProp::Bell && bHand && Plan.bThroughLamp;
				const double Cost = bBellAndLamp ? LFTuning::BellLampHandCost : 1.;
				const double Score = (Cost * Angle - (bSame ? LFTuning::AssistHoldDegrees : 0.0)) / Radius;
				if (Score < BestScore)
				{
					Best = MoveTemp(Plan);
					BestScore = Score;
				}
				break;
			}
		}
	}

	AcquiredDirection = Aim;
	Previous = MoveTemp(Best);
	if (!Previous.bValid)
	{
		return false;
	}
	InOutPlan = Previous;
	return true;
}
