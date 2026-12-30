#include "Rules/LFPerformance.h"

#include "Rules/LFTuning.h"

float FLFAttention::Beat(float Time, float Start, float In, float Out, float End)
{
	return FMath::SmoothStep(Start, In, Time) - FMath::SmoothStep(Out, End, Time);
}

float FLFAttention::Blink(float Since)
{
	const float Open = LFTuning::LidShutSeconds + LFTuning::LidHoldSeconds;
	return Beat(Since, 0.f, LFTuning::LidShutSeconds, Open, Open + LFTuning::LidOpenSeconds);
}

void FLFAttention::Advance(float Seconds, ELFFamilyRole Role, bool bClose, bool bSpeaking)
{
	Step = FMath::Max(0.f, Seconds);
	Clock += Step;
	NearAge = bClose ? FMath::Max(0.f, NearAge) + Step : -1;
	if (!bSpeaking && LineAge >= 0) AwayAge = 0;
	LineAge = bSpeaking ? FMath::Max(0.f, LineAge) + Step : -1;
	AwayAge = bSpeaking || AwayAge < 0 ? -1 : AwayAge + Step;

	// The initial offset and irregular intervals belong to the actor. Taking a
	// different route through town cannot disturb the draw order or another actor.
	if (NextBlink < 0)
	{
		Offset = int32(Role);
		NextBlink = 1.23f + .29f * ((Offset * 7) % 13);
	}
	NextBlink -= Step;
	SinceBlink += Step;
	while (NextBlink <= 0)
	{
		constexpr float Intervals[] = {3.19f, 4.54f, 2.38f, 4.72f, 3.84f, 5.19f, 2.73f};
		SinceBlink = -NextBlink;
		bDouble = (Count + Offset * 4) % 9 == 3;
		NextBlink += Intervals[(Count + Offset) % UE_ARRAY_COUNT(Intervals)] + Offset * .031f;
		++Count;
	}
}

float FLFAttention::Hold() const
{
	return AwayAge < 0 ? 0.f : 1.f - FMath::SmoothStep(LFTuning::WickHoldSeconds, LFTuning::WickHoldSeconds + .48f, AwayAge);
}

FLFGaze FLFAttention::Look(const FLFExpression& Intent, float PendingYaw, float PendingPitch)
{
	const float Drift = 1.f - FMath::Clamp(Intent.Still, 0.f, 1.f);
	const float T = float(FMath::Fmod(Clock + Offset * 1.37, 6.73));
	// Fixate between very short changes of focus. A sustained sine here would
	// make the eyes swim even when the person is trying to hold a look.
	const float Shift = Beat(T, .4f, .47f, .91f, .99f) - .76f * Beat(T, 2.76f, 2.84f, 3.9f, 4.f);
	const float Dip = Beat(T, 1.6f, 1.68f, 2.34f, 2.42f) - .5f * Beat(T, 4.84f, 4.91f, 5.2f, 5.28f);
	const float AimX = Intent.Side - FMath::Clamp(PendingYaw * .031f, -.36f, .36f) + Shift * .071f * Drift;
	const float AimY = Intent.Down - FMath::Clamp(PendingPitch * .022f, -.14f, .18f) + Dip * .046f * Drift;
	const float Ease = 1.f - FMath::Exp(-Step / LFTuning::GazeResponseSeconds);
	Side = FMath::Lerp(Side, FMath::Clamp(AimX, -LFTuning::EyeTravelAcross, LFTuning::EyeTravelAcross), Ease);
	Down = FMath::Lerp(Down, FMath::Clamp(AimY, -LFTuning::EyeTravelUp, LFTuning::EyeTravelDown), Ease);
	Narrow = FMath::Lerp(Narrow, FMath::Clamp(Intent.Narrow, 0.f, 1.f), 1.f - FMath::Exp(-Step * 13.f));

	const float Follow = 1.f - FMath::Exp(-Step * 8.f);
	Lift = FMath::Lerp(Lift, Intent.Lift, Follow);
	Asymmetry = FMath::Lerp(Asymmetry, Intent.Asymmetry, Follow);
	auto Eye = [&](float Bias)
	{
		const float Delay = Bias * (Offset % 2 ? .004f : -.004f);
		float Rest = Blink(SinceBlink + Delay);
		if (bDouble) Rest = FMath::Max(Rest, .86f * Blink(SinceBlink + Delay - .31f));
		const float Shut = FMath::Clamp(FMath::Max(Intent.Blink, Rest * Drift), 0.f, 1.f);
		const float Lid = FMath::Clamp(Narrow * (1.f + Bias * .094f) + FMath::Max(0.f, Down) * .34f, 0.f, .36f);
		const float Brow = FMath::Clamp(Lift + Bias * Asymmetry - Shut * .034f,
			-LFTuning::BrowGather, LFTuning::BrowLift);
		return FLFEyePose{Side + Bias * .017f, Down, FMath::Lerp(Lid, 1.f, Shut), Brow};
	};
	return {Eye(1.f), Eye(-1.f)};
}

FLFWireBeat FLFWireBeat::Sample(const FLFAttention& Attention, bool bReturned)
{
	FLFWireBeat B;
	const float Near = Attention.Approach();
	const float Line = Attention.Speaking();
	if (bReturned)
	{
		// Catch the caller first. Wait a fraction before turning the neck.
		B.Turn = FMath::SmoothStep(.19f, .59f, Near);
		B.Hold = Attention.Hold();
		B.Turn = FMath::Max(B.Turn, B.Hold);
		// One downward check of his gun hand during the line. Do not loop it
		// when the player leaves the text up to study his face.
		B.Hand = FLFAttention::Beat(Line, 1.67f, 1.84f, 2.38f, 2.52f);
		B.Eyes.Side = .34f * B.Hand;
		B.Eyes.Down = .39f * B.Hand - .032f;
		B.Eyes.Lift = -.045f - .05f * B.Hand;
		B.Eyes.Asymmetry = .119f * FLFAttention::Beat(Line, 2.56f, 2.96f, 3.89f, 4.53f);
		B.Eyes.Narrow = .064f + .108f * FLFAttention::Beat(Line, 2.52f, 2.9f, 3.94f, 4.68f);
		B.Eyes.Still = FMath::Max3(B.Hold, FLFAttention::Beat(Near, -.01f, 0.f, 1.17f, 1.58f),
			FLFAttention::Beat(Line, -.01f, 0.f, 4.21f, 4.7f));
	}
	else
	{
		// A price, a form, then the clerk. No second look at Haldane.
		B.Study = FLFAttention::Beat(Near, 0.f, .27f, .83f, 1.21f);
		B.Release = FMath::SmoothStep(.74f, 1.58f, Near);
		B.Eyes.Down = .32f * FLFAttention::Beat(Near, 0.f, .1f, .73f, .88f);
		B.Eyes.Side = .26f * B.Study + .32f * FLFAttention::Beat(Near, .82f, .92f, 1.64f, 2.4f);
		B.Eyes.Lift = .124f * FLFAttention::Beat(Near, .79f, 1.37f, 2.53f, 3.22f);
		B.Eyes.Blink = FMath::Max(FLFAttention::Blink(Near - .71f), FLFAttention::Blink(Line - 1.2f));
		B.Eyes.Still = FLFAttention::Beat(Near, -.01f, 0.f, 1.5f, 2.f);
		if (Line >= 0)
		{
			B.Eyes.Lift = .115f * FLFAttention::Beat(Line, .36f, .74f, 1.12f, 1.78f);
			B.Eyes.Down = .24f * FLFAttention::Beat(Line, 1.09f, 1.32f, 1.87f, 2.11f);
			B.Eyes.Side = .39f * FLFAttention::Beat(Line, 2.46f, 2.61f, 3.45f, 3.62f);
		}
	}
	return B;
}
