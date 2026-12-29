#pragma once

#include "CoreMinimal.h"
#include "LFWellSet.generated.h"

class AActor;
class USceneComponent;
class USoundAttenuation;
class USoundWave;
class UStaticMesh;
class UStaticMeshComponent;
struct FLFNightRecord;

/** One winding of the rope. The arm reaches the same point the wooden grip passes through. */
struct FLFWellMotion
{
	float Turn = 0;
	float Tilt = 0;
	float Pour = 0;
	float Race = 0;
	float Stream = 0;
	float Watch = 0;

	static FLFWellMotion Sample(float Seconds, bool bReturned);
	FQuat Rotation() const;
	FVector Grip() const;
	double Rise() const;
};

/** Visible set only. The town owns stops, prompts and conversation. */
USTRUCT()
struct FLFWellSet
{
	GENERATED_BODY()

	static const FVector Centre;
	static const FVector Keeper;
	static const FVector Carrier;

	void Build(AActor* Owner);
	bool IsBuilt() const { return Parts.Num() > 0; }
	/** One recessed housing shared by both loose loads. The caller owns visibility. */
	static UStaticMeshComponent* Recess(USceneComponent* Axle, UStaticMeshComponent* Housing, UStaticMesh* Payload);
	UStaticMeshComponent* FitDrum(USceneComponent* Axle, UStaticMeshComponent* Housing);
	void Refresh(const FLFNightRecord& Night);
	void Tick(float Seconds, const FVector& Player, bool bSpeaking, bool bKeeper, bool bCarrier, const FLFNightRecord& Night);
	const FLFWellMotion& Motion() const { return Draw; }
	bool Matches(const FLFNightRecord& Night) const;

private:
	UPROPERTY() TMap<FName, TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY() TObjectPtr<USoundWave> Creak;
	UPROPERTY() TObjectPtr<USoundWave> Pour;
	UPROPERTY() TObjectPtr<USoundWave> Drip;
	UPROPERTY() TObjectPtr<USoundAttenuation> Falloff;
	void ApplyDraw();

	FLFWellMotion Draw;
	float Work = 0;
	float Drop = 0;
	int32 Applied = INDEX_NONE;
};
