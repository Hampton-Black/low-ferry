#pragma once

#include "CoreMinimal.h"
#include "LFFerrySet.generated.h"

class AActor;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UPostProcessComponent;
class UStaticMeshComponent;
class UTexture2D;
struct FLFNightRecord;
struct FLFShotRecord;
enum class ELFProp : uint8;

/**
 * Visible ferry built over the deck table. Every piece is cosmetic. The town retains
 * the original collision shapes, including the camera stops and the two fight gates.
 * If the kit is missing, the entire old deck stays visible and playable.
 */
USTRUCT()
struct FLFFerrySet
{
	GENERATED_BODY()

	void Build(AActor* Owner);
	bool IsBuilt() const { return Sky != nullptr; }
	void SetSky(bool bNight, bool bIndoors);
	void SetGates(bool bClosed);
	void Refresh(bool bLampOut, bool bWinchTripped);
	void DressBar(const FLFNightRecord& Record);
	UTexture2D* Photograph() const;
	bool MatchesBar(const FLFNightRecord& Record) const;
	UStaticMeshComponent* GetCloth() const { return Cloth; }
	void OnShot(const FLFShotRecord& Shot);
	bool Contact(ELFProp Prop);
	bool BeforeGlass() const { return bGlassPending; }
	void Tick(float Seconds, bool bStill);
	bool Matches(bool bLampOut, bool bWinchTripped, bool bInFight) const;

private:
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Sky;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Basin;
	UPROPERTY() TObjectPtr<UMaterialInterface> Sunset;
	UPROPERTY() TObjectPtr<UMaterialInterface> Night;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Glass;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Bell;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Drum;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> LooseChain;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Latch;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Doors;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Pennant;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Vanes;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Motes;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Print;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Entry;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Bourbon;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Cloth;
	UPROPERTY() TObjectPtr<UMaterialInterface> Family;
	UPROPERTY() TObjectPtr<UMaterialInterface> Pair;
	UPROPERTY() TObjectPtr<UTexture2D> Three;
	UPROPERTY() TObjectPtr<UTexture2D> Two;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Shards;
	UPROPERTY() TObjectPtr<UPostProcessComponent> Breath;
	// Presentation only, cleared when the tracer arrives or the attempt resets.
	bool bGlassPending = false;
	bool bChainPending = false;
	float Wind = 0.0f;
	float Fragments = -1.0f;
	float Ring = -1.0f;
	float Spin = -1.0f;
};
