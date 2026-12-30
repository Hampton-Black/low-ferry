#pragma once

#include "CoreMinimal.h"
#include "LFStreetSet.generated.h"

class AActor;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
struct FLFNightRecord;

/** The public road and the other side of the closet. ALFTown owns the
 * walkable shapes, hinges, interaction points and rotating axles. */
USTRUCT()
struct FLFStreetSet
{
	GENERATED_BODY()

	void Build(AActor* Owner, USceneComponent* TicketHinge, FVector LaundryCentre);
	bool IsBuilt() const { return Population != nullptr; }
	void Refresh(const FLFNightRecord& Night);
	bool Matches(const FLFNightRecord& Night) const;
	/** Fit the two loads owned by this set. The cap and bucket belong to their home sets. */
	UStaticMeshComponent* FitLoad(USceneComponent* Axle, UStaticMeshComponent* Housing, bool bBelt) const;
	void FitControls(USceneComponent* Axle) const;

private:
	UPROPERTY() TMap<FName, TObjectPtr<UStaticMesh>> Kit;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Lock;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Dusk;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Watcher;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Population;

	UStaticMeshComponent* Place(FName Key, USceneComponent* Parent, FVector Local) const;
	UStaticMesh* PaintedCount(int32 Residents) const;
};
