#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"

class AActor;
class USceneComponent;
class UStaticMeshComponent;
class UTextRenderComponent;
class UPointLightComponent;

/** Component tags the shot solver reads. */
namespace LFTags
{
	/** A bullet bounces off this. */
	extern const FName Metal;
	/** A bullet passes through this (and may break it). */
	extern const FName Glass;
}

enum class ELFShape : uint8
{
	Box,
	Cylinder,
	Sphere,
	Cone,
	Plane
};

/** One grey-box shape. Sizes are full extents in centimetres. */
struct FLFShapeParams
{
	ELFShape Shape = ELFShape::Box;
	FVector Center = FVector::ZeroVector;
	FVector Size = FVector(100.0);
	FRotator Rotation = FRotator::ZeroRotator;
	FLinearColor Color = FLinearColor(0.45f, 0.45f, 0.45f);
	FName Tag = NAME_None;
	bool bCollide = true;
	bool bCastShadow = true;
	/** When true, Center and Rotation are relative to the component it is attached to. */
	bool bRelative = false;
};

/**
 * Builds the demo's grey-box world out of engine basic shapes at run time.
 * Nothing here needs a project asset.
 */
namespace LFShapeKit
{
	UStaticMeshComponent* AddShape(AActor* Owner, const FLFShapeParams& Params, USceneComponent* AttachTo = nullptr);

	UStaticMeshComponent* AddBox(AActor* Owner, const FVector& Center, const FVector& Size, const FLinearColor& Color, FName Tag = NAME_None);

	/** Keep the shoulder camera clear of a protruding prop without blocking walking, focus or shots. */
	void GuardCamera(AActor* Owner, const FVector& At, const FVector& HalfExtent);

	/** Flat text standing in the world. Rotation yaw 0 faces +X. */
	UTextRenderComponent* AddText(AActor* Owner, const FString& Text, const FVector& Location, const FRotator& Rotation, float WorldSize, const FColor& Color, USceneComponent* AttachTo = nullptr);

	UPointLightComponent* AddPointLight(AActor* Owner, const FVector& Location, float Intensity, float Radius, const FLinearColor& Color, USceneComponent* AttachTo = nullptr);

	/** Recolours a shape made by AddShape. Also puts back the plain lit look after SetGlow. */
	void SetColor(UStaticMeshComponent* Component, const FLinearColor& Color);

	/**
	 * Makes a shape shine by itself in this colour, whatever light falls on it: a lamp's glass.
	 * Uses the engine's own unlit material. Values over 1 are brighter than white paint in full light.
	 */
	void SetGlow(UStaticMeshComponent* Component, const FLinearColor& Color);
}
