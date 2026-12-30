#include "Rules/LFShowdownRules.h"

ELFTrigger FLFScrapGun::Pull()
{
	if (IsReloading()) return ELFTrigger::Reloading;
	if (Loaded <= 0) return ELFTrigger::Empty;
	if (Cooldown > 0.0f) return ELFTrigger::Cooling;
	--Loaded;
	Cooldown = LFShowdownTuning::ScrapInterval;
	Bloom = FMath::Min(Bloom + LFShowdownTuning::ScrapBloomPerShot, LFShowdownTuning::ScrapBloomMax);
	return ELFTrigger::Fired;
}

ELFReloadPress FLFScrapGun::PressReload()
{
	if (!IsReloading())
	{
		if (Loaded >= LFShowdownTuning::ScrapChambers || Reserve <= 0) return ELFReloadPress::Refused;
		Elapsed = 0.0f;
		bTried = bQuick = false;
		return ELFReloadPress::Started;
	}
	if (bTried) return ELFReloadPress::Ignored;
	bTried = true;
	if (Elapsed < LFShowdownTuning::ReloadWindowOpens || Elapsed > LFShowdownTuning::ReloadWindowCloses)
	{
		return ELFReloadPress::Missed;
	}
	bQuick = true;
	Elapsed = LFShowdownTuning::ReloadSeconds - LFShowdownTuning::ReloadQuickSeconds;
	return ELFReloadPress::Quick;
}

bool FLFScrapGun::Tick(float RealSeconds)
{
	Cooldown = FMath::Max(0.0f, Cooldown - RealSeconds);
	Bloom = FMath::Max(0.0f, Bloom - LFShowdownTuning::ScrapBloomFade * RealSeconds);
	if (!IsReloading()) return false;
	Elapsed += RealSeconds;
	if (Elapsed < LFShowdownTuning::ReloadSeconds) return false;
	const int32 Taken = FMath::Min(LFShowdownTuning::ScrapChambers - Loaded, Reserve);
	Loaded += Taken;
	Reserve -= Taken;
	Elapsed = -1.0f;
	return true;
}

bool FLFKaGun::Fire(const FLFKaCandidate& Lock)
{
	if (Rounds <= 0 || Lock.Shot == ELFKaShot::None || !Lock.bOpen) return false;
	--Rounds;
	return true;
}

double LFKa::Cone(ELFKaShot Shot)
{
	switch (Shot)
	{
	case ELFKaShot::Trick:  return LFShowdownTuning::TrickCone;
	case ELFKaShot::Disarm: return LFShowdownTuning::DisarmCone;
	case ELFKaShot::Lethal: return LFShowdownTuning::LethalCone;
	default:                return 0.0;
	}
}

FLFKaCandidate LFKa::Choose(TConstArrayView<FLFKaCandidate> Candidates, const FLFKaCandidate& Held)
{
	FLFKaCandidate Best;
	double BestScore = -1.0;
	bool bOnSomeone = false;
	for (const FLFKaCandidate& Each : Candidates) bOnSomeone |= Each.bOpen && Each.bOnHim;
	for (const FLFKaCandidate& Each : Candidates)
	{
		const double Reach = Cone(Each.Shot);
		if (!Each.bOpen || Reach <= 0.0 || Each.Angle > Reach) continue;
		if (bOnSomeone && Each.Shot == ELFKaShot::Trick) continue;
		if (bOnSomeone && Each.Shot == ELFKaShot::Disarm && Each.Angle > LFShowdownTuning::DisarmOnHimCone) continue;
		const double Score = static_cast<double>(Each.Shot) - LFShowdownTuning::LockAnglePenalty * Each.Angle / Reach
			+ (Each.IsSame(Held) ? LFShowdownTuning::LockHold : 0.0);
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = Each;
		}
	}
	return Best;
}

bool FLFFocusBreath::Tick(float RealSeconds, bool bHeld, bool bHold)
{
	if (!bHeld) bMustRelease = false;
	const bool bWant = bHeld && !bMustRelease;
	if (!bIn && bWant && Left >= LFShowdownTuning::FocusLeastToEnter) bIn = true;
	else if (bIn && !bWant && !bHold) bIn = false;

	if (bIn && !bHold)
	{
		Left = FMath::Max(0.0f, Left - RealSeconds);
		if (Left <= 0.0f)
		{
			bIn = false;
			bMustRelease = true;
		}
	}
	else if (!bIn)
	{
		Left = FMath::Min(LFShowdownTuning::FocusSeconds, Left + LFShowdownTuning::FocusRecovery * RealSeconds);
	}
	return bIn;
}

FLFKaRoute::FLFKaRoute(const TArray<FVector>& InPoints, float InSeconds)
	: Points(InPoints)
{
	double Whole = 0.0;
	TArray<double> Reached;
	Reached.Add(0.0);
	for (int32 I = 1; I < Points.Num(); ++I)
	{
		Whole += FMath::Max(FVector::Dist(Points[I - 1], Points[I]), LFShowdownTuning::ShortestHop);
		Reached.Add(Whole);
	}
	for (int32 I = 0; I < Points.Num(); ++I)
	{
		At.Add(Whole > 0.0 ? static_cast<float>(InSeconds * Reached[I] / Whole) : 0.0f);
	}
}

void FLFKaRoute::Advance(float RealSeconds, TFunctionRef<void(int32)> OnPoint)
{
	Clock += RealSeconds;
	while (Next < Points.Num() && Clock >= At[Next])
	{
		// Counted before it is told, so a listener that asks HasArrived gets the truth.
		const int32 Passed = Next++;
		OnPoint(Passed);
	}
}

FVector FLFKaRoute::Position() const
{
	if (Points.Num() == 0) return FVector::ZeroVector;
	if (HasArrived()) return Points[Points.Num() - 1];
	const float Leg = FMath::Max(At[Next] - At[Next - 1], 0.0001f);
	return FMath::Lerp(Points[Next - 1], Points[Next], static_cast<double>(FMath::Clamp((Clock - At[Next - 1]) / Leg, 0.0f, 1.0f)));
}

FVector FLFKaRoute::Direction() const
{
	if (Points.Num() < 2) return FVector::ForwardVector;
	const int32 To = FMath::Min(Next, Points.Num() - 1);
	return (Points[To] - Points[To - 1]).GetSafeNormal();
}

double FLFKaRoute::LegLength() const
{
	if (Points.Num() < 2) return 0.0;
	const int32 To = FMath::Min(Next, Points.Num() - 1);
	return FVector::Dist(Points[To - 1], Points[To]);
}

bool FLFNerve::Shake(float Amount)
{
	if (State != ELFNerve::Steady) return false;
	Shaken += Amount;
	return Shaken >= LFShowdownTuning::NerveMax && Rattle(LFShowdownTuning::RattledSeconds);
}

bool FLFNerve::Rattle(float Seconds)
{
	if (State == ELFNerve::Surrendered) return false;
	const bool bNew = State == ELFNerve::Steady;
	State = ELFNerve::Rattled;
	if (Seconds > RattledLeft) RattledLeft = RattledFor = Seconds;
	Shaken = 0.0f;
	return bNew;
}

bool FLFNerve::Tick(float WorldSeconds)
{
	if (State == ELFNerve::Steady)
	{
		Shaken = FMath::Max(0.0f, Shaken - LFShowdownTuning::NerveRecovery * WorldSeconds);
		return false;
	}
	if (State != ELFNerve::Rattled) return false;
	RattledLeft -= WorldSeconds;
	if (RattledLeft > 0.0f) return false;
	RattledLeft = 0.0f;
	State = ELFNerve::Steady;
	return true;
}

bool FLFNerve::SpeakTrue(bool bSecretKnown)
{
	if (State != ELFNerve::Rattled || !bSecretKnown) return false;
	State = ELFNerve::Surrendered;
	RattledLeft = 0.0f;
	return true;
}
