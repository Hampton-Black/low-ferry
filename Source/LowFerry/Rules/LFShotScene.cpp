#include "Rules/LFShotScene.h"

/**
 * The geometry behind every shot. A shape is treated as a closed solid: a point on its
 * surface counts as inside it. So a stretch "enters from outside" only when it starts
 * strictly outside the shape and reaches its surface further along, at a distance greater
 * than zero and no greater than the length of the stretch.
 */
namespace LFShotScenePrivate
{
	/** A direction component smaller than this runs along a pair of box faces, not across them. */
	constexpr double ParallelTolerance = 1.0e-12;

	/** A stretch shorter than this (cm) has no direction and meets nothing. */
	constexpr double MinStretchLength = 1.0e-9;

	/**
	 * Where the ray Start + Direction * t first enters a ball from outside.
	 * Direction must be unit length. OutDistance is t, in cm, and is always greater than zero.
	 */
	bool EnterSphere(const FLFShape& Shape, const FVector& Start, const FVector& Direction, double& OutDistance, FVector& OutNormal)
	{
		const double Radius = Shape.Radius;
		if (Radius <= 0.0)
		{
			return false;
		}

		// |Offset + Direction * t|^2 = Radius^2  ->  t^2 + 2 B t + C = 0
		const FVector Offset = Start - Shape.Center;
		const double C = Offset.SizeSquared() - Radius * Radius;
		if (C <= 0.0)
		{
			// Starts inside the ball, or on its surface.
			return false;
		}

		const double B = FVector::DotProduct(Offset, Direction);
		if (B >= 0.0)
		{
			// Outside and not getting any closer.
			return false;
		}

		const double Discriminant = B * B - C;
		if (Discriminant < 0.0)
		{
			return false;
		}

		// The nearer root, written so that it does not lose precision close to the surface.
		const double Distance = C / (FMath::Sqrt(Discriminant) - B);
		if (!(Distance > 0.0))
		{
			return false;
		}

		OutDistance = Distance;
		OutNormal = (Offset + Direction * Distance).GetSafeNormal(UE_SMALL_NUMBER, -Direction);
		return true;
	}

	/**
	 * Where the ray Start + Direction * t first enters a box from outside. The box may be turned
	 * about Z: the ray is carried into the box's own frame, tested against its three pairs of
	 * faces, and the normal of the face it enters by is carried back out.
	 * Direction must be unit length. OutDistance is t, in cm, and is always greater than zero.
	 */
	bool EnterBox(const FLFShape& Shape, const FVector& Start, const FVector& Direction, double& OutDistance, FVector& OutNormal)
	{
		const double YawRadians = Shape.YawDegrees * (UE_DOUBLE_PI / 180.0);
		const double CosYaw = FMath::Cos(YawRadians);
		const double SinYaw = FMath::Sin(YawRadians);

		// World -> box frame is a turn by minus the yaw.
		const FVector Offset = Start - Shape.Center;
		const double LocalStart[3] =
		{
			Offset.X * CosYaw + Offset.Y * SinYaw,
			Offset.Y * CosYaw - Offset.X * SinYaw,
			Offset.Z
		};
		const double LocalDirection[3] =
		{
			Direction.X * CosYaw + Direction.Y * SinYaw,
			Direction.Y * CosYaw - Direction.X * SinYaw,
			Direction.Z
		};
		const double Half[3] =
		{
			FMath::Abs(Shape.HalfSize.X),
			FMath::Abs(Shape.HalfSize.Y),
			FMath::Abs(Shape.HalfSize.Z)
		};

		double Enter = -TNumericLimits<double>::Max();
		double Leave = TNumericLimits<double>::Max();
		int32 EnterAxis = -1;
		double EnterSide = 0.0;

		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			if (FMath::Abs(LocalDirection[Axis]) < ParallelTolerance)
			{
				// Running along this pair of faces: either between them all the way, or never.
				if (LocalStart[Axis] < -Half[Axis] || LocalStart[Axis] > Half[Axis])
				{
					return false;
				}
				continue;
			}

			// Heading up the axis the ray comes in by the low face, whose normal points down the axis.
			double AxisEnter = (-Half[Axis] - LocalStart[Axis]) / LocalDirection[Axis];
			double AxisLeave = (Half[Axis] - LocalStart[Axis]) / LocalDirection[Axis];
			double Side = -1.0;
			if (AxisEnter > AxisLeave)
			{
				Swap(AxisEnter, AxisLeave);
				Side = 1.0;
			}

			// Strictly greater: where two faces are reached together, the earlier axis keeps the hit.
			if (AxisEnter > Enter)
			{
				Enter = AxisEnter;
				EnterAxis = Axis;
				EnterSide = Side;
			}
			if (AxisLeave < Leave)
			{
				Leave = AxisLeave;
			}
			if (Enter > Leave)
			{
				return false;
			}
		}

		if (EnterAxis < 0 || !(Enter > 0.0))
		{
			// Starts inside the box or on its surface, or the box is behind the start.
			return false;
		}

		OutDistance = Enter;
		switch (EnterAxis)
		{
		case 0:
			// The box's own X axis, turned back into the world.
			OutNormal = FVector(EnterSide * CosYaw, EnterSide * SinYaw, 0.0);
			break;
		case 1:
			// The box's own Y axis, turned back into the world.
			OutNormal = FVector(-EnterSide * SinYaw, EnterSide * CosYaw, 0.0);
			break;
		default:
			OutNormal = FVector(0.0, 0.0, EnterSide);
			break;
		}
		return true;
	}

	bool EnterShape(const FLFShape& Shape, const FVector& Start, const FVector& Direction, double& OutDistance, FVector& OutNormal)
	{
		return Shape.bSphere
			? EnterSphere(Shape, Start, Direction, OutDistance, OutNormal)
			: EnterBox(Shape, Start, Direction, OutDistance, OutNormal);
	}
}

FLFShape FLFShape::Box(const FVector& InCenter, const FVector& FullSize, ELFSurface InSurface, ELFProp InProp, double InYawDegrees)
{
	FLFShape Shape;
	Shape.bSphere = false;
	Shape.Center = InCenter;
	Shape.HalfSize = FullSize * 0.5;
	Shape.YawDegrees = InYawDegrees;
	Shape.Surface = InSurface;
	Shape.Prop = InProp;
	return Shape;
}

FLFShape FLFShape::Sphere(const FVector& InCenter, double InRadius, ELFSurface InSurface, ELFProp InProp)
{
	FLFShape Shape;
	Shape.bSphere = true;
	Shape.Center = InCenter;
	Shape.Radius = InRadius;
	Shape.Surface = InSurface;
	Shape.Prop = InProp;
	return Shape;
}

bool FLFShotScene::Trace(const FVector& From, const FVector& To, FLFSceneHit& OutHit, TConstArrayView<int32> Ignore) const
{
	const FVector Span = To - From;
	const double Length = Span.Size();
	if (Length < LFShotScenePrivate::MinStretchLength)
	{
		return false;
	}
	const FVector Direction = Span / Length;

	int32 BestIndex = -1;
	double BestDistance = 0.0;
	FVector BestNormal = FVector::UpVector;

	for (int32 Index = 0; Index < Shapes.Num(); ++Index)
	{
		const FLFShape& Shape = Shapes[Index];
		if (!Shape.bEnabled || Ignore.Contains(Index))
		{
			continue;
		}

		double Distance = 0.0;
		FVector Normal = FVector::UpVector;
		if (!LFShotScenePrivate::EnterShape(Shape, From, Direction, Distance, Normal) || Distance > Length)
		{
			continue;
		}

		// Strictly nearer: on an exact tie the lower index, found first, keeps the hit.
		if (BestIndex < 0 || Distance < BestDistance)
		{
			BestIndex = Index;
			BestDistance = Distance;
			BestNormal = Normal;
		}
	}

	if (BestIndex < 0)
	{
		return false;
	}

	const FLFShape& Shape = Shapes[BestIndex];
	OutHit.ShapeIndex = BestIndex;
	OutHit.Point = From + Direction * BestDistance;
	OutHit.Normal = BestNormal;
	OutHit.Distance = BestDistance;
	OutHit.Surface = Shape.Surface;
	OutHit.Prop = Shape.Prop;
	OutHit.Man = Shape.Man;
	return true;
}

bool FLFShotScene::IsBlocked(const FVector& From, const FVector& To) const
{
	const FVector Span = To - From;
	const double Length = Span.Size();
	if (Length < LFShotScenePrivate::MinStretchLength)
	{
		return false;
	}
	const FVector Direction = Span / Length;

	for (const FLFShape& Shape : Shapes)
	{
		if (!Shape.bEnabled || (Shape.Surface != ELFSurface::Solid && Shape.Surface != ELFSurface::Metal))
		{
			continue;
		}

		double Distance = 0.0;
		FVector Normal = FVector::UpVector;
		if (LFShotScenePrivate::EnterShape(Shape, From, Direction, Distance, Normal) && Distance <= Length)
		{
			return true;
		}
	}
	return false;
}

int32 FLFShotScene::Add(const FLFShape& Shape)
{
	return Shapes.Add(Shape);
}
