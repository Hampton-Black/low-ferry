#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Rules/LFFightSim.h"
#include "World/LFFigure.h"
#include "LFFightDirector.generated.h"

struct FLFNightRecord;
class UPointLightComponent;

/** A round seen in the air: a line that fades out. */
struct FLFFightTracer
{
	struct FContact
	{
		ELFProp Prop;
		float Seconds;
	};
	TArray<FContact, TInlineAllocator<4>> Contacts;
	int32 NextContact = 0;
	/** Called once with the committed plan after its points have been aligned with the gun. */
	void MarkContacts(const FLFFightEvent& Fired);
	bool Awaiting(ELFProp Prop) const;
	/** The bright tip, sparks, deck and sound all use this same clock. */
	double TimeAt(double Distance) const;
	double DistanceAt(double Age) const;
	TArray<FVector> Points;
	FLinearColor Color = FLinearColor::White;
	float Thickness = 3.0f;
	/** How long the whole fade takes, and how much of it is left. Counted on the men's clock, so it crawls when the world does. */
	float Seconds = 0.25f;
	float SecondsLeft = 0.25f;
	/** Positive only for a moving player tracer. Distances run along the committed path. */
	float Travel = 0.0f;
	double Length = 0.0;
	double LampDistance = -1.0;
	double BellDistance = -1.0;
	int32 Bounces = 0;
	ELFShotEnd End = ELFShotEnd::Nothing;
	bool bHit = false;
};

/** A line for the top of the screen, waiting its turn so the one before it can be read. */
struct FLFFightBanner
{
	FString Text;
	/** How long it stays up if nothing follows it. */
	float Seconds = 6.0f;
	/** Real seconds it is given before the next line may take its place. */
	float Hold = 1.5f;
	/** The man this line names, or -1. A line that names a man must not outlive him. */
	int32 Man = -1;
	/** Keep an effect's caption behind the visible impact. */
	ELFProp WaitFor = ELFProp::None;
};

/**
 * Puts the gunfight on screen. The rules of the fight live in FLFFightSim; this actor only
 * feeds it the player's aim and keys once a frame, moves four figures to where it says the
 * men are, draws the line it says the round would fly, and plays back its events.
 * It decides nothing.
 *
 * Each frame while a fight is on:
 * 1. Build FLFFightInput from the player (ALFPlayerCharacter::GetAim, GetMuzzleLocation,
 *    GetChestLocation, ReadFightKeys), or from the scripted values when scripted.
 * 2. Sim.Tick with real seconds (GetWorld()->DeltaRealTimeSeconds). The game's own clock is
 *    never slowed: "the world crawls" is the men's clocks inside the sim.
 * 3. Men: put each figure at its man's feet, facing the player; crouched, standing or down
 *    by state; gun shown while armed; hidden once Gone. While a man draws behind cover his gun
 *    is put where the rules say his gun hand is, and while the player is still that hand is
 *    ringed as a target.
 * 4. The line: while still and the preview is valid, draw its points as a bright thick line
 *    (GetWorld()->GetLineBatcher(UWorld::ELineBatcherType::World)->DrawLine, lifetime of one
 *    frame): pale gold for a straight line, a warmer orange once it has bounced, red for the
 *    last stretch if it ends in a man, and a small marker at each bounce and at the end.
 * 5. Events: Fired -> a short tracer along the committed path, a
 *    muzzle flash, the cylinder updated; LampOut / WinchTripped / kills / disarms / leaving
 *    -> ALFGameMode::RefreshWorld and a banner where the player needs telling ("The lamp is
 *    out.", "Odell Pike drops his gun and walks."); Called -> Haldane's line as a banner
 *    (LFStory::CallOut); ManFired -> a tracer from the man toward the player; PlayerHit ->
 *    the red flash; RestartPending -> the matching LFStory screen line and a fade;
 *    Restarted -> the player is put back at the start; Won -> after a two-second beat, and
 *    once the last line has been read and the last man has walked off, ALFGameMode::OnFightWon.
 * 6. The screen: fill the fight part of FLFHudModel (still, breath, recovery, hits, aimed
 *    name, can call and why not, can bend, bending, line valid, crosshair), the standing hint
 *    for the keys, and, while the player is still, the sim's word for each man with his first
 *    name in front if his secret is known ("Teague - rattled") at the place on the screen
 *    just over his head. The screen draws those words; nothing is written in the world.
 * While a fade covers the deck the rules are given no time, so the men wait until they can be seen.
 * Every event is also written to the play log (ULFSessionSubsystem::LogEvent) with the
 * attempt number: this is where "held fire with a clear shot" gets counted.
 */
UCLASS()
class ALFFightDirector : public AActor
{
	GENERATED_BODY()

public:
	ALFFightDirector();

	virtual void Tick(float DeltaSeconds) override;

	/** Starts the fight. Record must be in the Fight phase and is the game mode's own record. Builds the four figures on first use, puts the player at LFDeck::PlayerStartFeet facing south with the gun drawn. */
	void BeginFight(FLFNightRecord& InRecord, int32 Seed);
	/** True from BeginFight until the game mode has been told the fight is won. */
	bool IsFightOn() const { return bFightOn; }
	const FLFFightSim& GetSim() const { return Sim; }
	const FLFFamilyPose* Performer(ELFMan Man) const { return Men[LFIndex(Man)].Performance.Get(); }

	// --- Scripted input, for play-throughs the game runs by itself -----------------
	// While scripted, the player's real keys and mouse are not read. The player is turned
	// to look at the aim point so screenshots show what is being aimed at.

	void SetScripted(bool bOn) { bScripted = bOn; }
	/** Aim at a point in the world. */
	void ScriptAim(const FVector& WorldPoint) { ScriptAimPoint = WorldPoint; }
	void ScriptHold(bool bStill, bool bBend) { bScriptStill = bStill; bScriptBend = bBend; }
	/** Press fire / call on the next frame. */
	void ScriptFire() { bScriptFire = true; }
	void ScriptCall() { bScriptCall = true; }

private:
	void UpdateMen(float GameSeconds = 0.f);
	void DrawPreview();
	void HandleEvents();
	void UpdateHud();
	void DrawPolyline(const TArray<FVector>& Points, const FLinearColor& Color, float Thickness, float LifeTime);

	FLFNightRecord* Record = nullptr;
	FLFFightSim Sim;
	FLFFigure Men[LFManCount];
	bool bFightOn = false;
	/** Real seconds left of the beat after the win. Negative when no win is being counted; it stays at zero while the fight waits to end. */
	float WonBeat = -1.0f;
	/** Real seconds waited past that beat for the last line and the last man. */
	float WonWaited = 0.0f;

	bool bScripted = false;
	FVector ScriptAimPoint = FVector::ZeroVector;
	bool bScriptStill = false;
	bool bScriptBend = false;
	bool bScriptFire = false;
	bool bScriptCall = false;

	// --- Added by the implementation -------------------------------------------------

protected:
	/** Lets go of the record: it belongs to the game mode and dies with the level. */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** The beat after Won has run out and nothing is left to wait for: hides the figures, clears the screen's fight read-outs and tells the game mode, once. */
	void EndFight();
	/** Shows the fight as it stands after starting over: the player back at the start, the lamp lit. Done while the screen is dark. */
	void ApplyRestart();
	/** Queues a banner behind any that is still being read. NamedMan is the man the line names, if it names one. */
	void Say(const FString& Text, float Seconds, float Hold, int32 NamedMan = -1, ELFProp WaitFor = ELFProp::None);
	/** Drops whatever is waiting and shows this one next. */
	void SayNow(const FString& Text, float Seconds, float Hold);
	void ShowBanners(float RealSeconds);
	/** A man has been killed: takes down any banner, shown or waiting, that has his name in it. */
	void UnsayMan(int32 Man);
	/** Nothing is waiting and the line on screen has had its time. */
	bool IsBannerFree() const { return BannerHold <= 0.0f && BannerQueue.Num() == 0; }
	void AddTracer(const TArray<FVector>& Points, const FLinearColor& Color, float Thickness, const FLFFightEvent* Fired = nullptr);
	void DrawTracers(float GameSeconds);
	/** A small cross of three short lines, for a bounce or the end of the line. */
	void DrawMarker(const FVector& At, const FLinearColor& Color);
	/** A ring with a cross in it round a gun hand that can be hit right now. Drawn for one frame, over the world. */
	void DrawHandTarget(const FVector& At);

	/** Lights the deck for an instant when the player fires. */
	UPROPERTY()
	TObjectPtr<UPointLightComponent> MuzzleFlash;
	/** Real seconds the flash has left. */
	float FlashLeft = 0.0f;

	void DrawMovingTracer(const FLFFightTracer& Tracer);
	void DrawMetalGlints();
	float RecoilLeft = 0.0f;
	float LowerLeft = 0.0f;
	float EffectTime = 0.0f;

	TArray<FLFFightTracer> Tracers;
	TArray<FLFFightBanner> BannerQueue;
	/** Real seconds before the next queued banner may replace the one on screen. */
	float BannerHold = 0.0f;
	/** The man named by the banner this actor last put up, or -1, and the real seconds that banner still has to show. */
	int32 ShownBannerMan = -1;
	float ShownBannerLeft = 0.0f;

	/** Which way each figure last faced. A man who is down keeps it. */
	double ManYaw[LFManCount] = { 0.0, 0.0, 0.0, 0.0 };

	/** The bend key as last fed to the rules, for the screen. */
	bool bBendHeld = false;
	/** The current breath has had a line that would kill, as far as this actor has seen. For the play log. */
	bool bBreathKillLine = false;
	/** The record's count of held breaths with a kill line, read just before the rules ran. For the play log. */
	int32 KillLineBreathsSeen = 0;
	/** The attempt the events being played back belong to. */
	int32 LoggedAttempt = 1;

	/** Real seconds before the fade for a restart begins, timed so the screen is dark as the fight starts over. Negative when not counting. */
	float RestartFadeIn = -1.0f;
	/** The fight has started over but the screen was not dark: the figures and the player stay as they were until it is. */
	bool bRestartHeld = false;
	float RestartHeldFor = 0.0f;
};
