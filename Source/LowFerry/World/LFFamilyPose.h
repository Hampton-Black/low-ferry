#pragma once

#include "CoreMinimal.h"
#include "Player/LFBodyClip.h"
#include "Player/LFEyes.h"

class UPoseableMeshComponent;
class USceneComponent;
class UStaticMeshComponent;
struct FLFManSim;
struct FLFNightRecord;
struct FLFDeskMotion;
struct FLFWellMotion;
struct FLFPikeMotion;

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
	void AtWindow(float Seconds, const FVector& Player, const FLFNightRecord& Night, bool bSpeaking, const FLFPikeMotion& Motion);
	const UStaticMeshComponent* WorkCap() const { return Cap; }
	void LeaveFrame();
	void Disarm(float Travel);
	bool FollowDisarm(float Seconds, const FLFManSim& Man, FVector& VisualFeet);
	const UStaticMeshComponent* LooseGun() const { return GunFall.IsSet() ? Revolver : nullptr; }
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
	void PlantHand(int32 Side, const FVector& Wrist, const FVector& Along, double ElbowOut = .71, double Roll = 0);
	void PlantPalm(int32 Side, const FVector& Wrist, const FQuat& Palm, double ElbowOut);
	void CurlFingers(int32 First, double Amount);
	FVector Arm(int32 Side, const FVector& To, const FVector& Pole, const FQuat& Palm);
	void Sit();
	void SitByWindow(float Weight);
	FTransform WornCap() const;
	void PlaceCap(const FTransform& At);
	void Finish();

	ELFFamilyRole Role = ELFFamilyRole::None;
	UPoseableMeshComponent* Body = nullptr;
	FLFEyes EyeRig;
	FLFAttention Attention;
	FLFExpression Expression;
	bool bGazeActive = false;
	UStaticMeshComponent* Revolver = nullptr;
	UStaticMeshComponent* Cap = nullptr;
	FTransform CapOnHead;
	struct FFall
	{
		FTransform Start, Rest;
		FVector Feet;
		float Age = 0;
		bool bLanded = false;
	};
	TOptional<FFall> GunFall;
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
