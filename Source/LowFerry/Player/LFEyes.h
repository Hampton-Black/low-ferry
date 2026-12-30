#pragma once

#include "CoreMinimal.h"
#include "Rules/LFPerformance.h"
#include "UObject/StrongObjectPtr.h"

class UPoseableMeshComponent;
class UMaterialInstanceDynamic;

/** One small skinned section at close range. The head owns the motion, the actor owns the component. */
class FLFEyes
{
public:
	void Build(UPoseableMeshComponent* Body, const TCHAR* Name);
	void Show(const FLFGaze& Gaze);
	void Hide();
	bool FacesCamera(const FVector& Camera) const;

private:
	UPoseableMeshComponent* Mesh = nullptr;
	UPoseableMeshComponent* Head = nullptr;
	// The actor can leave and re-enter frame many times. Keep the transient
	// instance alive while the distant body is back on its ordinary material.
	TStrongObjectPtr<UMaterialInstanceDynamic> Features;
	FLinearColor LastR = FLinearColor::Black, LastL = FLinearColor::Black;
	UMaterialInstanceDynamic* Material = nullptr;
	struct FSide
	{
		int32 Up, Down, Out, In, Eye;
	};
	FSide Right, Left;
	FTransform Anchor;

	void Pose(const FSide& Side, const FLFEyePose& Aim, FName Parameter);
};
