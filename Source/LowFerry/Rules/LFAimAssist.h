#pragma once

#include "Rules/LFShotSolver.h"

/** Local aim correction for a bank shot. One instance per player, reset between breaths. */
class FLFAimAssist
{
public:
	void Reset();

	/** Replace free aim only with a verified reflection from the current muzzle. */
	bool TryAssist(const FLFShotScene& Scene, const FVector& Origin, const FVector& Direction,
		const FVector& Muzzle, FLFShotPlan& InOutPlan, bool bLampLit);

private:
	/** The last contact is only a suggestion. It must still be visible and solve to the same outcome. */
	FVector AcquiredDirection = FVector::ZeroVector;
	FLFShotPlan Previous;
};
