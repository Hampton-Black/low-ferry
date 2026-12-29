#pragma once

#include "CoreMinimal.h"
#include "Rules/LFFightSim.h"
#include "Rules/LFShowdownRules.h"
#include "World/LFFigure.h"

class AActor;
struct FRandomStream;

enum class ELFGunmanPhase : uint8
{
	/** Before the draw: out in the open, facing the player. */
	Standoff,
	Running,
	Hiding,
	/** Out of cover with the gun up. */
	Aiming,
	Rattled,
	/** Gave up. Walking to the gangway. */
	Leaving,
	/** Dead on the deck. Scrap leaves a body. */
	Down,
	/** Walked off, or erased. */
	Gone
};

/**
 * One man of the real-time showdown. He runs between the deck's own covers, steps out, aims
 * and fires, all on the world's clock. The look is the family rig the old fight uses, fed
 * through the same FLFManSim it already understands.
 */
struct FLFGunman
{
	int32 Index = 0;
	FLFFigure Figure;
	/** What the rig is shown. */
	FLFManSim Body;
	FLFNerve Nerve;
	ELFGunmanPhase Phase = ELFGunmanPhase::Standoff;
	int32 Health = LFShowdownTuning::ManHealth;
	/** A Ka round is on its way to him. He does nothing until it lands. */
	bool bMarked = false;

	void Build(AActor* Owner, int32 InIndex);
	void Reset(const FVector& Feet);
	/** The draw: everyone for himself. */
	void Scatter(FRandomStream& Random);
	/** Returns true on the frame he pulls the trigger. */
	bool Tick(float WorldSeconds, const FVector& PlayerChest, bool bMayStepOut, bool bMayPush, FRandomStream& Random);

	bool IsInFight() const { return Phase != ELFGunmanPhase::Leaving && Phase != ELFGunmanPhase::Down && Phase != ELFGunmanPhase::Gone; }
	bool IsOut() const { return Phase == ELFGunmanPhase::Aiming; }
	FVector Chest() const { return Body.Chest(); }
	FVector Head() const;
	/** The gun he is holding, where the player sees it. */
	FVector GunAt() const;
	/** Where it will be once he is on his feet: the end of a prepared shot. */
	FVector GunStanding() const;
	/** His body for a round to meet. */
	FLFShape Shape() const;

	/** A scrap round landed. Returns true if it killed him. */
	bool TakeScrap(bool bHead);
	void Rattle(float Seconds);
	/** Drops the gun and goes: disarmed, or talked down. */
	void GiveUp();
	/** Ka took him. Nothing is left on the deck. */
	void Erase();
	/** Straightens up out of cover as a prepared shot comes for his gun. */
	void Mark();

private:
	void GoTo(TArray<FVector> Way, ELFGunmanPhase Then);
	void Hide(FRandomStream& Random);
	void PushOn(FRandomStream& Random);
	const FLFCoverSpot& Spot(int32 Cover) const;
	/** The gaps between crates on the way from one cover to the next. */
	FVector Gap(int32 FromCover) const;
	void Show(float WorldSeconds, const FVector& PlayerChest);

	TArray<FVector> Path;
	ELFGunmanPhase After = ELFGunmanPhase::Hiding;
	int32 Cover = 0;
	int32 ShotsLeft = 0;
	float Timer = 0.0f;
	float AimedFor = 0.0f;
	float SinceShot = 10.0f;
	double Yaw = 0.0;
};
