#pragma once

#include "CoreMinimal.h"

enum class ELFFamilyRole : uint8 { None, Bray, Nat, Teague, Ines, Wick, Tobiah, Jubal, Hester, Odell, Haldane };

/** Offset in iris radii from the painted gaze. Positive is screen right and down. */
struct FLFEyePose
{
	float Side = 0;
	float Down = 0;
	float Closed = 0;
	float Brow = 0; // lift in centimetres, negative to knit
};

struct FLFGaze
{
	FLFEyePose Right, Left;
};

/** The hands and head can anticipate or follow this target. Blink and narrow are fractions. */
struct FLFExpression
{
	float Side = 0, Down = 0;
	float Narrow = 0, Blink = 0;
	float Still = 0;
	float Lift = 0, Asymmetry = 0;
};

/** Visual clocks only. They never advance the night or consume a random number. */
class FLFAttention
{
public:
	void Advance(float Seconds, ELFFamilyRole Role, bool bClose, bool bSpeaking);
	FLFGaze Look(const FLFExpression& Intent, float PendingYaw = 0, float PendingPitch = 0);

	float Approach() const { return NearAge; }
	float Speaking() const { return LineAge; }
	float After() const { return AwayAge; }
	float Hold() const;
	static float Blink(float Since);
	static float Beat(float Time, float Start, float In, float Out, float End);

private:
	double Clock = 0;
	float Step = 0, NearAge = -1, LineAge = -1, AwayAge = -1;
	float NextBlink = -1, SinceBlink = 10;
	int32 Offset = 0, Count = 0;
	bool bDouble = false;
	float Side = 0, Down = 0, Narrow = 0;
	float Lift = 0, Asymmetry = 0;
};

/** Both versions of the encounter at the telegraph counter. */
struct FLFWireBeat
{
	float Study = 0, Release = 0;
	float Turn = 0, Hand = 0, Hold = 0;
	FLFExpression Eyes;
	static FLFWireBeat Sample(const FLFAttention& Attention, bool bReturned);
};
