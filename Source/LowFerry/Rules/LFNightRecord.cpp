#include "Rules/LFNightRecord.h"

#include "Rules/LFTuning.h"
#include "Rules/LFTypes.h"

/**
 * Helpers for this file only. The build merges .cpp files together, so they live in a
 * namespace named after the file instead of being 'static'.
 */
namespace LFNightRecordPrivate
{
	/** The lowest-numbered Live chamber, or -1 if no round is live. */
	int32 LowestLiveChamber(const FLFNightRecord& Rec)
	{
		for (int32 Index = 0; Index < LFChamberCount; ++Index)
		{
			if (Rec.Chambers[Index] == ELFChamber::Live)
			{
				return Index;
			}
		}
		return -1;
	}

	int32 CountChambers(const FLFNightRecord& Rec, ELFChamber Kind)
	{
		int32 Count = 0;
		for (int32 Index = 0; Index < LFChamberCount; ++Index)
		{
			if (Rec.Chambers[Index] == Kind)
			{
				++Count;
			}
		}
		return Count;
	}

	int32 CountFates(const FLFNightRecord& Rec, ELFManFate Kind)
	{
		int32 Count = 0;
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			if (Rec.Fate[Index] == Kind)
			{
				++Count;
			}
		}
		return Count;
	}

	/** Puts the deck and the gun back to the first moment of a fight. Secrets and counts are not touched. */
	void ResetFightTry(FLFNightRecord& Rec)
	{
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			Rec.Fate[Index] = ELFManFate::Standing;
		}
		for (int32 Index = 0; Index < LFChamberCount; ++Index)
		{
			Rec.Chambers[Index] = (Index < LFStartingRounds) ? ELFChamber::Live : ELFChamber::Empty;
			Rec.CasingMan[Index] = -1;
		}
		Rec.Shots.Reset();
		Rec.bLampOut = false;
		Rec.bWinchTripped = false;
		Rec.HitsTaken = 0;
	}

	/** Every way the call can be decided leaves the same dead line and the same phase. */
	void EndCall(FLFNightRecord& Rec, ELFCallEnding Ending)
	{
		Rec.CallEnding = Ending;
		Rec.Phone = ELFPhoneState::Dead;
		Rec.Phase = ELFPhase::WalkHome;
	}
}

// --- The night ---------------------------------------------------------------

void FLFNightRecord::StartNight(int32 InNight)
{
	*this = FLFNightRecord();
	Night = InNight;
}

bool FLFNightRecord::TakeJob()
{
	if (Phase != ELFPhase::Arrive)
	{
		return false;
	}
	Phase = ELFPhase::AskAround;
	return true;
}

bool FLFNightRecord::LearnSecret(ELFMan Man)
{
	if (Phase != ELFPhase::Arrive && Phase != ELFPhase::AskAround)
	{
		return false;
	}
	const int32 Index = LFIndex(Man);
	if (!LFIsManIndex(Index) || bSecretKnown[Index])
	{
		return false;
	}
	bSecretKnown[Index] = true;
	return true;
}

bool FLFNightRecord::BeginFight()
{
	if (Phase != ELFPhase::AskAround)
	{
		return false;
	}
	Phase = ELFPhase::Fight;
	FightAttempts = 1;
	return true;
}

// --- The fight ---------------------------------------------------------------

bool FLFNightRecord::RestartFight()
{
	if (Phase != ELFPhase::Fight)
	{
		return false;
	}
	LFNightRecordPrivate::ResetFightTry(*this);
	++FightAttempts;
	return true;
}

int32 FLFNightRecord::FireRound()
{
	if (Phase != ELFPhase::Fight)
	{
		return -1;
	}
	const int32 Chamber = LFNightRecordPrivate::LowestLiveChamber(*this);
	if (Chamber >= 0)
	{
		Chambers[Chamber] = ELFChamber::Spent;
	}
	return Chamber;
}

void FLFNightRecord::RecordShot(const FLFShotRecord& Shot)
{
	if (Phase != ELFPhase::Fight)
	{
		return;
	}

	Shots.Add(Shot);

	if (Shot.bPutOutLamp)
	{
		bLampOut = true;
	}
	if (Shot.bTrippedWinch)
	{
		bWinchTripped = true;
	}

	// A round only changes a man who is still in the fight. Anyone else is left as he is.
	if (!LFIsManIndex(Shot.Man) || Fate[Shot.Man] != ELFManFate::Standing)
	{
		return;
	}

	if (Shot.End == ELFShotEnd::Killed)
	{
		Fate[Shot.Man] = ELFManFate::Dead;

		// Only a casing can carry a name: the chamber must be one that has been fired.
		const bool bHasCasing = Shot.Chamber >= 0 && Shot.Chamber < LFChamberCount && Chambers[Shot.Chamber] == ELFChamber::Spent;
		if (bHasCasing)
		{
			CasingMan[Shot.Chamber] = Shot.Man;
		}
	}
	else if (Shot.End == ELFShotEnd::Disarmed)
	{
		Fate[Shot.Man] = ELFManFate::Disarmed;
	}
}

bool FLFNightRecord::BackDown(ELFMan Man)
{
	if (Phase != ELFPhase::Fight)
	{
		return false;
	}
	const int32 Index = LFIndex(Man);
	if (!LFIsManIndex(Index) || Fate[Index] != ELFManFate::Standing)
	{
		return false;
	}
	Fate[Index] = ELFManFate::BackedDown;
	return true;
}

int32 FLFNightRecord::TakeHit()
{
	// Nobody is shooting outside the fight: the count stays as it is.
	if (Phase != ELFPhase::Fight)
	{
		return HitsTaken;
	}
	++HitsTaken;
	return HitsTaken;
}

void FLFNightRecord::NoteHeldBreath(bool bHadKillLine)
{
	if (Phase != ELFPhase::Fight)
	{
		return;
	}
	++BreathsHeld;
	if (bHadKillLine)
	{
		++BreathsHeldWithKillLine;
	}
}

bool FLFNightRecord::EndFightIfOver()
{
	if (Phase != ELFPhase::Fight || !FightOver())
	{
		return false;
	}
	Phase = ELFPhase::Aftermath;
	Phone = ELFPhoneState::Ringing;
	return true;
}

// --- The call ----------------------------------------------------------------

bool FLFNightRecord::PickUpPhone()
{
	if (Phase != ELFPhase::Aftermath || Phone != ELFPhoneState::Ringing)
	{
		return false;
	}
	Phone = ELFPhoneState::InCall;
	Phase = ELFPhase::Call;
	return true;
}

bool FLFNightRecord::PutDownPhone()
{
	if (Phone != ELFPhoneState::InCall)
	{
		return false;
	}
	Phone = ELFPhoneState::Ringing;
	Phase = ELFPhase::Aftermath;
	return true;
}

TArray<ELFReturned> FLFNightRecord::TradeOptions() const
{
	TArray<ELFReturned> Options;
	if (!CanTrade())
	{
		return Options;
	}
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		if (Fate[Index] == ELFManFate::Dead)
		{
			Options.Add(LFReturnedFor(LFManAt(Index)));
		}
	}
	Options.Add(ELFReturned::OtherLine);
	return Options;
}

bool FLFNightRecord::Trade(ELFReturned Who)
{
	// Nothing is sold before she has named the price.
	if (Phone != ELFPhoneState::InCall || !bOfferMade || !TradeOptions().Contains(Who))
	{
		return false;
	}

	// TradeOptions is empty without a live round, so there is one to spend.
	const int32 Chamber = LFNightRecordPrivate::LowestLiveChamber(*this);
	if (Chamber < 0)
	{
		return false;
	}

	// The cartridge goes in the slot: no round and no casing.
	Chambers[Chamber] = ELFChamber::Empty;
	CasingMan[Chamber] = -1;

	Returned = Who;

	// A returned man's casing stays in the gun, spent, and loses its name.
	if (LFReturnedIsMan(Who))
	{
		const int32 ManIndex = LFIndex(LFReturnedMan(Who));
		for (int32 Index = 0; Index < LFChamberCount; ++Index)
		{
			if (CasingMan[Index] == ManIndex)
			{
				CasingMan[Index] = -1;
			}
		}
	}

	LFNightRecordPrivate::EndCall(*this, ELFCallEnding::Traded);
	return true;
}

bool FLFNightRecord::KeepRounds()
{
	// There is nothing to turn down until the offer has been made.
	if (Phone != ELFPhoneState::InCall || !bOfferMade)
	{
		return false;
	}
	LFNightRecordPrivate::EndCall(*this, ELFCallEnding::KeptRounds);
	return true;
}

bool FLFNightRecord::EndCallNoRounds()
{
	// "There was nothing to trade" is only filed when it is true.
	if (Phone != ELFPhoneState::InCall || LiveRounds() > 0)
	{
		return false;
	}
	LFNightRecordPrivate::EndCall(*this, ELFCallEnding::NoRounds);
	return true;
}

// --- What is true ------------------------------------------------------------

int32 FLFNightRecord::LiveRounds() const
{
	return LFNightRecordPrivate::CountChambers(*this, ELFChamber::Live);
}

int32 FLFNightRecord::RoundsFired() const
{
	// The gun is the truth: every fired round leaves a casing, and a casing never leaves the gun.
	return LFNightRecordPrivate::CountChambers(*this, ELFChamber::Spent);
}

bool FLFNightRecord::FightOver() const
{
	// Before the fight every man is Standing, so this is false until the deck is cleared.
	return MenStanding() == 0;
}

bool FLFNightRecord::IsDead(ELFMan Man) const
{
	const int32 Index = LFIndex(Man);
	return LFIsManIndex(Index) && Fate[Index] == ELFManFate::Dead;
}

bool FLFNightRecord::IsReturned(ELFMan Man) const
{
	return IsDead(Man) && Returned == LFReturnedFor(Man);
}

bool FLFNightRecord::IsForgotten(ELFMan Man) const
{
	return IsDead(Man) && !IsReturned(Man);
}

bool FLFNightRecord::IsHere(ELFMan Man) const
{
	const int32 Index = LFIndex(Man);
	if (!LFIsManIndex(Index) || !FightOver())
	{
		return false;
	}
	return Fate[Index] == ELFManFate::BackedDown || Fate[Index] == ELFManFate::Disarmed || IsReturned(Man);
}

int32 FLFNightRecord::MenDead() const
{
	return LFNightRecordPrivate::CountFates(*this, ELFManFate::Dead);
}

int32 FLFNightRecord::MenForgotten() const
{
	int32 Count = 0;
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		if (IsForgotten(LFManAt(Index)))
		{
			++Count;
		}
	}
	return Count;
}

int32 FLFNightRecord::MenStanding() const
{
	return LFNightRecordPrivate::CountFates(*this, ELFManFate::Standing);
}

bool FLFNightRecord::OtherLineTaken() const
{
	return Returned == ELFReturned::OtherLine;
}

int32 FLFNightRecord::Population() const
{
	return LFTuning::StartingPopulation - MenForgotten() + (OtherLineTaken() ? 1 : 0);
}

bool FLFNightRecord::CanTrade() const
{
	return FightOver() && LiveRounds() > 0 && Returned == ELFReturned::Nobody;
}

bool FLFNightRecord::DoorsOpen() const
{
	return FightOver();
}
