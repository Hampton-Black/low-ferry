#include "World/LFShapeKit.h"

#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace LFTags
{
	const FName Metal(TEXT("Metal"));
	const FName Glass(TEXT("Glass"));
}

namespace
{
	UStaticMesh* LoadShapeMesh(ELFShape Shape)
	{
		switch (Shape)
		{
		case ELFShape::Cylinder: return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		case ELFShape::Sphere:   return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		case ELFShape::Cone:     return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
		case ELFShape::Plane:    return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
		case ELFShape::Box:
		default:                 return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		}
	}

	UMaterialInterface* LoadShapeMaterial()
	{
		return LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}

	/** The engine's unlit material: one colour, sent out as light. */
	UMaterialInterface* LoadGlowMaterial()
	{
		return LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
	}

	/** The shape's own copy of Base, made if it does not have one yet. */
	UMaterialInstanceDynamic* MaterialFrom(UStaticMeshComponent* Component, UMaterialInterface* Base)
	{
		if (!Component || !Base)
		{
			return nullptr;
		}
		UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Component->GetMaterial(0));
		if (!Material || Material->Parent != Base)
		{
			Material = UMaterialInstanceDynamic::Create(Base, Component);
			Component->SetMaterial(0, Material);
		}
		return Material;
	}

	USceneComponent* ResolveParent(AActor* Owner, USceneComponent* AttachTo)
	{
		return AttachTo ? AttachTo : (Owner ? Owner->GetRootComponent() : nullptr);
	}
}

void LFShapeKit::GuardCamera(AActor* Owner, const FVector& At, const FVector& HalfExtent)
{
	UBoxComponent* Guard = NewObject<UBoxComponent>(Owner);
	Guard->SetupAttachment(Owner->GetRootComponent());
	Guard->SetWorldLocation(At);
	Guard->InitBoxExtent(HalfExtent);
	Guard->SetCanEverAffectNavigation(false);
	Guard->SetGenerateOverlapEvents(false);
	Guard->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Guard->SetCollisionResponseToAllChannels(ECR_Ignore);
	Guard->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
	Owner->AddInstanceComponent(Guard);
	Guard->RegisterComponent();
}

UStaticMeshComponent* LFShapeKit::AddShape(AActor* Owner, const FLFShapeParams& Params, USceneComponent* AttachTo)
{
	if (!Owner)
	{
		return nullptr;
	}

	UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(Owner);
	Component->SetMobility(EComponentMobility::Movable);
	Component->SetStaticMesh(LoadShapeMesh(Params.Shape));
	Component->SetCollisionProfileName(Params.bCollide ? TEXT("BlockAllDynamic") : TEXT("NoCollision"));
	Component->SetCastShadow(Params.bCastShadow);
	if (!Params.Tag.IsNone())
	{
		Component->ComponentTags.Add(Params.Tag);
	}

	if (USceneComponent* Parent = ResolveParent(Owner, AttachTo))
	{
		Component->SetupAttachment(Parent);
	}
	Component->RegisterComponent();
	Owner->AddInstanceComponent(Component);

	// Engine basic shapes are 100 cm across with a centred pivot.
	const FVector Scale = Params.Size / 100.0;
	if (Params.bRelative)
	{
		Component->SetRelativeLocationAndRotation(Params.Center, Params.Rotation);
		Component->SetRelativeScale3D(Scale);
	}
	else
	{
		Component->SetWorldLocationAndRotation(Params.Center, Params.Rotation);
		Component->SetWorldScale3D(Scale);
	}

	SetColor(Component, Params.Color);
	return Component;
}

UStaticMeshComponent* LFShapeKit::AddBox(AActor* Owner, const FVector& Center, const FVector& Size, const FLinearColor& Color, FName Tag)
{
	FLFShapeParams Params;
	Params.Shape = ELFShape::Box;
	Params.Center = Center;
	Params.Size = Size;
	Params.Color = Color;
	Params.Tag = Tag;
	return AddShape(Owner, Params);
}

UTextRenderComponent* LFShapeKit::AddText(AActor* Owner, const FString& Text, const FVector& Location, const FRotator& Rotation, float WorldSize, const FColor& Color, USceneComponent* AttachTo)
{
	if (!Owner)
	{
		return nullptr;
	}

	UTextRenderComponent* Component = NewObject<UTextRenderComponent>(Owner);
	if (USceneComponent* Parent = ResolveParent(Owner, AttachTo))
	{
		Component->SetupAttachment(Parent);
	}
	Component->RegisterComponent();
	Owner->AddInstanceComponent(Component);

	Component->SetText(FText::FromString(Text));
	Component->SetWorldSize(WorldSize);
	Component->SetHorizontalAlignment(EHTA_Center);
	Component->SetVerticalAlignment(EVRTA_TextCenter);
	Component->SetTextRenderColor(Color);
	Component->SetWorldLocationAndRotation(Location, Rotation);
	return Component;
}

UPointLightComponent* LFShapeKit::AddPointLight(AActor* Owner, const FVector& Location, float Intensity, float Radius, const FLinearColor& Color, USceneComponent* AttachTo)
{
	if (!Owner)
	{
		return nullptr;
	}

	UPointLightComponent* Component = NewObject<UPointLightComponent>(Owner);
	Component->SetMobility(EComponentMobility::Movable);
	if (USceneComponent* Parent = ResolveParent(Owner, AttachTo))
	{
		Component->SetupAttachment(Parent);
	}
	Component->RegisterComponent();
	Owner->AddInstanceComponent(Component);

	Component->SetWorldLocation(Location);
	Component->SetIntensity(Intensity);
	Component->SetAttenuationRadius(Radius);
	Component->SetLightColor(Color);
	return Component;
}

void LFShapeKit::SetColor(UStaticMeshComponent* Component, const FLinearColor& Color)
{
	if (!Component)
	{
		return;
	}

	UMaterialInstanceDynamic* Material = MaterialFrom(Component, LoadShapeMaterial());
	if (!Material)
	{
		return;
	}
	Material->SetVectorParameterValue(TEXT("Color"), Color);
	Material->SetScalarParameterValue(TEXT("Roughness"), 0.85f);
}

void LFShapeKit::SetGlow(UStaticMeshComponent* Component, const FLinearColor& Color)
{
	if (!Component)
	{
		return;
	}

	UMaterialInstanceDynamic* Material = MaterialFrom(Component, LoadGlowMaterial());
	if (!Material)
	{
		// Without the engine's unlit material the shape is at least painted the right colour.
		SetColor(Component, Color);
		return;
	}
	Material->SetVectorParameterValue(TEXT("Color"), Color);
}
