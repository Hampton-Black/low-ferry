#pragma once

#include "CoreMinimal.h"

struct FReferenceSkeleton;

/** Sampled parent-relative rotations. Only the pelvis translates. Travel belongs to the capsule. */
struct FLFBodyClip
{
	float Stride = 0;
	TArray<FVector3f> Pelvis;
	TArray<FQuat4f> Pose;
	void Sample(float Phase, float Weight, TArray<FTransform>& Out, bool bLoop = true) const;
	static bool Load(const FReferenceSkeleton& Rig, const TCHAR* File, TArrayView<FLFBodyClip> Clips);
};
