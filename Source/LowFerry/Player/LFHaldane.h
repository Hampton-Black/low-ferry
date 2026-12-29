#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Player/LFArmMotion.h"
#include "Player/LFBodyClip.h"
#include "LFHaldane.generated.h"

class ALFPlayerCharacter;
class UPoseableMeshComponent;
class UStaticMeshComponent;
struct FLFNightRecord;
enum class ELFChamber : uint8;

/** The visible performance on the existing pawn. Nothing here can spend a round or change the view. */
UCLASS()
class ULFHaldane : public UObject
{
	GENERATED_BODY()

public:
	bool Build(ALFPlayerCharacter& Player);
	void Advance(float Seconds);
	void Show(bool bSeen);
	void Draw(bool bOut);
	void Restart();
	void Fire(const TArray<FVector>& Path, int32 Chamber);
	void Speak();
	void Empty();
	/** The scrap gun, or the Ka gun: the same casting in bronze. bQuick has it half out of the leather already. */
	void SetIron(bool bKa, bool bQuick);

	void SelectTake(bool bTakeB);
	bool IsTakeB() const { return bSelectedB; }
	bool HasTakeB() const { return !Rokoko[0].Keys.IsEmpty(); }
	bool HasDrawClip() const { return !Cosindra[0].Keys.IsEmpty(); }
	/** Eight alternating contacts in one captured gait cycle. */
	int32 FootContact() const { return FMath::FloorToInt(Step * 8.0f); }
	bool InHand() const;
	bool HasTraversal() const { return bTravelClips; }
	bool IsSeen() const;
	FVector Bone(FName Name) const;
	FVector Tip() const;

private:
	void Move(float Seconds);
	void PlantOnLoad();
	void Perform(const FLFNightRecord& Night);
	void SetCylinder(const ELFChamber* Chambers, float Cock);
	void ToActor(int32 Index);

	UPROPERTY()
	TObjectPtr<ALFPlayerCharacter> Owner;
	UPROPERTY()
	TObjectPtr<UPoseableMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Frame;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Cylinder;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Trigger;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Hammer;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Brass;
	UPROPERTY()
	TObjectPtr<class UMaterialInterface> Bronze;
	/** What the steel parts wear, in the order Frame, Cylinder, Hammer, Trigger. */
	UPROPERTY()
	TArray<TObjectPtr<class UMaterialInterface>> Steel;
	UPROPERTY()
	TObjectPtr<UStaticMesh> LiveMesh;
	UPROPERTY()
	TObjectPtr<UStaticMesh> SpentMesh;

	// Idle, eight walks, eight runs, the right-hand grip and two pivots.
	FLFBodyClip Motion[20];
	// Low idle + eight walks, three sprints, two changes of height, two jumps,
	// falling, two landings and two vaults. The original walk / draw works independently.
	FLFBodyClip Traverse[21];
	bool bTravelClips = false;
	float Sprint = 0, Low = 0, Bank = 0;
	float AirSeconds = 0, SinceLand = 10, AirMix = 0;
	bool bWasAirborne = false, bLongJump = false, bWasVault = false;
	FLFArmMotion Rokoko[3];   // raise, lower, recoil
	FLFArmMotion Cosindra[2]; // reach, draw
	bool bSelectedB = false;
	float TakeWeight = 0;
	FLFArmKey CallFrom;
	TArray<int32> Parent;
	TArray<FTransform> Local;
	TArray<FTransform> Pose;
	TArray<int32> Fingers;
	TArray<int32> Twists;
	int32 IndexFinger = 0, Thumb = 0;
	int32 Support[2] = {}, Knuckle[2] = {}, Distal[2] = {};
	int32 Upper = 0, Lower = 0, Hand = 0, Thigh = 0, Spine = 0, Neck = 0;
	FTransform GunInLeather;
	FVector Sight = FVector::ForwardVector;
	FVector Committed = FVector::ForwardVector;
	float Clock = 0, Step = 0, Travel = 0, Run = 0, Bearing = 0, Turn = 0;
	double LastYaw = 0;
	float FeetLag = 0, PivotAngle = 0, PivotTime = 1;
	float DrawAlpha = 0, Raise = 0, Tremor = 0;
	float SinceShot = 10, SinceCall = 10, SinceEmpty = 10;
	int32 LastSlot = 0;
	bool bDraw = false;
	/** 0 when not reloading, else 0 to 1. */
	float Loading = 0;
	bool bProfile = false;
	int32 Samples = 0;
	double Cost = 0;
};
