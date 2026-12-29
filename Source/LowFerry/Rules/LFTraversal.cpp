#include "Rules/LFTraversal.h"

#include "Rules/LFDeckLayout.h"
#include "Rules/LFTuning.h"

FLFLoadFace LFTraversal::FindLoad(const FVector& Feet, const FVector& Forward)
{
	FLFLoadFace Best;
	if (FMath::Abs(Feet.Z - LFDeck::FloorZ) > 6) return Best;
	const TArray<FLFShape>& Pieces = LFDeck::StaticShapes();
	for (int32 Index = 0; Index < Pieces.Num(); ++Index)
	{
		const FLFShape& Piece = Pieces[Index];
		if (!LFDeck::IsCargo(Piece)) continue;
		const FRotator Rotation(0, Piece.YawDegrees, 0);
		const FVector At = Rotation.UnrotateVector(Feet - Piece.Center);
		for (int32 Axis = 0; Axis < 2; ++Axis)
		{
			const double Gap = FMath::Abs(At[Axis]) - Piece.HalfSize[Axis];
			const double Room = Piece.HalfSize[1 - Axis] - FMath::Abs(At[1 - Axis]);
			if (Gap < 0 || Gap > LFTuning::VaultReach || Room < 0) continue;
			FVector Through = FVector::ZeroVector;
			Through[Axis] = At[Axis] > 0 ? -1 : 1;
			Through = Rotation.RotateVector(Through);
			const double Alignment = Through.Dot(Forward);
			if (Alignment < LFTuning::CoverViewDot || (Best.Index != INDEX_NONE && Best.Gap < Gap)) continue;
			Best = {Index, Through, Gap, 2 * Piece.HalfSize[Axis], Piece.Center.Z + Piece.HalfSize.Z - Feet.Z, Room, Alignment};
		}
	}
	return Best;
}

bool FLFLoadFace::CanCross() const
{
	return Index != INDEX_NONE && Alignment >= LFTuning::VaultDot && Room >= 23.0 && Depth <= 90.0;
}

bool FLFLoadFace::CanShelter() const
{
	return Index != INDEX_NONE && Gap <= LFTuning::CoverDistance;
}

FVector FLFLoadFace::Offset(float Phase, bool bRunning) const
{
	// Measured samples of the exported 1 m vault. Align the approach, time on top
	// and landing separately so the planted hand doesn't slide with approach distance.
	struct FSample { double T, X, Z; };
	constexpr FSample Stand[] = {
		{0,-77,0}, {4,-65,0}, {7,-48,6}, {9,-37,16}, {10,-33,29}, {12,-25,77},
		{14,-7,104}, {16,24,106}, {18,55,104}, {20,85,94}, {22,117,68}, {24,146,42}, {26,172,11}, {27,185,0}
	};
	constexpr FSample Run[] = {
		{0,-131,0}, {2,-96,0}, {4,-62,28}, {5,-44,53}, {7,-10,103}, {9,15,105},
		{11,35,105}, {13,62,104}, {15,93,88}, {17,125,62}, {19,152,34}, {21,179,0}
	};
	const TArrayView<const FSample> Track = bRunning ? MakeArrayView(Run) : MakeArrayView(Stand);
	const double At = FMath::Clamp(Phase, 0.f, 1.f) * Track.Last().T;
	int32 I = 1;
	while (I + 1 < Track.Num() && Track[I].T < At) ++I;
	const FSample& P = Track[I - 1];
	const FSample& Q = Track[I];
	const double T = (At - P.T) / (Q.T - P.T);
	const double X = FMath::Lerp(P.X, Q.X, T);
	const double Z = FMath::Lerp(P.Z, Q.Z, T);
	const double Plant = -FMath::Min(Gap, 37.0);
	double Across = X < -37 ? FMath::GetMappedRangeValueClamped(FVector2D(Track[0].X, -37), FVector2D(-Gap, Plant), X)
		: FMath::GetMappedRangeValueClamped(FVector2D(-37, 62), FVector2D(Plant, Depth + 3), X);
	if (X > 62)
	{
		Across = FMath::GetMappedRangeValueClamped(FVector2D(62, Track.Last().X), FVector2D(Depth + 3, Depth + LFTuning::VaultLanding), X);
	}
	return Through * (Gap + Across) + FVector::UpVector * (Z * Height / 100.0);
}
