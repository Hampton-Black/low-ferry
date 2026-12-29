#pragma once

#include "CoreMinimal.h"

struct FLFShape;

/** A particular face of a load. Work in the box frame so turning a crate turns its crossing too. */
struct FLFLoadFace
{
	int32 Index = INDEX_NONE;
	FVector Through = FVector::ZeroVector;
	double Gap = 0, Depth = 0, Height = 0, Room = 0, Alignment = 0;

	bool CanCross() const;
	bool CanShelter() const;
	/** Feet relative to takeoff. Each clip plants at the front edge, clears the lid and lands beyond it. */
	FVector Offset(float Phase, bool bRunning) const;
};

namespace LFTraversal
{
	FLFLoadFace FindLoad(const FVector& Feet, const FVector& Forward);
}
