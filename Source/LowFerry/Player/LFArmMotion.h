#pragma once

#include "CoreMinimal.h"

/**
 * Wrist and elbow measured from the moving shoulder in the performer's aiming plane.
 * On transitions X, Z and Pitch are fractions of the trip from rest to aim. On recoil
 * all channels are additive, in centimetres and degrees. No root motion is stored.
 */
struct FLFArmKey
{
	float X = 0, Side = 0, Z = 0, Pitch = 0;
	float Elbow = 0, Yaw = 0, Lean = 0, Finger = 0;
};

struct FLFArmMotion
{
	TArray<FLFArmKey> Keys;
	FLFArmKey Sample(float T) const;

	/** Read a complete set or leave the original animations intact. */
	static bool Load(const TCHAR* Filename, int32 Source, TArrayView<FLFArmMotion> Tracks);
};
