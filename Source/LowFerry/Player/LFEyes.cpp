#include "Player/LFEyes.h"

#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Rules/LFTuning.h"

namespace LFEyesPrivate
{
	FTransform Reference(const FReferenceSkeleton& Rig, int32 Bone)
	{
		FTransform Result = FTransform::Identity;
		for (int32 I = Bone; I != INDEX_NONE; I = Rig.GetParentIndex(I))
			Result *= Rig.GetRefBonePose()[I];
		return Result;
	}
}

void FLFEyes::Build(UPoseableMeshComponent* Body, const TCHAR* Name)
{
	if (!Body || !Body->GetSkinnedAsset() || FParse::Param(FCommandLine::Get(), TEXT("LFNoGaze"))) return;
	const FReferenceSkeleton& Base = Body->GetSkinnedAsset()->GetRefSkeleton();
	const int32 HeadBone = Base.FindBoneIndex(TEXT("head"));
	if (HeadBone == INDEX_NONE) return;
	const FString Path = FString::Printf(TEXT("/Game/Performance/SK_Gaze_%s.SK_Gaze_%s"), Name, Name);
	USkeletalMesh* Skin = LoadObject<USkeletalMesh>(nullptr, *Path, nullptr, LOAD_NoWarn);
	if (!Skin) return;
	const FReferenceSkeleton& Rig = Skin->GetRefSkeleton();
	const int32 Root = Rig.FindBoneIndex(TEXT("anchor"));
	if (Root == INDEX_NONE) return;
	auto Fit = [&](FSide& Side, const TCHAR* Suffix)
	{
		auto Find = [&](const TCHAR* Stem) { return Rig.FindBoneIndex(*(FString(Stem) + Suffix)); };
		Side = {Find(TEXT("up")), Find(TEXT("down")), Find(TEXT("out")), Find(TEXT("in")), Find(TEXT("eye"))};
		for (int32 Bone : {Side.Up, Side.Down, Side.Out, Side.In, Side.Eye})
			if (Bone == INDEX_NONE || Rig.GetParentIndex(Bone) != Root) return false;
		return true;
	};
	if (!Fit(Right, TEXT("_R")) || !Fit(Left, TEXT("_L"))) return;
	Anchor = LFEyesPrivate::Reference(Rig, Root);
	AActor* Owner = Body->GetOwner();
	Mesh = NewObject<UPoseableMeshComponent>(Owner);
	Owner->AddInstanceComponent(Mesh);
	Mesh->SetupAttachment(Body, TEXT("head"));
	// Vertices were fitted in the same bind frame as this specific character.
	Mesh->SetRelativeTransform(LFEyesPrivate::Reference(Base, HeadBone).Inverse());
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCastShadow(false);
	Mesh->bUseAttachParentBound = true;
	Mesh->SetSkinnedAssetAndUpdate(Skin);
	Mesh->SetHiddenInGame(true);
	Mesh->RegisterComponent();
	Mesh->AddTickPrerequisiteComponent(Body);
	Material = Mesh->CreateDynamicMaterialInstance(0);
	Head = Body;
	if (!FParse::Param(FCommandLine::Get(), TEXT("LFNoBrow")))
	{
		const FString Look = FString::Printf(TEXT("/Game/Performance/M_Act_%s.M_Act_%s"), Name, Name);
		if (auto* Parent = LoadObject<UMaterialInterface>(nullptr, *Look, nullptr, LOAD_NoWarn))
			Features.Reset(UMaterialInstanceDynamic::Create(Parent, GetTransientPackage()));
	}
	Hide();
}

void FLFEyes::Hide()
{
	if (!Mesh || (Mesh->bHiddenInGame && !Mesh->IsComponentTickEnabled())) return;
	Mesh->SetHiddenInGame(true);
	Mesh->SetComponentTickEnabled(false);
	if (Features && Head->GetMaterial(0) == Features.Get()) Head->SetMaterial(0, nullptr);
}

bool FLFEyes::FacesCamera(const FVector& Camera) const
{
	if (!Mesh) return false;
	// The player can turn his head independently of his shoulders. Measure
	// from the actual eyes, in the mesh's bind frame (+Y is forward).
	const FTransform Face = Mesh->GetRelativeTransform() * Head->GetSocketTransform(TEXT("head"));
	const FVector ToCamera = Camera - Face.TransformPosition(Mesh->GetSkinnedAsset()->GetBounds().Origin);
	const double Gate = LFTuning::HeroGazeFromBehind - (Mesh->bHiddenInGame ? 0. : .1);
	return FVector::DotProduct(Face.GetUnitAxis(EAxis::Y), ToCamera.GetSafeNormal()) > Gate;
}

void FLFEyes::Pose(const FSide& Side, const FLFEyePose& Aim, FName Parameter)
{
	auto Move = [&](int32 I, FVector Travel)
	{
		auto& Bone = Mesh->BoneSpaceTransforms[I];
		Bone = Mesh->GetSkinnedAsset()->GetRefSkeleton().GetRefBonePose()[I];
		Bone.AddToTranslation(Anchor.InverseTransformVector(Travel));
	};
	const double Distance = LFTuning::LidTravel * Aim.Closed;
	Move(Side.Up, FVector(0, 0, Distance));
	Move(Side.Down, FVector(0, 0, -Distance));
	Move(Side.Out, FVector(0, Distance, 0));
	Move(Side.In, FVector(0, -Distance, 0));
	// Only the centre of the corneal surface follows the pupil. Both rims stay sewn to the lids.
	Move(Side.Eye, FVector(Aim.Side, 0, -Aim.Down) * (.035 * (1. - Aim.Closed)));
	Material->SetVectorParameterValue(Parameter, FLinearColor(Aim.Side, Aim.Down, Aim.Closed));
}

void FLFEyes::Show(const FLFGaze& Gaze)
{
	if (!Mesh || !Material) return;
	const bool bFirst = Mesh->bHiddenInGame;
	if (bFirst)
	{
#if WITH_EDITOR
		// A cold editor can still be compiling this particular face. Keep the
		// original portrait on screen until both replacements are ready.
		if (Material->GetMaterial()->IsCompiling() || (Features && Features->GetMaterial()->IsCompiling())) return;
#endif
		if (Features) Head->SetMaterial(0, Features.Get());
		Mesh->SetVisibility(true);
		Mesh->SetHiddenInGame(false);
		Mesh->SetComponentTickEnabled(true);
	}
	if (Features)
	{
		// Move the skin and the fitted upper lid together. Supply the last offset
		// separately so the velocity pass also sees the change of expression.
		auto Arc = [&](float Lift, double Side)
		{
			const FVector Delta = Mesh->GetComponentTransform().TransformVector(FVector(Side * .29 * Lift, 0., Lift));
			return FLinearColor(Delta.X, Delta.Y, Delta.Z);
		};
		const FLinearColor R = Arc(Gaze.Right.Brow, -1.), L = Arc(Gaze.Left.Brow, 1.);
		for (auto* Surface : {Features.Get(), Material})
		{
			Surface->SetVectorParameterValue(TEXT("LastR"), bFirst ? R : LastR);
			Surface->SetVectorParameterValue(TEXT("LastL"), bFirst ? L : LastL);
			Surface->SetVectorParameterValue(TEXT("RaiseR"), R);
			Surface->SetVectorParameterValue(TEXT("RaiseL"), L);
		}
		LastR = R;
		LastL = L;
	}
	Pose(Right, Gaze.Right, TEXT("AimR"));
	Pose(Left, Gaze.Left, TEXT("AimL"));
	Mesh->MarkRefreshTransformDirty();
}
