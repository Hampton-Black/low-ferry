#include "Fight/LFGunman.h"

#include "Math/RandomStream.h"
#include "Rules/LFDeckLayout.h"
#include "Rules/LFTuning.h"

void FLFGunman::Build(AActor* Owner, int32 InIndex)
{
	Index = InIndex;
	Figure = LFFigureKit::Build(Owner, LFFigureKit::LookFor(LFManAt(Index)), false);
}

void FLFGunman::Reset(const FVector& Feet)
{
	Body = FLFManSim();
	Body.Who = LFManAt(Index);
	Body.State = ELFManState::Running;
	Body.Feet = Body.MoveTo = Feet;
	Nerve = FLFNerve();
	Phase = ELFGunmanPhase::Standoff;
	Health = LFShowdownTuning::ManHealth;
	bMarked = false;
	Path.Reset();
	Cover = ShotsLeft = 0;
	Timer = AimedFor = 0.0f;
	SinceShot = 10.0f;
	Yaw = 0.0;
}

const FLFCoverSpot& FLFGunman::Spot(int32 InCover) const
{
	return LFDeck::Lane(LFManAt(Index)).Covers[InCover];
}

FVector FLFGunman::Gap(int32 FromCover) const
{
	const FLFCoverSpot& From = Spot(FromCover);
	const double Side = From.Feet.Y < 0.0 ? -1.0 : 1.0;
	const bool bInner = FMath::Abs(From.Feet.Y) < 500.0;
	const double Across = FromCover == 0 ? (bInner ? 205.0 : 455.0) : (bInner ? 205.0 : 705.0);
	return FVector(From.LeanFeet.X + 270.0, Across * Side, From.Feet.Z);
}

void FLFGunman::Scatter(FRandomStream& Random)
{
	Cover = 0;
	TArray<FVector> Way;
	Way.Add(Spot(0).LeanFeet);
	Way.Add(Spot(0).Feet);
	GoTo(MoveTemp(Way), ELFGunmanPhase::Hiding);
	Timer = Random.FRandRange(LFShowdownTuning::HideLeast, LFShowdownTuning::HideMost);
}

void FLFGunman::GoTo(TArray<FVector> Way, ELFGunmanPhase Then)
{
	Path = MoveTemp(Way);
	After = Then;
	Phase = ELFGunmanPhase::Running;
}

void FLFGunman::Hide(FRandomStream& Random)
{
	Timer = Random.FRandRange(LFShowdownTuning::HideLeast, LFShowdownTuning::HideMost);
	TArray<FVector> Way;
	Way.Add(Spot(Cover).Feet);
	GoTo(MoveTemp(Way), ELFGunmanPhase::Hiding);
}

void FLFGunman::PushOn(FRandomStream& Random)
{
	TArray<FVector> Way;
	Way.Add(Spot(Cover).LeanFeet);
	Way.Add(Gap(Cover));
	++Cover;
	Way.Add(Spot(Cover).LeanFeet);
	Way.Add(Spot(Cover).Feet);
	Timer = Random.FRandRange(LFShowdownTuning::HideLeast, LFShowdownTuning::HideMost);
	GoTo(MoveTemp(Way), ELFGunmanPhase::Hiding);
}

bool FLFGunman::Tick(float WorldSeconds, const FVector& PlayerChest, bool bMayStepOut, bool bMayPush, FRandomStream& Random)
{
	bool bFired = false;
	SinceShot += WorldSeconds;
	Body.bMoving = false;

	const bool bSteadied = Nerve.Tick(WorldSeconds);
	Body.RattledLeft = Nerve.RattledLeft;

	if (!bMarked)
	{
		// Anyone with somewhere to be goes there first.
		if ((Phase == ELFGunmanPhase::Running || Phase == ELFGunmanPhase::Leaving) && Path.Num() > 0)
		{
			double Step = LFTuning::ManRunSpeed * WorldSeconds;
			while (Path.Num() > 0 && Step > 0.0)
			{
				const FVector To = Path[0] - Body.Feet;
				const double Left = To.Size();
				if (Left <= Step)
				{
					Body.Feet = Path[0];
					Step -= Left;
					Path.RemoveAt(0);
				}
				else
				{
					Body.Feet += To / Left * Step;
					Step = 0.0;
				}
			}
			Body.bMoving = Path.Num() > 0;
			if (Body.bMoving) Body.MoveTo = Path[0];
			else if (Phase == ELFGunmanPhase::Leaving) Phase = ELFGunmanPhase::Gone;
			else
			{
				Phase = After;
				if (Phase == ELFGunmanPhase::Aiming)
				{
					Timer = LFShowdownTuning::AimSeconds;
					AimedFor = 0.0f;
				}
			}
		}
		else if (Phase == ELFGunmanPhase::Hiding)
		{
			Timer -= WorldSeconds;
			if (Timer <= 0.0f)
			{
				if (bMayPush && Cover < LFTuning::CoversPerLane - 1 && Random.FRand() < LFShowdownTuning::AdvanceChance)
				{
					PushOn(Random);
				}
				else if (bMayStepOut)
				{
					ShotsLeft = Random.RandRange(1, LFShowdownTuning::MostShots);
					TArray<FVector> Way;
					Way.Add(Spot(Cover).LeanFeet);
					GoTo(MoveTemp(Way), ELFGunmanPhase::Aiming);
				}
				else Timer = 0.3f;
			}
		}
		else if (Phase == ELFGunmanPhase::Aiming)
		{
			AimedFor += WorldSeconds;
			Timer -= WorldSeconds;
			if (Timer <= 0.0f)
			{
				if (ShotsLeft > 0)
				{
					--ShotsLeft;
					SinceShot = 0.0f;
					bFired = true;
					Timer = LFShowdownTuning::ShotGap;
				}
				else Hide(Random);
			}
		}
		else if (Phase == ELFGunmanPhase::Rattled && bSteadied)
		{
			Hide(Random);
		}
	}

	Show(WorldSeconds, PlayerChest);
	return bFired;
}

void FLFGunman::Show(float WorldSeconds, const FVector& PlayerChest)
{
	switch (Phase)
	{
	case ELFGunmanPhase::Hiding:  Body.State = ELFManState::Hiding; break;
	case ELFGunmanPhase::Aiming:  Body.State = ELFManState::LeanedOut; break;
	// The rig cowers on this state while he is not moving.
	case ELFGunmanPhase::Rattled: Body.State = ELFManState::Rattled; break;
	case ELFGunmanPhase::Leaving: Body.State = ELFManState::Leaving; break;
	case ELFGunmanPhase::Down:    Body.State = ELFManState::Down; break;
	case ELFGunmanPhase::Gone:    Body.State = ELFManState::Gone; break;
	default:                      Body.State = ELFManState::Running; break;
	}
	if (bMarked && IsInFight()) Body.State = ELFManState::Running;

	// The rig works out his kick from the old fight's lean-out clock.
	Body.bFiredThisLean = SinceShot < LFTuning::RecoilSeconds;
	Body.TimeLeft = Body.bFiredThisLean
		? LFTuning::LeanSeconds - LFTuning::LeanFireAt - SinceShot
		: LFTuning::LeanSeconds - FMath::Min(AimedFor, LFTuning::LeanFireAt);

	if (Phase == ELFGunmanPhase::Gone)
	{
		Figure.SetVisible(false);
		return;
	}
	Figure.SetVisible(true);

	FVector Feet = Body.Feet;
	if (Figure.Performance && Figure.Performance->FollowDisarm(WorldSeconds, Body, Feet)) return;

	const FVector Look = Body.bMoving ? Body.MoveTo - Body.Feet : PlayerChest - Body.Feet;
	if (Phase != ELFGunmanPhase::Down && Look.SizeSquared2D() > 1.0) Yaw = Look.Rotation().Yaw;
	Figure.SetPose(Phase == ELFGunmanPhase::Down ? ELFFigurePose::Down
		: Body.IsCrouched() ? ELFFigurePose::Crouched : ELFFigurePose::Standing);
	Figure.SetFeet(Feet, Yaw);
	Figure.SetGunShown(Body.bArmed);
	if (Figure.Performance) Figure.Performance->OnDeck(WorldSeconds, Body, PlayerChest, false);
}

FVector FLFGunman::Head() const
{
	const double Tall = Body.IsCrouched() ? LFDeck::BodyCrouched.Z : LFDeck::BodyStanding.Z;
	return Body.Feet + FVector(0.0, 0.0, Tall - LFShowdownTuning::HeadHeight * 0.5);
}

FVector FLFGunman::GunAt() const
{
	const FVector Hip = Chest() + FRotator(0.0, Yaw, 0.0).RotateVector(FVector(26.0, 22.0, Body.IsCrouched() ? -12.0 : 4.0));
	return Figure.Performance ? Figure.Performance->ShotOrigin(Hip) : Hip;
}

FVector FLFGunman::GunStanding() const
{
	return Body.Feet + FRotator(0.0, Yaw, 0.0).RotateVector(FVector(26.0, 22.0, 116.0));
}

FLFShape FLFGunman::Shape() const
{
	const FVector& Size = Body.IsCrouched() ? LFDeck::BodyCrouched : LFDeck::BodyStanding;
	FLFShape Out = FLFShape::Box(Body.Feet + FVector(0.0, 0.0, Size.Z * 0.5), Size, ELFSurface::Man, ELFProp::None);
	Out.Man = Index;
	Out.bEnabled = IsInFight() && !bMarked;
	return Out;
}

bool FLFGunman::TakeScrap(bool bHead)
{
	Health = bHead ? 0 : Health - 1;
	if (Health <= 0)
	{
		Phase = ELFGunmanPhase::Down;
		Path.Reset();
		return true;
	}
	// It spoils his aim, and he gets behind something.
	if (Phase == ELFGunmanPhase::Aiming)
	{
		ShotsLeft = 0;
		Timer = FMath::Min(Timer, 0.15f);
	}
	return false;
}

void FLFGunman::Rattle(float Seconds)
{
	if (!IsInFight()) return;
	Nerve.Rattle(Seconds);
	Phase = ELFGunmanPhase::Rattled;
	Path.Reset();
}

void FLFGunman::GiveUp()
{
	if (!IsInFight()) return;
	Nerve.State = ELFNerve::Surrendered;
	if (Figure.Performance) Figure.Performance->Disarm(0.0f);
	Body.bArmed = false;
	bMarked = false;
	Phase = ELFGunmanPhase::Leaving;

	// Round the crate he was behind, then down the middle to the gangway.
	Path.Reset();
	const double Side = Body.Feet.Y < 0.0 ? -1.0 : 1.0;
	Path.Add(Spot(Cover).LeanFeet);
	if (Cover == LFTuning::CoversPerLane - 1) Path.Add(FVector(Body.Feet.X - 60.0, 200.0 * Side, Body.Feet.Z));
	Path.Add(FVector(3800.0, 180.0 * Side, Body.Feet.Z));
	Path.Add(FVector(3400.0, 90.0 * Side, Body.Feet.Z));
	Path.Add(LFDeck::GangwayTop());
}

void FLFGunman::Erase()
{
	bMarked = false;
	Path.Reset();
	Phase = ELFGunmanPhase::Gone;
	Figure.SetVisible(false);
}

void FLFGunman::Mark()
{
	bMarked = true;
	Path.Reset();
}
