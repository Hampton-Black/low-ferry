#include "Rules/LFShotSolver.h"

#include "Rules/LFTuning.h"

namespace LFShotSolverPrivate
{
	/** After a bounce the next stretch starts this far (cm) off the surface, along the new direction. */
	constexpr double BounceNudge = 0.1;

	/** No plan goes round its loop more often than this, whatever the scene holds. */
	constexpr int32 MaxIterations = 16;

	/** A bent line is drawn and tested as this many straight pieces. */
	constexpr int32 BendPieces = 24;

	/** FindAim tries this many points along each side of a metal shape. */
	constexpr int32 AimGridSteps = 9;

	/**
	 * Files a prop the line has met. Only the fixed things on the deck are props:
	 * a man's body and his gun hand are not listed.
	 */
	void NoteProp(FLFShotPlan& Plan, const FLFSceneHit& Hit)
	{
		if (Hit.Prop == ELFProp::None)
		{
			return;
		}

		Plan.Touched.Add(Hit.Prop);
		if (Hit.Prop == ELFProp::Lamp)
		{
			Plan.bThroughLamp = true;
		}
		else if (Hit.Prop == ELFProp::Winch)
		{
			Plan.bHitsWinch = true;
		}
	}

	/** A point on the quadratic curve From -> To pulled toward Control, at Alpha from 0 to 1. */
	FVector CurvePoint(const FVector& From, const FVector& Control, const FVector& To, double Alpha)
	{
		const double Rest = 1.0 - Alpha;
		return From * (Rest * Rest) + Control * (2.0 * Rest * Alpha) + To * (Alpha * Alpha);
	}

	/**
	 * Flies one curve, piece by piece. True if the first man or solid thing it meets is Man's own
	 * body, in which case OutPlan is the finished plan. Glass is passed and noted. Anything else
	 * (solid, metal, another man, any gun hand) rejects the curve, and so does never reaching him.
	 */
	bool TryCurve(const FLFShotScene& Scene, const FVector& Muzzle, const FVector& Control, const FVector& Chest, int32 Man, FLFShotPlan& OutPlan)
	{
		FLFShotPlan Plan;
		Plan.bBent = true;
		Plan.Points.Add(Muzzle);

		TArray<int32> Passed;
		int32 GlassPassed = 0;
		FVector PieceStart = Muzzle;

		for (int32 Piece = 1; Piece <= BendPieces; ++Piece)
		{
			const FVector PieceEnd = (Piece == BendPieces)
				? Chest
				: CurvePoint(Muzzle, Control, Chest, static_cast<double>(Piece) / static_cast<double>(BendPieces));

			// Glass already passed on this piece is ignored for the rest of it. A later piece that
			// starts inside the same glass cannot meet it again, because it does not enter it.
			Passed.Reset();
			for (;;)
			{
				FLFSceneHit Hit;
				if (!Scene.Trace(PieceStart, PieceEnd, Hit, Passed))
				{
					break;
				}

				if (Hit.Surface == ELFSurface::Glass)
				{
					if (++GlassPassed > MaxIterations)
					{
						return false;
					}
					NoteProp(Plan, Hit);
					Passed.Add(Hit.ShapeIndex);
					continue;
				}

				if (Hit.Surface == ELFSurface::Man && Hit.Man == Man)
				{
					Plan.Points.Add(Hit.Point);
					Plan.bValid = true;
					Plan.End = ELFShotEnd::Killed;
					Plan.Man = Man;
					OutPlan = MoveTemp(Plan);
					return true;
				}

				return false;
			}

			Plan.Points.Add(PieceEnd);
			PieceStart = PieceEnd;
		}

		return false;
	}

	/** The angle between two directions, in degrees, 0 to 180. Neither needs to be unit length. */
	double AngleBetweenDegrees(const FVector& A, const FVector& B)
	{
		const double Sine = FVector::CrossProduct(A, B).Size();
		const double Cosine = FVector::DotProduct(A, B);
		return FMath::Atan2(Sine, Cosine) * (180.0 / UE_DOUBLE_PI);
	}
}

namespace LFShotSolver
{
	FLFShotPlan SolveStraight(const FLFShotScene& Scene, const FVector& Muzzle, const FVector& AimPoint)
	{
		FLFShotPlan Plan;
		Plan.bValid = true;
		Plan.Points.Add(Muzzle);

		FVector Direction = (AimPoint - Muzzle).GetSafeNormal();
		if (Direction.IsZero())
		{
			// Aimed at the muzzle itself: there is no direction, so the line goes nowhere.
			Plan.Points.Add(Muzzle);
			return Plan;
		}

		// A stretch is measured from the muzzle or the last bounce point, and traced from Start,
		// which after a bounce is a hair further on.
		FVector StretchFrom = Muzzle;
		FVector Start = Muzzle;
		FVector Reached = Muzzle;
		bool bReachedListed = true;
		// The glass already passed on this stretch.
		TArray<int32> Passed;

		for (int32 Iteration = 0; Iteration < LFShotSolverPrivate::MaxIterations; ++Iteration)
		{
			const FVector StretchEnd = StretchFrom + Direction * LFTuning::MaxSegmentLength;

			FLFSceneHit Hit;
			if (!Scene.Trace(Start, StretchEnd, Hit, Passed))
			{
				// Met nothing more: the line ends in the air at the far end of this stretch.
				Plan.Points.Add(StretchEnd);
				return Plan;
			}

			Reached = Hit.Point;
			bReachedListed = false;

			if (Hit.Surface == ELFSurface::Glass)
			{
				// Through it. The same stretch carries on, and this glass is not met again on it.
				LFShotSolverPrivate::NoteProp(Plan, Hit);
				Passed.Add(Hit.ShapeIndex);
				continue;
			}

			if (Hit.Surface == ELFSurface::Metal)
			{
				LFShotSolverPrivate::NoteProp(Plan, Hit);
				Plan.Points.Add(Hit.Point);
				bReachedListed = true;

				if (Plan.Bounces >= LFTuning::MaxBounces)
				{
					// One meeting with metal too many: the line ends here.
					return Plan;
				}

				++Plan.Bounces;
				Direction = (Direction - Hit.Normal * (2.0 * FVector::DotProduct(Direction, Hit.Normal))).GetSafeNormal();
				if (Direction.IsZero())
				{
					return Plan;
				}
				StretchFrom = Hit.Point;
				Start = Hit.Point + Direction * LFShotSolverPrivate::BounceNudge;
				Passed.Reset();
				continue;
			}

			Plan.Points.Add(Hit.Point);
			if (Hit.Surface == ELFSurface::Man)
			{
				Plan.End = ELFShotEnd::Killed;
				Plan.Man = Hit.Man;
			}
			else if (Hit.Surface == ELFSurface::GunHand)
			{
				Plan.End = ELFShotEnd::Disarmed;
				Plan.Man = Hit.Man;
			}
			else
			{
				// Solid: the line stops in it.
				LFShotSolverPrivate::NoteProp(Plan, Hit);
			}
			return Plan;
		}

		// The cap was reached (that takes a great many panes of glass). The line ends at the last thing it met.
		if (!bReachedListed)
		{
			Plan.Points.Add(Reached);
		}
		return Plan;
	}

	FLFShotPlan SolveBend(const FLFShotScene& Scene, const FVector& Muzzle, int32 Man, const FVector& Chest)
	{
		// What comes back when no curve is clear: a bend was asked for, and there is no line.
		FLFShotPlan NoLine;
		NoLine.bBent = true;

		const FVector Span = Chest - Muzzle;
		const double Distance = Span.Size();
		if (Man < 0 || Distance < UE_DOUBLE_KINDA_SMALL_NUMBER)
		{
			return NoLine;
		}

		// Left and right are as the round sees them, flying toward the man with the world's up as up.
		const FVector Forward = Span / Distance;
		FVector Right = FVector::CrossProduct(FVector::UpVector, Forward).GetSafeNormal();
		if (Right.IsZero())
		{
			// Aimed straight up or down: any level direction will do for "sideways".
			Right = FVector::RightVector;
		}

		const FVector Middle = (Muzzle + Chest) * 0.5;
		const double Push = Distance * 0.5;
		const FVector Controls[3] =
		{
			Middle - Right * Push,
			Middle + Right * Push,
			Middle + FVector::UpVector * Push
		};

		for (const FVector& Control : Controls)
		{
			FLFShotPlan Plan;
			if (LFShotSolverPrivate::TryCurve(Scene, Muzzle, Control, Chest, Man, Plan))
			{
				return Plan;
			}
		}

		return NoLine;
	}

	int32 PickAimedMan(const FVector& AimOrigin, const FVector& AimDirection, TConstArrayView<FVector> Chests, TConstArrayView<bool> Eligible, float ConeDegrees)
	{
		const FVector Aim = AimDirection.GetSafeNormal();
		if (Aim.IsZero())
		{
			return -1;
		}

		int32 Best = -1;
		double BestAngle = 0.0;
		for (int32 Index = 0; Index < Chests.Num(); ++Index)
		{
			if (!Eligible.IsValidIndex(Index) || !Eligible[Index])
			{
				continue;
			}

			const FVector ToChest = Chests[Index] - AimOrigin;
			if (ToChest.IsNearlyZero())
			{
				// Standing on the aim's own origin: there is no angle to measure.
				continue;
			}

			const double Angle = LFShotSolverPrivate::AngleBetweenDegrees(Aim, ToChest);
			if (Angle > static_cast<double>(ConeDegrees))
			{
				continue;
			}

			// Strictly smaller: on an exact tie the lower index keeps it.
			if (Best < 0 || Angle < BestAngle)
			{
				Best = Index;
				BestAngle = Angle;
			}
		}
		return Best;
	}

	bool FindAim(const FLFShotScene& Scene, const FVector& Muzzle, TFunctionRef<bool(const FLFShotPlan&)> Want, FVector& OutAimPoint)
	{
		// First the centre of everything that can be hit.
		for (const FLFShape& Shape : Scene.Shapes)
		{
			if (Shape.bEnabled && Want(SolveStraight(Scene, Muzzle, Shape.Center)))
			{
				OutAimPoint = Shape.Center;
				return true;
			}
		}

		// Then a grid through each piece of metal, in the shape's own frame: for a box its own
		// X, Y and Z from face to face; for a ball the cube that just holds it.
		const int32 Steps = LFShotSolverPrivate::AimGridSteps;
		for (const FLFShape& Shape : Scene.Shapes)
		{
			if (!Shape.bEnabled || Shape.Surface != ELFSurface::Metal)
			{
				continue;
			}

			const FVector Half = Shape.bSphere ? FVector(Shape.Radius) : Shape.HalfSize;
			const double YawRadians = Shape.bSphere ? 0.0 : Shape.YawDegrees * (UE_DOUBLE_PI / 180.0);
			const double CosYaw = FMath::Cos(YawRadians);
			const double SinYaw = FMath::Sin(YawRadians);

			for (int32 StepX = 0; StepX < Steps; ++StepX)
			{
				const double LocalX = Half.X * (2.0 * StepX / (Steps - 1) - 1.0);
				for (int32 StepY = 0; StepY < Steps; ++StepY)
				{
					const double LocalY = Half.Y * (2.0 * StepY / (Steps - 1) - 1.0);
					for (int32 StepZ = 0; StepZ < Steps; ++StepZ)
					{
						const double LocalZ = Half.Z * (2.0 * StepZ / (Steps - 1) - 1.0);
						const FVector Candidate = Shape.Center + FVector(
							LocalX * CosYaw - LocalY * SinYaw,
							LocalX * SinYaw + LocalY * CosYaw,
							LocalZ);

						if (Want(SolveStraight(Scene, Muzzle, Candidate)))
						{
							OutAimPoint = Candidate;
							return true;
						}
					}
				}
			}
		}

		return false;
	}
}
