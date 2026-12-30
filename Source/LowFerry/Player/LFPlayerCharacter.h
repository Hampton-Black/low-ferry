#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Rules/LFTraversal.h"
#include "LFPlayerCharacter.generated.h"

class ALFGameMode;
class UCameraComponent;
class ULFHaldane;
class USpringArmComponent;
class UInputAction;
class UInputMappingContext;
class UStaticMeshComponent;
struct FInputActionValue;
struct FLFInteractPoint;

/** The fight keys as they stand this frame. */
struct FLFFightKeys
{
	/** Right mouse button or Q is down. */
	bool bStillHeld = false;
	/** Shift is held for a bend, without having been used to run. */
	bool bBendHeld = false;
	/** A move key is down, or the player is still sliding faster than LFTuning::StillMaxSpeed. */
	bool bMoving = false;
	/** Left mouse button or Space went down since the last read. */
	bool bFirePressed = false;
	/** F went down since the last read. */
	bool bCallPressed = false;
};

/**
 * Haldane. Walks, looks, and can be seen from behind (the default) or through his own
 * eyes (V). Knows nothing about the rules of the fight: it only reports where he is
 * looking and which fight keys are down.
 */
UCLASS()
class ALFPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ALFPlayerCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
	/** Compose a conversation without steering the player's look or moving the pawn. */
	void FrameSubject(const FLFInteractPoint* Point);
	void FrameRehearsal(bool bWindow);
	bool IsViewingRehearsal() const { return bRehearsalView; }
	bool IsInRehearsalShot() const { return bRehearsalView || bRehearsalLine; }
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	void Traverse();
	bool HasTraversal() const;
	bool IsVaulting() const { return VaultBase.IsValid(); }
	bool IsRunningVault() const { return bRunningVault; }
	float VaultPhase() const { return VaultTime; }
	FVector VaultDirection() const { return Load.Through; }
	FVector VaultPlant() const;
	bool IsJoggingSelected() const { return bJog; }
	bool IsSheltering() const { return bSheltering; }
	float LowPose() const { return Low; }
	bool GoingLow() const { return bLowering; }
	float LeanSide() const { return Cant; }

	bool IsFirstPerson() const { return bFirstPerson; }
	/** Switches the camera for now. Only the V key changes what the next night opens with. */
	void SetFirstPerson(bool bInFirstPerson);
	/** How far to his right the third-person camera sits, in cm. */
	double GetShoulderOffset() const;

	/** The camera's position and the unit direction it looks along. */
	void GetAim(FVector& OutOrigin, FVector& OutDirection) const;
	/** Where a round leaves the gun: at eye height (LFDeck::PlayerEye above the feet), a little ahead of the body. */
	FVector GetMuzzleLocation() const;
	/** Where the men aim: LFDeck::PlayerChest above the feet. */
	FVector GetChestLocation() const;
	/** The point on the ground under the middle of the capsule. */
	FVector GetFeetLocation() const;

	/** Reads the fight keys and clears the two "pressed since the last read" flags. */
	FLFFightKeys ReadFightKeys();
	bool NeedsShiftRelease() const { return bRanWithShift; }
	/** Pulls the trigger: the next ReadFightKeys reports a fire press. Ignored while something else has the screen. */
	void PressFire();

	bool HasHaldane() const { return Haldane != nullptr; }
	int32 FootContact() const;
	bool IsHeroVisible() const;
	bool IsViewingHero() const { return bHeroPortrait; }
	bool IsAnimationB() const;
	bool CanCompareAnimations() const;
	bool UsesQuickDrawClip() const;
	void SelectAnimation(bool bTakeB);
	bool IsWeaponInHand() const;
	FVector HeroBone(FName Name) const;
	FVector WeaponTip() const;
	void PlayShot(const TArray<FVector>& Path, int32 Chamber);
	void PlayCall();
	void PlayEmpty();

	/** Draw from the right hip or guide the revolver home. */
	void SetGunDrawn(bool bDrawn);
	/** Drives the visible revolver only. The control rotation and rules muzzle stay fixed. */
	void SetGunPose(float Recoil, float Lower);

	/** Puts him somewhere at once, facing Yaw, standing still. Used for the fight's start, the laundromat and scripted runs. */
	void PlaceAt(const FVector& Feet, double YawDegrees);

private:
	void OnMove(const FInputActionValue& Value);
	void OnMoveStopped(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnToggleCamera();
	void OnInteract();
	void OnStill(const FInputActionValue& Value);
	void OnShift(const FInputActionValue& Value);
	void OnFire();
	void OnCall();
	void OnGait();
	void OnDuck();
	void UpdateStance(float Seconds);
	bool TryVault(const FLFLoadFace& Face);
	void EndVault(bool bLanded);
	void StepVault(float Seconds);
	bool InGunfight() const;
	void BuildFigure();
	/** Hides his own body from his own view in first person, and when a wall has pushed the camera up against his back. */
	void ApplyFigureSeen();
	UInputAction* MakeAction(const TCHAR* Name, bool bAxis2D, bool bAxisBool = true);

	UPROPERTY()
	TObjectPtr<USpringArmComponent> CameraBoom;
	UPROPERTY()
	TObjectPtr<UCameraComponent> ThirdPersonCamera;
	UPROPERTY()
	TObjectPtr<UCameraComponent> FirstPersonCamera;
	UPROPERTY()
	TObjectPtr<UInputMappingContext> MappingContext;
	UPROPERTY()
	TArray<TObjectPtr<UInputAction>> Actions;

	UPROPERTY()
	TObjectPtr<ULFHaldane> Haldane;

	/** The blocky body, hidden from the player's own first-person view. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> FigureParts;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> GunPart;

	FLFFightKeys Keys;
	FLFLoadFace Load;
	TWeakObjectPtr<UStaticMeshComponent> VaultBase;
	FVector Takeoff = FVector::ZeroVector;
	float VaultTime = 0, Low = 0, Cant = 0, PeekHold = 0;
	bool bRunningVault = false, bJog = false, bDuck = false;
	bool bSheltering = false, bLowering = false, bLeaveCover = false;
	bool bMoveKeyDown = false;
	bool bShiftHeld = false;
	bool bRanWithShift = false;
	bool bFirstPerson = false;
	bool bWindowSeat = false;
	void LeaveHeroPortrait();
	bool bHeroPortrait = false;
	bool bRehearsalView = false, bRehearsalLine = false;
	int32 PortraitSettleFrames = 0;
	double PortraitYaw = 0.;
	float PortraitFov = 0.f;
	void UpdateBellLens(float Seconds, const ALFGameMode* Game);
	float BellLens = 0, BellHold = 0;
	float SubjectFov = 0, SubjectTime = 0;
	FVector SubjectFrom = FVector::ZeroVector, SubjectAt = FVector::ZeroVector;
	/** The third-person camera has been pushed in close behind him (a wall at his back), so his figure is hidden. */
	bool bCameraClose = false;
	float LookSensitivity = 1.0f;
};
