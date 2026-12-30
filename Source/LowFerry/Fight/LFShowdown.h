#pragma once

#include "CoreMinimal.h"
#include "Fight/LFGunman.h"
#include "GameFramework/Actor.h"
#include "Math/RandomStream.h"
#include "Rules/LFShotScene.h"
#include "Rules/LFShowdownRules.h"
#include "LFShowdown.generated.h"

class ALFGameMode;
class ALFKaRound;
class ALFPlayerCharacter;
class ALFPlayerController;
class SLFShowdownHud;
class UInputAction;
class UInputMappingContext;
class ULFKaAnchorComponent;
class UPointLightComponent;
class UPostProcessComponent;
class UStaticMeshComponent;
struct FInputActionValue;
struct FLFShowdownView;
struct FMinimalViewInfo;

/** The two guns. */
enum class ELFIron : uint8 { Scrap, Ka };

/**
 * The real-time showdown on the ferry deck, started with -LFShowdown: a quick draw, the scrap
 * gun and its timed reload, and Ka-Focus with its prepared shots. It stands in for the old
 * fight, which is untouched and still runs without the switch.
 *
 * In Ka-Focus the whole world is slowed through the engine's own time dilation, so dust, cloth
 * and shaders slow with it. Aiming, the camera, both guns and the screen keep real seconds.
 */
UCLASS()
class ALFShowdown : public AActor
{
	GENERATED_BODY()

public:
	ALFShowdown();

	/** Call once, with the deck already staged for a fight. */
	void Begin();
	/** Everyone back where they started, both guns full. */
	void Restart();

	virtual void Tick(float DeltaSeconds) override;

	// --- What the player's body, camera and gun ask ---
	bool IsFocused() const { return Breath.bIn; }
	float FocusAlpha() const { return Focus; }
	/** The camera's boom: behind, right, up. Eases from Usual to what this moment wants. */
	FVector Boom(const FVector& Usual) const;
	/** Field of view, recoil, the opening frame and the bullet camera. Runs after the character's own camera. */
	void ComposeView(FMinimalViewInfo& View) const;
	bool IsGunUp() const;
	/** Where the gun should point while it is up. */
	FVector GunSight() const;
	ELFIron IronInHand() const { return Iron; }
	/** The six chambers of the gun in his hand. */
	const ELFChamber* Chambers() const { return Shown; }
	/** 0 when not reloading, else 0 to 1. */
	float ReloadAlpha() const;

	// --- The keys, also called by scripted runs ---
	void SetAimHeld(bool bHeld) { bAimHeld = bHeld; }
	void SetFocusHeld(bool bHeld);
	void SetInspectHeld(bool bHeld) { bInspectHeld = bHeld; }
	void PressFire();
	void PressReload();
	void PressSpeak();
	void PressSidestep();
	void PressAgain();
	void PressLegend();

	// --- For scripted runs ---
	bool IsDrawn() const { return bDrawn; }
	const FLFScrapGun& GetScrap() const { return Scrap; }
	const FLFKaGun& GetKa() const { return Ka; }
	const FLFKaCandidate& GetLock() const { return Lock; }
	/** Rounds still fly at him but take nothing, so a script can stand and wait for a man to show himself. */
	void SetUnharmed(bool bOn) { bUnharmed = bOn; }
	bool IsRoundFlying() const { return bFlying; }
	bool IsFollowing() const { return bFollow; }
	const FLFGunman& GetMan(int32 Index) const { return Men[Index]; }
	/** The glint sitting on this prop, or null. */
	const ULFKaAnchorComponent* GetAnchor(ELFProp First) const;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FTracer
	{
		FVector From, To;
		FLinearColor Color;
		float Width;
		float Age;
		float Life;
	};
	/** A bright mote left by an erasure, drifting up. */
	struct FHaze
	{
		/** Kept alive by Litter. */
		UStaticMeshComponent* Mote = nullptr;
		FVector From = FVector::ZeroVector;
		FVector Drift = FVector::ZeroVector;
		float Age = 0.0f;
	};

	bool CanAct() const;
	void OnAim(const FInputActionValue& Value);
	void OnFocus(const FInputActionValue& Value);
	void OnInspect(const FInputActionValue& Value);

	ALFGameMode* Mode() const;
	ALFPlayerCharacter* Player() const;
	ALFPlayerController* Controller() const;

	void BuildAnchors();
	void BuildLook();
	void BindKeys();
	void AddScreen();

	void Draw();
	void FireScrap();
	void FireKa();
	void LandKa(int32 Point);
	void EndFlight();
	void SwitchTo(ELFIron To);
	void ManShoots(FLFGunman& Man);
	void PlayerHurt();
	void ManLost(int32 Except, float Shake);
	void ShakeMan(FLFGunman& Man, float Amount);
	void ShakeNear(const FVector& At, double Reach, float Amount, int32 Except);
	void Dissolve(const FVector& Feet);
	void CheckOver();

	void TickFocus(float Real);
	void TickLock();
	void TickMen(float World, float Real);
	void TickPlayer(float Real);
	void TickDilation(float Real, bool bPaused);
	void TickEffects(float Real);
	void TickScreen(float Real);

	void AimRay(FVector& Origin, FVector& Direction) const;
	double AngleTo(const FVector& At) const;
	bool IsClear(const FVector& Eye, const FVector& At, ELFProp On = ELFProp::None) const;
	/** The first man on the way from Eye to At with nothing of the deck before him, or -1. */
	int32 ManBefore(const FVector& Eye, const FVector& At) const;
	TArray<FVector> RouteOf(const ULFKaAnchorComponent& Anchor) const;
	bool Project(const FVector& At, FVector2D& Out) const;
	void Cue(const TCHAR* Key, float Gain, float Pitch = 1.0f) const;
	void Flash(const FVector& At, const FLinearColor& Color, float Strength);
	void AddTracer(const FVector& From, const FVector& To, const FLinearColor& Color, float Width, float Life);
	void AddSparks(const FVector& At, const FLinearColor& Color, double Size);

	FLFGunman Men[LFManCount];
	FLFScrapGun Scrap;
	FLFKaGun Ka;
	FLFFocusBreath Breath;
	FLFKaCandidate Lock;
	FRandomStream Random;
	/** The deck alone. The men are added for each shot. */
	FLFShotScene Deck;
	int32 LampShape = INDEX_NONE;

	UPROPERTY()
	TArray<TObjectPtr<ULFKaAnchorComponent>> Anchors;
	UPROPERTY()
	TObjectPtr<ALFKaRound> Round;
	UPROPERTY()
	TObjectPtr<UPostProcessComponent> Look;
	UPROPERTY()
	TObjectPtr<UPointLightComponent> FlashLight;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Litter;
	UPROPERTY()
	TObjectPtr<UInputMappingContext> Keys;
	UPROPERTY()
	TArray<TObjectPtr<UInputAction>> Actions;

	TArray<FTracer> Tracers;
	TArray<FHaze> Hazes;
	TSharedPtr<FLFShowdownView> View;
	TSharedPtr<SLFShowdownHud> Screen;

	ELFIron Iron = ELFIron::Scrap;
	ELFChamber Shown[LFChamberCount] = {};

	bool bBegun = false;
	bool bDrawn = false;
	bool bOver = false;
	bool bAimHeld = false;
	bool bFocusHeld = false;
	bool bInspectHeld = false;
	bool bLegend = true;

	/** The round in the air: what it was locked to when the trigger went. */
	bool bFlying = false;
	bool bFollow = false;
	FLFKaCandidate Fired;
	int32 LastPoint = 0;
	/** Real seconds the camera still stays on the result. */
	float HoldLeft = 0.0f;
	FVector FollowEye = FVector::ZeroVector;
	FRotator FollowLook = FRotator::ZeroRotator;

	// Everything below is in real seconds, or an ease from 0 to 1.
	float Focus = 0.0f;
	float AimEase = 0.0f;
	float FollowEase = 0.0f;
	float StandoffEase = 1.0f;
	float SpeakEase = 0.0f;
	float Hitstop = 0.0f;
	float SpeakLeft = 0.0f;
	float SinceScrap = 10.0f;
	float SinceReload = 10.0f;
	float QuickFlash = 0.0f;
	float HitFlash = 0.0f;
	bool bHitKilled = false;
	float Kick = 0.0f;
	float FlashLeft = 0.0f;
	float StepLeft = 0.0f;
	float StepRest = 0.0f;
	FVector StepWay = FVector::ZeroVector;
	int32 HitsLeft = LFShowdownTuning::PlayerHits;
	float SinceHurt = 100.0f;
	bool bFalling = false;
	bool bUnharmed = false;
	int32 MenKilled = 0;
	int32 MenErased = 0;
	int32 MenSpared = 0;
};
