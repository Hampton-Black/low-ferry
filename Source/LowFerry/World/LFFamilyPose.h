#pragma once

#include "CoreMinimal.h"
#include "Player/LFBodyClip.h"

class UPoseableMeshComponent;
class USceneComponent;
class UStaticMeshComponent;
struct FLFManSim;
struct FLFNightRecord;
struct FLFDeskMotion;
struct FLFWellMotion;

enum class ELFFamilyRole : uint8 { None, Bray, Nat, Teague, Ines, Wick, Tobiah, Jubal };

/**
 * A visual performance on the figure's existing root. The town and fight retain all
 * decisions about presence, positions and shot targets. No animated bone blocks a shot.
 * Components belong to the owning actor. Cached transforms are in the actor's facing frame.
 */
class FLFFamilyPose
{
public:
	bool Build(USceneComponent* Root, ELFFamilyRole Role, double Height, bool bFighter);
	void AtBar(float Seconds, const FVector& Player, const FLFNightRecord& Night, bool bSpeaking, UStaticMeshComponent* Cloth);
	void AtOffice(float Seconds, const FVector& Player, const FLFNightRecord& Night, bool bSpeaking, const FLFDeskMotion& Desk);
	void AtWell(float Seconds, const FVector& Player, const FLFNightRecord& Night, bool bSpeaking, const FLFWellMotion* Draw);
	void OnDeck(float Seconds, const FLFManSim& Man, const FVector& Player, bool bDrawing);
	FVector Bone(FName Name) const;
	FVector ShotOrigin(const FVector& Fallback) const;
	bool IsPresent() const;

private:
	void BeginPose(float Seconds);
	bool BeginCounter(float Seconds, const FVector& Guest, bool bSpeaking, bool& bNear);
	void Rebuild();
	void Turn(int32 Index, FRotator Angles);
	void LookAt(double Yaw, double Pitch, float Seconds);
	void PlantHand(int32 Side, const FVector& Wrist, const FVector& Along, double ElbowOut = .71);
	FVector Arm(int32 Side, const FVector& To, const FVector& Pole, const FQuat& Palm);
	void Sit();
	void Finish();

	ELFFamilyRole Role = ELFFamilyRole::None;
	UPoseableMeshComponent* Body = nullptr;
	UStaticMeshComponent* Revolver = nullptr;
	TArray<int32> Parent;
	TArray<FTransform> Rest, Local, Pose;
	FLFBodyClip Idle, Crouch, Run;
	TArray<FQuat4f> Grip;
	TArray<int32> Fingers, HandleFingers;
	struct FLimb { int32 A, B, End; };
	FLimb Arms[2], Legs[2];
	int32 Head, Neck, Back, Chest;
	double Scale = 1, Time = 0, Step = 0, Work = 0, LookYaw = 0, LookPitch = 0;
	double NextDetailRequest = 0;
	float SitLow = 0, Stride = 0, Lean = 0, Collapse = 0;
	float Withdraw = 0;
	bool bFirst = true;
};
