#pragma once

#include "CoreMinimal.h"
#include "LFPikeHouse.generated.h"

class AActor;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;
class UTexture2D;
class USoundWave;
class USoundAttenuation;
class UPointLightComponent;
class USceneComponent;
struct FLFNightRecord;

/** Both actors follow one arc. On the second homecoming the offer meets an empty hand. */
struct FLFPikeMotion
{
	float Mend = 0, Tend = 0, Straighten = 0;
	float Reach = 0, Touch = 0, Lift = 0, Pass = 0, Release = 0, Settle = 0, Sit = 0;
	// A shared visit clock keeps anticipation, eye contact and the two hands together.
	float Seek = 0, Meet = 0, CheckHand = 0, LookUp = 0, Road = 0, Wait = 0;
	static FLFPikeMotion Sample(float Work, float Visit, bool bHome, bool bReturned);
	FTransform InHands() const;
};

/** The front room and its part in the second machine. The night owns every outcome. */
USTRUCT()
struct FLFPikeHouse
{
	GENERATED_BODY()

	static const FVector Centre, Hester, Odell, Lamp, Print;
	static UStaticMesh* CapMesh();

	void Build(AActor* Owner);
	void Refresh(const FLFNightRecord& Night);
	void Tick(float Seconds, const FVector& Player, const FVector& Facing, bool bTalking, const FLFNightRecord& Night);
	UStaticMeshComponent* FitDrum(USceneComponent* Axle, UStaticMeshComponent* Housing);
	bool IsBuilt() const { return Frame != nullptr; }
	UTexture2D* Photograph() const;
	const FLFPikeMotion& Motion() const { return Action; }
	float TimeAtWindow() const { return Visit; }
	bool Matches(const FLFNightRecord& Night) const;

private:
	UPROPERTY() TObjectPtr<UMaterialInterface> Pair;
	UPROPERTY() TObjectPtr<UMaterialInterface> Solo;
	UPROPERTY() TObjectPtr<UTexture2D> BothPrint;
	UPROPERTY() TObjectPtr<UTexture2D> OnePrint;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Frame;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Burner;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Flame;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Load;
	UPROPERTY() TObjectPtr<UPointLightComponent> Light;
	UPROPERTY() TObjectPtr<USoundAttenuation> Falloff;
	UPROPERTY() TObjectPtr<USoundWave> WickSound;
	UPROPERTY() TObjectPtr<USoundWave> BrimSound;
	UPROPERTY() TObjectPtr<USoundWave> CapSound;
	UPROPERTY() TObjectPtr<USoundWave> SeatSound;
	FLFPikeMotion Action;
	float Work = 0, Visit = -1, FlameTime = 0;
	int32 LastVisit = INDEX_NONE;
};
