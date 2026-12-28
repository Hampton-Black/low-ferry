#pragma once

#include "Rules/LFTuning.h"

/** A playtest preset, copied into the fight at the deck door. Accessibility stays adjustable. */
struct FLFCombatSettings
{
	bool bClassic = false;
	bool bAssist = true;
	bool bLongWarning = true;
	bool bToggle = false;
	bool bExtended = false;
	bool bEarlyDraw = true;

	static FLFCombatSettings Classic()
	{
		FLFCombatSettings Out;
		Out.bClassic = true;
		Out.bAssist = Out.bLongWarning = Out.bEarlyDraw = false;
		return Out;
	}

	float Breath() const
	{
		if (bExtended) return LFTuning::ExtendedBreath;
		return bClassic ? LFTuning::BreathSeconds : LFTuning::TrialBreath;
	}
	float Rattled() const { return bLongWarning ? LFTuning::LongWarning : LFTuning::RattledSeconds; }
	float Scale() const { return bClassic ? LFTuning::StillTimeScale : LFTuning::TrialTimeScale; }
	float Cone() const { return bClassic ? LFTuning::AimConeDegrees : LFTuning::TrialAimDegrees; }
};
