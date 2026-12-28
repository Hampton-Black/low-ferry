#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "Rules/LFDeckLayout.h"
#include "Rules/LFCombatSettings.h"
#include "Rules/LFAimAssist.h"
#include "Rules/LFNightRecord.h"
#include "Rules/LFShotScene.h"
#include "Rules/LFShotSolver.h"
#include "Rules/LFTypes.h"

/** What a man is doing. */
enum class ELFManState : uint8
{
	/** Crouched behind his cover. A straight line cannot reach him. */
	Hiding,
	/** Still behind cover, showing what he is about to do. See ELFManIntent. */
	Telegraphing,
	/** "aiming": leaned out of cover with his gun up. Open to a straight line. His gun hand can no longer be hit. */
	LeanedOut,
	/** Running to his next cover. Open to a straight line. */
	Running,
	/** Lost his nerve: he runs back one cover if he can, then crouches there. Does not shoot. */
	Rattled,
	/** Walking off the deck with no gun: he backed down or was disarmed. Cannot be shot or called. */
	Leaving,
	/** Off the deck. */
	Gone,
	/** Killed. */
	Down
};

/** What a telegraphing man is about to do. */
enum class ELFManIntent : uint8
{
	None,
	/** "drawing": he will lean out and shoot. His gun hand can be hit while he draws, and only then. */
	Shoot,
	/** "eyeing the rail": he will run to his next cover. */
	Run
};

/** One man, as the rules see him. */
struct FLFManSim
{
	ELFMan Who = ELFMan::Teague;
	ELFManState State = ELFManState::Hiding;
	ELFManIntent Intent = ELFManIntent::None;
	/** Game seconds left in the current state. Unused for Gone and Down. */
	float TimeLeft = 0.0f;
	/** Game seconds left of being rattled. Only meaningful in the Rattled state. */
	float RattledLeft = 0.0f;
	/** Which cover of his lane he is at, or running toward. */
	int32 Cover = 0;
	/** Shots taken (or, for Wick, aimed) from the current cover. */
	int32 ShotsFromCover = 0;
	/** True once this lean-out has had its shot. */
	bool bFiredThisLean = false;
	/** Where his feet are now. */
	FVector Feet = FVector::ZeroVector;
	/** While Running, Rattled-and-retreating or Leaving: where he is headed. */
	FVector MoveTo = FVector::ZeroVector;
	bool bMoving = false;
	bool bArmed = true;

	bool IsCrouched() const { return State == ELFManState::Hiding || State == ELFManState::Telegraphing || (State == ELFManState::Rattled && !bMoving); }
	/** Still part of the fight: can be shot, called and bent to. */
	bool IsInFight() const { return State != ELFManState::Leaving && State != ELFManState::Gone && State != ELFManState::Down; }
	FVector Chest() const { return Feet + FVector(0.0, 0.0, IsCrouched() ? LFDeck::ChestCrouched : LFDeck::ChestStanding); }
};

/** Why the player stopped being still. */
enum class ELFStillEnd : uint8
{
	Fired,
	Called,
	LetGo,
	Moved,
	OutOfBreath,
	/** The fight ended or restarted underneath them. */
	FightChanged
};

/** The player's side of the fight. */
struct FLFPlayerFightState
{
	bool bStill = false;
	/** Real seconds of breath left. Full when not still. */
	float BreathLeft = 0.0f;
	/** Real seconds before the player can go still again. 0 when ready. */
	float RecoveryLeft = 0.0f;
	float RecoveryDuration = LFTuning::BreathRecoverySeconds;
	/** True if, at any point in the current breath, there was a live round and the straight or bent line would have killed a man. */
	bool bBreathHadKillLine = false;
};

/** What the game feeds the fight every frame. */
struct FLFFightInput
{
	/** The camera's position and unit look direction. */
	FVector AimOrigin = FVector::ZeroVector;
	FVector AimDirection = FVector::ForwardVector;
	/** Where rounds leave the gun. */
	FVector Muzzle = FVector::ZeroVector;
	/** Where the men aim: the player's chest. */
	FVector Chest = FVector::ZeroVector;
	/** The still key is down. */
	bool bStillHeld = false;
	/** The bend key is down. */
	bool bBendHeld = false;
	/** The player is trying to move. */
	bool bMoving = false;
	/** The fire key went down this frame. */
	bool bFirePressed = false;
	/** The call-out key went down this frame. */
	bool bCallPressed = false;
};

/** Facts observed in a single breath. A manual release can merit a question, never an inference of intent. */
struct FLFBreathTrace
{
	bool bBendAvailable = false;
	bool bBendSelected = false;
	bool bLostSelection = false;
	bool bAssisted = false;
	bool bHadAssistance = false;
	bool bLive = false;
	ELFProp Surface = ELFProp::None;
	ELFShotEnd End = ELFShotEnd::Nothing;
	int32 Man = -1;
};

enum class ELFRefusal : uint8
{
	NotStill, Recovering, NoMan, Unknown, ListenerChanged, ShotChanged
};

enum class ELFFightEventType : uint8
{
	/** The player went still. */
	WentStill,
	/**
	 * The player stopped being still. StillEnd says why.
	 * bFlag is the kill line: true if at some point in that breath a live round could have killed a man.
	 */
	LeftStill,
	/** A round was fired. Plan is the line it flew. Shot is what was filed in the record. */
	Fired,
	/** The fire key was pressed while still, but there is no live round or no valid line. */
	DryFire,
	/** A press was declined before any round or breath was spent. */
	InputDeclined,
	/** The player called a secret. Man is who heard it. bFlag is true if he backed down. */
	Called,
	/** Man lost his nerve. */
	ManRattled,
	/** Man's nerve came back. */
	ManSteadied,
	ManBackedDown,
	ManDisarmed,
	ManKilled,
	/** Man reached the gangway and is off the deck. */
	ManGone,
	LampOut,
	WinchTripped,
	/**
	 * Man shot at the player. From/To is the line to draw: To is the player's chest, or, if
	 * something solid or metal stopped the shot, the point where it stopped.
	 * bFlag is true if it hit the player.
	 */
	ManFired,
	/** Wick leaned out, aimed and did not fire. */
	ManHeldFire,
	/** The player was hit. Count is hits taken so far. */
	PlayerHit,
	/**
	 * The fight is about to start over. Count is the reason: 0 = the third hit, 1 = empty and stuck
	 * (no live round and nobody both rattled and known to call). bFlag is true for empty and stuck.
	 */
	RestartPending,
	/** The fight started over. Count is the new attempt number (2 on the first restart). */
	Restarted,
	/** Nobody is left standing. The fight is over. ManGone can still follow, for men walking off. */
	Won
};

/**
 * One thing that happened. Which fields mean something depends on Type; each type's comment says.
 * The ones the game reads most:
 * - why the fight is starting over: RestartPending, Count (0 = third hit, 1 = empty and stuck);
 * - whether a breath that ended had a kill line: LeftStill, bFlag;
 * - whether a call landed: Called, bFlag.
 */
struct FLFFightEvent
{
	ELFFightEventType Type = ELFFightEventType::WentStill;
	/** The man the event is about, or -1. */
	int32 Man = -1;
	/** LeftStill: the breath had a kill line. Called: he backed down. ManFired: it hit. RestartPending: empty and stuck. */
	bool bFlag = false;
	/** PlayerHit: hits taken so far. RestartPending: the reason. Restarted: the new attempt number. */
	int32 Count = 0;
	ELFStillEnd StillEnd = ELFStillEnd::LetGo;
	FVector From = FVector::ZeroVector;
	FVector To = FVector::ZeroVector;
	FLFShotPlan Plan;
	FLFShotRecord Shot;
	FLFBreathTrace Trace;
	ELFRefusal Reason = ELFRefusal::NotStill;
	/** Number of known opponents who will listen when a breath begins. */
	int32 Listeners = 0;
};

/**
 * The whole gunfight as plain rules: the four men, the player's breath, every shot and call,
 * and when the fight is won or starts over. It never touches the game world, so a unit test
 * can play a complete fight, and a scripted play-through sees the same fight every time.
 *
 * The game calls Tick once a frame with real seconds and the player's input, draws what the
 * getters report, and plays back the events.
 *
 * Time: while the player is still the men's clocks run at Settings().Scale().
 * The breath, the recovery and the restart beat always run in real seconds.
 *
 * See docs/specs/2026-12-27-low-ferry-demo.md, "The gunfight" and "Settled after the design check".
 */
class FLFFightSim
{
public:
	/**
	 * Starts the fight. Record must be in the Fight phase and must outlive the sim.
	 * Classic opens with everyone hiding. The trial shows Teague drawing at his first cover.
	 * All rolls come from one FRandomStream seeded with Seed.
	 */
	void Begin(FLFNightRecord& InRecord, int32 InSeed, FLFCombatSettings InSettings = {});
	const FLFCombatSettings& Settings() const { return Combat; }
	void SetAccessibility(bool bToggle, bool bExtended);
	bool IsAssisted() const { return bAssisted; }
	bool LostSelection() const { return bSelectionLost; }
	const FLFShotPlan& BendHint() const { return Curve; }

	/**
	 * Advances the fight by RealDeltaSeconds of real time.
	 *
	 * To hold the fight (a fade, a card over the screen) without stopping the calls, pass 0 seconds:
	 * no man's clock, breath, wait or restart beat moves and nobody takes a step. The keys in Input
	 * still act on a zero tick, so send it with no key down.
	 *
	 * Once the fight is won the keys do nothing and the record is not touched again. The only
	 * thing that still moves is a man already walking off (Leaving): he keeps walking at full speed
	 * and ManGone is said when he is off the deck. See IsAnyoneLeaving().
	 */
	void Tick(float RealDeltaSeconds, const FLFFightInput& Input);

	/** True once the fight is won. The record is then in the Aftermath phase. */
	bool IsWon() const { return bWon; }
	/** True while any man is still walking off the deck. After a win, the deck is clear once this is false. */
	bool IsAnyoneLeaving() const;
	/** True during the short beat before the fight starts over. Input is ignored. */
	bool IsRestartPending() const { return RestartLeft > 0.0f; }

	/** 1 normally, Settings().Scale() while the player is still. */
	float TimeScale() const;

	const FLFPlayerFightState& Player() const { return PlayerState; }
	const FLFManSim& Man(ELFMan Who) const { return Men[LFIndex(Who)]; }
	const FLFManSim& Man(int32 Index) const { return Men[Index]; }

	/**
	 * The line the round would fly right now. Only meaningful while the player is still.
	 * Straight unless the bend key is held and CanBend() is true, in which case it is the bent line.
	 * Holding bend with no known man in the aim gives the straight line.
	 */
	const FLFShotPlan& Preview() const { return PreviewPlan; }

	/** The man in the fight nearest the aim, within Settings().Cone(), or -1. Cover does not matter. */
	int32 AimedMan() const { return AimedManIndex; }
	/** Still, a man is aimed at and his secret is known. (Calling a man who is not rattled is allowed and does nothing.) */
	bool CanCall() const;
	/** Still, a man is aimed at, his secret is known and a curve to him is clear. */
	bool CanBend() const;

	/**
	 * The word shown over a man's head while the player is still: "waiting", "drawing" (behind cover,
	 * about to lean out: exactly while his gun hand can be hit), "aiming" (leaned out, gun up),
	 * "eyeing the rail", "rattled", or "" if he is out of the fight.
	 */
	const TCHAR* ManWord(int32 Index) const;

	/** Everything a round can meet right now: LFDeck::StaticShapes() followed by each man's shapes. */
	const FLFShotScene& Scene() const { return CurrentScene; }

	/** Returns the events since the last call, oldest first, and forgets them. */
	TArray<FLFFightEvent> DrainEvents();

	/** How many times this fight has started (1 on the first try). */
	int32 Attempt() const;

private:
	FLFNightRecord* Record = nullptr;
	FRandomStream Random;
	int32 Seed = 0;
	FLFManSim Men[LFManCount];
	FLFPlayerFightState PlayerState;
	FLFShotScene CurrentScene;
	FLFShotPlan PreviewPlan;
	FLFCombatSettings Combat;
	FLFAimAssist Assist;
	FLFShotPlan Curve;
	FLFBreathTrace Trace;
	bool bAssisted = false;
	bool bSelectionLost = false;
	FVector LostDirection = FVector::ZeroVector;
	bool bStillKeyDown = false;
	bool bToggleOn = false;
	int32 CallsSinceWarning = 0;
	int32 AimedManIndex = -1;
	bool bWon = false;
	float RestartLeft = 0.0f;
	int32 RestartReason = 0;
	TArray<FLFFightEvent> Events;

	// The implementer may add private members and helpers below this line.
	void ResetMen();
	void RebuildScene();
	void ResetAim();
	void Decline(ELFRefusal Why);
	void UpdateAim(const FLFFightInput& Input);
	void Steady(FLFManSim& Him);
	void TickPlayer(float RealDeltaSeconds, const FLFFightInput& Input);
	void TickMan(FLFManSim& Man, float GameDeltaSeconds, const FLFFightInput& Input);
	void Fire(const FLFFightInput& Input);
	void Call(const FLFFightInput& Input);
	void RattleAll();
	void Rattle(FLFManSim& Man);
	void EndStill(ELFStillEnd Why);
	void CheckEnd();
	FLFFightEvent& Emit(ELFFightEventType Type, int32 Man = -1);
};
