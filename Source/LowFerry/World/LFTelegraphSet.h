#pragma once

#include "CoreMinimal.h"
#include "LFTelegraphSet.generated.h"

class AActor;
class UPointLightComponent;
class USceneComponent;
class USoundAttenuation;
class USoundWave;
class UStaticMeshComponent;
struct FLFNightRecord;

/** The actor, key and forms sample the same gesture, even on a slower frame. */
struct FLFDeskMotion
{
	float Press = 0.f;
	float Square = 0.f;
	static FLFDeskMotion Sample(float Seconds, bool bQuiet);
};

/** Visual state of the telegraph office. Collision, travel and the door hinge belong to the town. */
USTRUCT()
struct FLFTelegraphSet
{
	GENERATED_BODY()

	void Build(AActor* Owner, USceneComponent* Hinge);
	UStaticMeshComponent* FitBelt(USceneComponent* Axle) const;
	bool IsBuilt() const { return Ink != nullptr; }
	void Refresh(const FLFNightRecord& Record);
	void InspectSupplies(bool bInspect);
	void Tick(float Seconds, const FVector& Player, bool bSpeaking, const FLFNightRecord& Record);
	const FLFDeskMotion& Motion() const { return Gesture; }
	bool Matches(const FLFNightRecord& Record) const;
	bool Inspecting() const;
	double InteriorWeight(const FVector& Feet) const;

private:
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Ink;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Draft;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Leaf;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Stock;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Beyond;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Lever;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Forms;
	UPROPERTY() TObjectPtr<UPointLightComponent> ShelfLight;
	UPROPERTY() TObjectPtr<USoundWave> KeyDown;
	UPROPERTY() TObjectPtr<USoundWave> KeyUp;
	UPROPERTY() TObjectPtr<USoundAttenuation> Falloff;
	float Work = 0.f;
	FLFDeskMotion Gesture;
};
