#pragma once

#include "CoreMinimal.h"
#include "Rules/LFShowdownTuning.h"

/**
 * The rules of the showdown prototype that need no world: the scrap gun and its timed reload,
 * the five Ka rounds, the breath of focus, what the aim locks to, a prepared shot's flight and
 * a man's nerve. Unit tests in Tests/LFShowdownTest.cpp.
 */

enum class ELFTrigger : uint8 { Fired, Cooling, Empty, Reloading };
enum class ELFReloadPress : uint8 { Refused, Started, Quick, Missed, Ignored };

/** The fast gun: six chambers of scrap, a reserve, and a reload with a trick to it. */
struct FLFScrapGun
{
	int32 Loaded = LFShowdownTuning::ScrapChambers;
	int32 Reserve = LFShowdownTuning::ScrapReserve;
	float Bloom = 0.0f;

	/** Still settling from the last shot. */
	bool IsCooling() const { return Cooldown > 0.0f; }
	bool IsReloading() const { return Elapsed >= 0.0f; }
	/** The one try at the trick has been used on this reload, well or badly. */
	bool HasTried() const { return bTried; }
	bool IsQuick() const { return bQuick; }
	/** 0 to 1 along the ordinary reload. */
	float Progress() const { return IsReloading() ? FMath::Clamp(Elapsed / LFShowdownTuning::ReloadSeconds, 0.0f, 1.0f) : 0.0f; }

	ELFTrigger Pull();
	ELFReloadPress PressReload();
	/** Real seconds. Returns true on the tick the rounds go in. */
	bool Tick(float RealSeconds);

private:
	float Cooldown = 0.0f;
	/** Real seconds into the reload, or below zero when there is none. */
	float Elapsed = -1.0f;
	bool bTried = false;
	bool bQuick = false;
};

enum class ELFKaShot : uint8 { None, Lethal, Disarm, Trick };

/** Something the Ka gun could be locked to, as the aim sees it this frame. */
struct FLFKaCandidate
{
	ELFKaShot Shot = ELFKaShot::None;
	/** The caller's own number for it. */
	int32 Id = INDEX_NONE;
	/** Degrees between the aim and the nearest part of it. */
	double Angle = 180.0;
	/** Its clue is known, it has not been used and nothing stands in the way. */
	bool bOpen = false;
	/** A kill only: the aim is on the man himself, not merely near him, with nothing before him. */
	bool bOnHim = false;

	bool IsSame(const FLFKaCandidate& Other) const { return Shot == Other.Shot && Id == Other.Id; }
};

/** Five rounds, and a trigger that only spends one on something locked. */
struct FLFKaGun
{
	int32 Rounds = LFShowdownTuning::KaRounds;

	/** True when a round was spent. With nothing locked, nothing happens. */
	bool Fire(const FLFKaCandidate& Lock);
};

namespace LFKa
{
	double Cone(ELFKaShot Shot);
	/** The best lock: a prepared shot over a disarm over a kill, less the angle.
	 * But a man squarely under the aim is what gets shot: no prepared shot goes past him, and only aiming
	 * right at the gun in his hand spares him. Shot is None when nothing is in reach. */
	FLFKaCandidate Choose(TConstArrayView<FLFKaCandidate> Candidates, const FLFKaCandidate& Held);
}

/** One breath of focus, in real seconds. */
struct FLFFocusBreath
{
	float Left = LFShowdownTuning::FocusSeconds;
	bool bIn = false;

	/** bHeld is the key. bHold stops the breath running down while a round is in the air. Returns whether he is in focus. */
	bool Tick(float RealSeconds, bool bHeld, bool bHold);

private:
	/** The breath ran out: the key must come up before it works again. */
	bool bMustRelease = false;
};

/** The flight of a Ka round over points decided when the trigger was pulled. */
struct FLFKaRoute
{
	FLFKaRoute() = default;
	/** The first point is the muzzle, the last is what the shot is for. */
	FLFKaRoute(const TArray<FVector>& InPoints, float InSeconds);

	/** Moves on by real seconds. OnPoint gets the index of every point passed, in order, none skipped however long the step. */
	void Advance(float RealSeconds, TFunctionRef<void(int32)> OnPoint);
	bool HasArrived() const { return Next >= Points.Num(); }
	FVector Position() const;
	/** The way it is flying. Kept after it arrives. */
	FVector Direction() const;
	/** The length of the stretch it is on, in cm. */
	double LegLength() const;

	TArray<FVector> Points;

private:
	/** When each point is reached. */
	TArray<float> At;
	float Clock = 0.0f;
	int32 Next = 1;
};

enum class ELFNerve : uint8 { Steady, Rattled, Surrendered };

/** How near one man is to breaking. World seconds, so a slowed world gives time to use it. */
struct FLFNerve
{
	ELFNerve State = ELFNerve::Steady;
	float RattledLeft = 0.0f;
	float RattledFor = LFShowdownTuning::RattledSeconds;

	/** Returns true if this is what broke him. */
	bool Shake(float Amount);
	bool Rattle(float Seconds);
	/** Returns true on the tick he pulls himself together. */
	bool Tick(float WorldSeconds);
	/** Works only on a rattled man, and only with something to say. */
	bool SpeakTrue(bool bSecretKnown);

private:
	float Shaken = 0.0f;
};
