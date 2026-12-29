#include "World/LFFamilyPose.h"

#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "LowFerry.h"
#include "Misc/App.h"
#include "Player/LFRevolver.h"
#include "Rules/LFFightSim.h"
#include "Rules/LFNightRecord.h"
#include "Rules/LFTuning.h"
#include "World/LFTelegraphSet.h"
#include "World/LFWellSet.h"

namespace LFFamilyPosePrivate
{
	const FTransform MeshToFeet(FRotator(0, -90, 0));

	void Attach(UPrimitiveComponent* Part, USceneComponent* Parent)
	{
		Part->SetupAttachment(Parent);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		Part->GetOwner()->AddInstanceComponent(Part);
	}

	UStaticMeshComponent* Metal(USceneComponent* Parent, const TCHAR* Name, const FVector& Offset)
	{
		const FString Path = FString::Printf(TEXT("/Game/Gunslinger/Revolver/SM_%s.SM_%s"), Name, Name);
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Mesh) return nullptr;
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Parent->GetOwner());
		Attach(Part, Parent);
		Part->SetStaticMesh(Mesh);
		Part->SetRelativeLocation(Offset);
		Part->RegisterComponent();
		return Part;
	}
}

bool FLFFamilyPose::Build(USceneComponent* Root, ELFFamilyRole InRole, double Height, bool bFighter)
{
	using namespace LFFamilyPosePrivate;
	Role = InRole;
	const TCHAR* Name;
	switch (Role)
	{
	case ELFFamilyRole::Bray: Name = TEXT("Bray"); break;
	case ELFFamilyRole::Nat: Name = TEXT("Nat"); break;
	case ELFFamilyRole::Teague: Name = TEXT("Teague"); break;
	case ELFFamilyRole::Ines: Name = TEXT("Ines"); break;
	case ELFFamilyRole::Wick: Name = TEXT("Wick"); break;
	case ELFFamilyRole::Tobiah: Name = TEXT("Tobiah"); break;
	case ELFFamilyRole::Jubal: Name = TEXT("Jubal"); break;
	default: return false;
	}
	const FString Path = FString::Printf(TEXT("/Game/Family/SK_%s.SK_%s"), Name, Name);
	USkeletalMesh* Skin = LoadObject<USkeletalMesh>(nullptr, *Path, nullptr, LOAD_NoWarn);
	if (!Skin) return false;
	const FReferenceSkeleton& Rig = Skin->GetRefSkeleton();
	FLFBodyClip Locomotion[20];
	if (!FLFBodyClip::Load(Rig, TEXT("Haldane.lfm"), MakeArrayView(Locomotion))) return false;
	Idle = MoveTemp(Locomotion[0]);
	if (bFighter)
	{
		FLFBodyClip Movement[21];
		if (!FLFBodyClip::Load(Rig, TEXT("Traversal.lfm"), MakeArrayView(Movement))) return false;
		Crouch = MoveTemp(Movement[0]);
		Run = MoveTemp(Locomotion[9]);
		Grip = MoveTemp(Locomotion[17].Pose);
		if (Grip.Num() != Rig.GetNum()) return false;
	}
	Rest = Rig.GetRefBonePose();
	Pose.SetNum(Rest.Num());
	auto Index = [&Rig](const TCHAR* BoneName) { return Rig.FindBoneIndex(BoneName); };
	Head = Index(TEXT("head"));
	Neck = Index(TEXT("neck_01"));
	Back = Index(TEXT("spine_03"));
	Chest = Index(TEXT("spine_05"));
	Arms[0] = {Index(TEXT("upperarm_l")), Index(TEXT("lowerarm_l")), Index(TEXT("hand_l"))};
	Arms[1] = {Index(TEXT("upperarm_r")), Index(TEXT("lowerarm_r")), Index(TEXT("hand_r"))};
	Legs[0] = {Index(TEXT("thigh_l")), Index(TEXT("calf_l")), Index(TEXT("foot_l"))};
	Legs[1] = {Index(TEXT("thigh_r")), Index(TEXT("calf_r")), Index(TEXT("foot_r"))};
	for (int32 I = 0; I < Rig.GetNum(); ++I)
	{
		Parent.Add(Rig.GetParentIndex(I));
		if (Parent[I] == Arms[1].End || Fingers.Contains(Parent[I])) Fingers.Add(I);
	}
	if (!bFighter && (Role == ELFFamilyRole::Jubal || Role == ELFFamilyRole::Tobiah))
	{
		const TCHAR* Hand = Role == ELFFamilyRole::Jubal ? TEXT("l") : TEXT("r");
		for (const TCHAR* Digit : {TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky")})
		{
			for (int32 J = 1; J <= 3; ++J)
			{
				HandleFingers.Add(Index(*FString::Printf(TEXT("%s_0%d_%s"), Digit, J, Hand)));
			}
		}
	}
	Scale = Height / 187.0;
	Time = Role == ELFFamilyRole::Nat ? 4.9 : Role == ELFFamilyRole::Teague ? 2.7 : Role == ELFFamilyRole::Wick ? 1.5 : .43;
	if (Role == ELFFamilyRole::Jubal) Time = 3.3;
	Body = NewObject<UPoseableMeshComponent>(Root->GetOwner());
	Attach(Body, Root);
	Body->SetRelativeScale3D(FVector(Scale));
	Body->SetRelativeRotation(MeshToFeet.GetRotation());
	Body->SetSkinnedAssetAndUpdate(Skin);
	Body->RegisterComponent();
	// The town or fight director writes the new pose before the mesh consumes it.
	Body->AddTickPrerequisiteActor(Root->GetOwner());
	if (bFighter)
	{
		Revolver = Metal(Root, TEXT("Revolver"), FVector::ZeroVector);
		if (Revolver)
		{
			Metal(Revolver, TEXT("Cylinder"), LFRevolver::Cylinder);
			Metal(Revolver, TEXT("Hammer"), LFRevolver::Hammer);
			Metal(Revolver, TEXT("Trigger"), LFRevolver::Trigger);
		}
	}
	UE_LOG(LogLowFerry, Display, TEXT("%s: %d bones, %d LODs, %.0f cm on %s"), Name, Rig.GetNum(), Skin->GetLODNum(), Height, bFighter ? TEXT("deck") : TEXT("street"));
	return true;
}

FVector FLFFamilyPose::Bone(FName Name) const
{
	return Body ? Body->GetSocketLocation(Name) : FVector::ZeroVector;
}

FVector FLFFamilyPose::ShotOrigin(const FVector& Fallback) const
{
	return Revolver && IsPresent() && !Revolver->bHiddenInGame
		? Revolver->GetComponentTransform().TransformPosition(LFRevolver::Bore) : Fallback;
}

bool FLFFamilyPose::IsPresent() const
{
	return Body && Body->IsVisible() && Body->GetAttachParent()->IsVisible();
}

void FLFFamilyPose::BeginPose(float Seconds)
{
	Time += Seconds;
	Local = Rest;
	Idle.Sample(float(Time * 30 / Idle.Pelvis.Num()), 1.f, Local);
}

void FLFFamilyPose::Rebuild()
{
	for (int32 I = 0; I < Local.Num(); ++I)
	{
		Pose[I] = Local[I] * (Parent[I] < 0 ? LFFamilyPosePrivate::MeshToFeet : Pose[Parent[I]]);
	}
}

void FLFFamilyPose::Turn(int32 Index, FRotator Angles)
{
	const FQuat ParentQ = Pose[Parent[Index]].GetRotation();
	Local[Index].SetRotation(ParentQ.Inverse() * Angles.Quaternion() * Pose[Index].GetRotation());
	Rebuild();
}

void FLFFamilyPose::LookAt(double Yaw, double Pitch, float Seconds)
{
	const double Ease = bFirst ? 1.0 : 1.0 - FMath::Exp(-6.4 * Seconds);
	LookYaw += (FMath::Clamp(Yaw, -53., 53.) - LookYaw) * Ease;
	LookPitch += (FMath::Clamp(Pitch, -32., 33.) - LookPitch) * Ease;
	Turn(Neck, FRotator(LookPitch * .37, LookYaw * .41, 0));
	Turn(Head, FRotator(LookPitch * .63, LookYaw * .59, 1.8 * FMath::Sin(Time * .82)));
}

FVector FLFFamilyPose::Arm(int32 Side, const FVector& To, const FVector& Pole, const FQuat& Palm)
{
	const FLimb& Limb = Arms[Side];
	const double Sign = Side ? 1. : -1.;
	const FVector Shoulder = Pose[Limb.A].GetLocation();
	const double A = Local[Limb.B].GetTranslation().Length();
	const double B = Local[Limb.End].GetTranslation().Length();
	const FVector Delta = To - Shoulder;
	const FVector Along = Delta.GetSafeNormal();
	const double D = FMath::Clamp(Delta.Length(), FMath::Abs(A - B) + .5, A + B - .35);
	const double Projection = (A * A + D * D - B * B) / (2 * D);
	const FVector Out = FVector::VectorPlaneProject(Pole, Along).GetSafeNormal();
	const FVector Elbow = Shoulder + Along * Projection + Out * FMath::Sqrt(FMath::Max(0., A * A - Projection * Projection));
	const FVector Wrist = Shoulder + Along * D;
	const FVector Normal = FVector::CrossProduct(Elbow - Shoulder, Wrist - Elbow).GetSafeNormal();
	const FQuat Upper = FRotationMatrix::MakeFromXZ((Shoulder - Elbow) * Sign, Normal).ToQuat();
	const FQuat Lower = FRotationMatrix::MakeFromXZ((Elbow - Wrist) * Sign, Normal).ToQuat();
	Local[Limb.A].SetRotation(Pose[Parent[Limb.A]].GetRotation().Inverse() * Upper);
	Local[Limb.B].SetRotation(Upper.Inverse() * Lower);
	Local[Limb.End].SetRotation(Lower.Inverse() * Palm);
	return Wrist;
}

void FLFFamilyPose::PlantHand(int32 Side, const FVector& Wrist, const FVector& Along, double ElbowOut)
{
	const double Sign = Side ? 1. : -1.;
	const FQuat Palm = FRotationMatrix::MakeFromXY(Along * -Sign, FVector::DownVector * Sign).ToQuat();
	Arm(Side, Wrist / Scale, FVector(-.84, Sign * ElbowOut, -1.34), Palm);
	// Relax the whole open hand, including the thumb. The idle clip curls the last two fingers.
	for (int32 I = Arms[Side].End + 1; I < Local.Num(); ++I)
	{
		int32 Ancestor = Parent[I];
		while (Ancestor > Arms[Side].End) Ancestor = Parent[Ancestor];
		if (Ancestor == Arms[Side].End) Local[I] = Rest[I];
	}
}

void FLFFamilyPose::Finish()
{
	// Let the mesh tick flip the bone buffers once. An immediate refresh here and
	// another in the component tick would replace the previous pose with this one.
	Body->BoneSpaceTransforms = Local;
	Body->MarkRefreshTransformDirty();
	bFirst = false;
}

void FLFFamilyPose::Sit()
{
	// Preserve the seated boy's own hip height. Breathe above the seat and let the
	// boots pendulate from the knees, instead of lowering a standing adult.
	Local[1].SetTranslation(FVector(0, -.63, 67.7 / Scale));
	Local[1].SetRotation(Rest[1].GetRotation());
	Rebuild();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const double S = Side ? 1 : -1;
		const FLimb& L = Legs[Side];
		const FQuat Sole = Pose[L.End].GetRotation();
		const auto Point = [this](int32 Joint, int32 Child, FVector Aim)
		{
			const FVector Vector = Pose[Child].GetLocation() - Pose[Joint].GetLocation();
			const FQuat TurnTo = FQuat::FindBetweenNormals(Vector.GetSafeNormal(), Aim.GetSafeNormal());
			Local[Joint].SetRotation(Pose[Parent[Joint]].GetRotation().Inverse() * TurnTo * Pose[Joint].GetRotation());
			Rebuild();
		};
		const double Kick = -.15 + .31 * FMath::Sin(Work * 3.15 + S * 1.46);
		Point(L.A, L.B, FVector(1, S * .23, -.055));
		Point(L.B, L.End, FVector(Kick, -S * .08, -1));
		Local[L.End].SetRotation(Pose[L.B].GetRotation().Inverse() * FRotator(-17 + Kick * 22, 6 * S, 0).Quaternion() * Sole);
	}
	Turn(Back, FRotator(-6, -3, 0));
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const double S = Side ? 1 : -1;
		PlantHand(Side, FVector(13.4, S * 10.8, 79.1 + .17 * FMath::Sin(Time * 1.84)), FVector(1, -.17 * S, -.034));
	}
}

bool FLFFamilyPose::BeginCounter(float Seconds, const FVector& Guest, bool bSpeaking, bool& bNear)
{
	// Ask for the face maps on approach, even if the man has yet to appear.
	// The request expires on its own after the player leaves.
	const double Now = FApp::GetCurrentTime();
	if (Now >= NextDetailRequest && Guest.SizeSquared2D() < FMath::Square(LFTuning::FaceDetailReach))
	{
		Body->PrestreamTextures(LFTuning::FaceDetailSeconds, false);
		NextDetailRequest = Now + LFTuning::FaceDetailSeconds * 0.5;
	}
	if (!IsPresent()) return false;
	BeginPose(Seconds);
	Rebuild();
	bNear = Guest.SizeSquared2D() < FMath::Square(LFTuning::PortraitReach)
		&& Guest.X > -LFTuning::PortraitRearMargin;
	// Have the existing nearest mesh ready before the camera jumps to the face.
	// SetForcedLOD is one based, with zero returning control to screen size.
	const int32 Detail = bNear || bSpeaking ? 1 : 0;
	if (Body->GetForcedLOD() != Detail) Body->SetForcedLOD(Detail);
	Lean = FMath::FInterpTo(Lean, bSpeaking ? 1.f : 0.f, Seconds, 7.f);
	return true;
}

void FLFFamilyPose::AtBar(float Seconds, const FVector& Player, const FLFNightRecord& Night, bool bSpeaking, UStaticMeshComponent* Cloth)
{
	if (!Body) return;
	const FTransform& Facing = Body->GetAttachParent()->GetComponentTransform();
	const FVector Guest = Facing.InverseTransformPosition(Player);
	bool bNear;
	if (!BeginCounter(Seconds, Guest, bSpeaking, bNear)) return;
	const FRotator Eyes = (Guest - Pose[Head].GetLocation() * Scale).Rotation();
	const bool bHere = Night.IsHere(ELFMan::Teague);
	const bool bReturned = Night.IsReturned(ELFMan::Teague);
	const bool bGone = Night.IsForgotten(ELFMan::Teague);
	double Yaw = Eyes.Yaw;
	double Pitch = Eyes.Pitch;
	const double Breath = FMath::Sin(Time * 1.46);
	const double Glance = FMath::SmoothStep(.27, .77, FMath::Sin(Time * .75));
	// Pause at a word rather than sliding the rag away from a planted hand.
	if (Role == ELFFamilyRole::Bray)
	{
		Work += Seconds * (1 - Lean);
		const double Pass = (.76 + .24 * FMath::Sin(.75 * Work)) * FMath::Sin(Work * 1.65);
		Turn(Back, FRotator(-9 + Lean * 5, 6.5 * Pass, -3 + 1.6 * Pass));
		const FVector Wipe(41.5 + 2.4 * FMath::Sin(Work * 1.46), 19.1 + 13.4 * Pass, 114.94);
		PlantHand(1, Wipe, FVector(1, -.13, .058));
		PlantHand(0, FVector(38, -24.5, 113.26), FVector(1, .25, .05));
		if (Cloth)
		{
			Cloth->SetWorldLocationAndRotation(Facing.TransformPosition(Wipe + FVector(9, -1.6, -6.68)), FRotator(0, Pass * 9, 0));
		}
		if (!bSpeaking && !bNear)
		{
			Yaw = 12 + Glance * 24;
			Pitch = -22 + 18 * Glance;
		}
		else Pitch += 8;
		Yaw = FMath::Lerp(Yaw, 6.5, double(Lean));
		Pitch = FMath::Lerp(Pitch, 3.5, double(Lean));
	}
	else if (Role == ELFFamilyRole::Nat)
	{
		Work += Seconds * (bGone ? .13 : bHere ? .58 : 1.) * (1. - .7 * Lean);
		Sit();
		const FRotator SeatedEyes = (Guest - Pose[Head].GetLocation() * Scale).Rotation();
		Yaw = SeatedEyes.Yaw;
		Pitch = SeatedEyes.Pitch + 6;
		Yaw = FMath::Lerp(Yaw, -7., double(Lean));
		Pitch = FMath::Lerp(Pitch, 8., double(Lean));
		if (!bSpeaking && !bNear)
		{
			Yaw = bHere ? -44 + Glance * 50 : 14 * Breath;
			Pitch = bGone ? -19 : 6 + 12 * Glance;
		}
	}
	else
	{
		// A surrender brings both palms to the wood. A return leaves one hand
		// close to his belt and his glass untouched while he watches the door.
		Turn(Back, FRotator(bReturned ? -2.5 : -11., bReturned ? -10 + 11 * Glance : 3., 0));
		PlantHand(0, FVector(39, -26, 113.92), FVector(1, .12, .102));
		if (!bReturned) PlantHand(1, FVector(41, 27, 113.63), FVector(1, -.2, .082));
		if (!bSpeaking && (bReturned || !bNear))
		{
			Yaw = bReturned ? -17.5 + Glance * 60 : 37 * Glance;
			Pitch = bReturned ? -4 - Glance * 12 : -8;
		}
		else Pitch += bReturned ? 2 : 10;
		Yaw = FMath::Lerp(Yaw, bReturned ? 0. : -10., double(Lean));
	}
	LookAt(Yaw, Pitch + Lean * FMath::Sin(Time * 5.3) * 2.1, Seconds);
	Finish();
}

void FLFFamilyPose::AtOffice(float Seconds, const FVector& Player, const FLFNightRecord& Night, bool bSpeaking, const FLFDeskMotion& Desk)
{
	if (!Body) return;
	const FVector Guest = Body->GetAttachParent()->GetComponentTransform().InverseTransformPosition(Player);
	bool bNear;
	if (!BeginCounter(Seconds, Guest, bSpeaking, bNear)) return;

	const bool bReturned = Night.IsReturned(ELFMan::Marrow);
	const bool bAtCounter = Night.IsHere(ELFMan::Marrow);
	const FRotator Eyes = (Guest - Pose[Head].GetLocation() * Scale).Rotation();
	const double Glance = FMath::SmoothStep(.41, .93, FMath::Sin(Time * .88));
	double Yaw, Pitch;
	if (Role == ELFFamilyRole::Ines)
	{
		// Press with the right hand while the left draws the loose pages square.
		const double Align = Desk.Square, Press = Desk.Press;
		Turn(Back, FRotator(-8 + 6 * Lean, 3.5 - Align * 8, -2 + Align * 2));
		// Lift first, clear the edge, then let her wrist fall beside her waistcoat.
		Withdraw = FMath::FInterpConstantTo(Withdraw, bSpeaking || Night.DoorsOpen() ? 1.f : 0.f, Seconds, 2.05f);
		const double Pull = FMath::SmoothStep(0., .65, double(Withdraw));
		const double Drop = FMath::SmoothStep(.43, 1., double(Withdraw));
		const double Lift = 124.04 - 1.27 * Press + 5.25 * FMath::Sin(PI * Pull) - 33.7 * Drop;
		const FVector Along = FMath::Lerp(FVector(1, -.25, .084), FVector(.16, -.02, -1), Drop);
		PlantHand(1, FVector(37.55 - 27.6 * Pull, 26.25 - 3.1 * Drop, Lift), Along, 1.35);
		PlantHand(0, FVector(44.8 + 2.3 * Align, -25 + 2.85 * Align, 117.04), FVector(1, .12 - Align * .09, .04), 1.02);
		const bool bMeet = bNear && Guest.X > 0 && (bSpeaking || Glance > .6);
		Yaw = bMeet ? Eyes.Yaw : bAtCounter && !bReturned ? 36 + 9 * Glance : 11 - 32 * Align;
		Pitch = bMeet ? Eyes.Pitch + 6 : bAtCounter && !bReturned ? 5 : -24 + 6 * Glance;
		Yaw = FMath::Lerp(Yaw, 6., double(Lean));
		Pitch = FMath::Lerp(Pitch, 3.5, double(Lean));
	}
	else
	{
		// The same boots in the same place. Before a return he's asking her the rate.
		// Afterwards he leaves the pen alone and follows the caller along the counter.
		const bool bWatch = bReturned && Guest.X > -12 && Guest.SizeSquared2D() < FMath::Square(600.);
		const double Twist = (1 - Lean) * (bReturned ? (bWatch ? FMath::Clamp(Eyes.Yaw * .31, -18., 18.) : -3.) : -23.);
		Turn(Back, FRotator(bReturned ? -3 : -10, Twist, bReturned ? 1. : -3.));
		PlantHand(0, FVector(40, -24, 114.03), FVector(1, .17, .06));
		if (!bReturned) PlantHand(1, FVector(35, 24, 114.1), FVector(1, -.32, .07));
		Yaw = bReturned ? (bWatch ? Eyes.Yaw - Twist : -12 + Glance * 18) : -44. + 22 * Glance;
		Pitch = bReturned ? (bWatch ? Eyes.Pitch + 1.5 : -3.) : 2. - Glance * 16;
		Yaw = FMath::Lerp(Yaw, -9., double(Lean));
		Pitch = FMath::Lerp(Pitch, bReturned ? -2. : 6., double(Lean));
	}
	LookAt(Yaw, Pitch + Lean * FMath::Sin(Time * 4.35) * 1.47, Seconds);
	Finish();
}

void FLFFamilyPose::AtWell(float Seconds, const FVector& Player, const FLFNightRecord& Night, bool bSpeaking, const FLFWellMotion* Draw)
{
	if (!Body) return;
	const FTransform& Feet = Body->GetAttachParent()->GetComponentTransform();
	const FVector Guest = Feet.InverseTransformPosition(Player);
	bool bNear;
	if (!BeginCounter(Seconds, Guest, bSpeaking, bNear)) return;

	const bool bOldMan = Role == ELFFamilyRole::Tobiah;
	const FRotator Eyes = (Guest - Pose[Head].GetLocation() * Scale).Rotation();
	const double Beat = FMath::SmoothStep(.38, .95, FMath::Sin(Time * .83));
	double Yaw = 0, Pitch = 0;
	if (bOldMan)
	{
		// Settle into the stick. His free hand turns out towards the buckets as he tells the secret.
		const double Explain = Lean * (.52 + .48 * FMath::Sin(Time * 2.64));
		Turn(Back, FRotator(-8 + Lean * 3, -7 - 6 * Beat, 4.2));
		Turn(Chest, FRotator(-2.6, Explain * -7, -1.8));
		if (Draw) PlantHand(1, FVector(22.6, 28, 98.5), FVector(1, .07, -.08), 1.32);
		PlantHand(0, FVector(14 + Explain * 15, -24 - 13 * Explain, 87 + 26 * Explain), FVector(.19, -.21 - Explain, -1 + 1.19 * Explain), .74);
		const bool bListen = bNear && Guest.X > 0 && Beat < .72;
		Yaw = bListen ? Eyes.Yaw + 6. : (Night.IsHere(ELFMan::Reese) ? -47. : -29.) + 28. * Beat;
		Pitch = bListen ? Eyes.Pitch + 11 : Night.IsHere(ELFMan::Reese) ? 12. : -11. + Beat * 18.;
		Yaw = FMath::Lerp(Yaw, 15., double(Lean));
		Pitch = FMath::Lerp(Pitch, 12., double(Lean));
	}
	else if (Draw)
	{
		// Push the shoulder through the far part of the circle. Both soles stay on the ground.
		const FVector Handle = Feet.InverseTransformPosition(Draw->Grip());
		const double Reach = FMath::SmoothStep(28., 58., Handle.X);
		const double Watch = (1. - Lean) * Draw->Watch;
		const double Twist = -7 + Reach * 9 + 13 * Watch;
		Turn(Back, FRotator(-4.5 - Reach * 6 + 3 * Lean, Twist, -2.8));
		Turn(Chest, FRotator(-2. + 4. * Watch, 4. * Watch, -1.));
		PlantHand(0, Handle + FVector(-7.6, .35, 6.1), FVector(1, .01, -.075), 1.14);
		// A returned Jubal looks past Haldane up the road, then drops his gaze even in conversation.
		const bool bReturned = Night.IsReturned(ELFMan::Reese);
		const double Road = bNear && Guest.X > -8 ? FMath::Clamp(Eyes.Yaw + 16., 22., 58.) : 55.;
		Yaw = FMath::Lerp(-28. + 11. * Beat, Road, Watch) - Twist;
		Pitch = FMath::Lerp(-17. + 7. * Beat + 4. * Reach, 9., Watch);
		Yaw = FMath::Lerp(Yaw, bReturned ? -8. : 15., double(Lean));
		Pitch = FMath::Lerp(Pitch, bReturned ? -13. : 5., double(Lean));
	}
	if (Draw)
	{
		// Close all four fingers over the wood. Leave the thumb on the near side.
		for (int32 I = 0; I < HandleFingers.Num(); ++I)
		{
			const int32 Joint = HandleFingers[I];
			if (Joint == INDEX_NONE) continue;
			const double Arc = I % 3 == 0 ? 14. : I % 3 == 1 ? 28. : 13.;
			const FQuat Curl(FVector::UpVector, FMath::DegreesToRadians(-Arc * (bOldMan ? .63 : 1.)));
			Local[Joint].SetRotation(Local[Joint].GetRotation() * Curl);
		}
	}
	LookAt(Yaw, Pitch + Lean * FMath::Sin(Time * 3.3) * 1.8, Seconds);
	Finish();
}

void FLFFamilyPose::OnDeck(float Seconds, const FLFManSim& Man, const FVector& Player, bool bDrawing)
{
	using namespace LFFamilyPosePrivate;
	if (!IsPresent() || (Seconds <= 0 && !bFirst)) return;
	const bool bDown = Man.State == ELFManState::Down;
	const bool bLeaving = Man.State == ELFManState::Leaving;
	const bool bAiming = Man.State == ELFManState::LeanedOut;
	const bool bNew = bFirst;
	const auto Ease = [bNew, Seconds](float A, bool bTarget, float Rate)
	{
		return bNew ? float(bTarget) : FMath::FInterpConstantTo(A, bTarget ? 1.f : 0.f, Seconds, Rate);
	};
	SitLow = Ease(SitLow, Man.IsCrouched(), 6.7f);
	Stride = Ease(Stride, Man.bMoving, 7.2f);
	const bool bWickAiming = Role == ELFFamilyRole::Wick && bAiming;
	Lean = bWickAiming
		? 1.f - FMath::SmoothStep(0.f, LFTuning::WickRaiseSeconds, LFTuning::LeanSeconds - Man.TimeLeft)
		: Ease(Lean, bDrawing, 8.5f);
	Collapse = Ease(Collapse, bDown, bDown ? 2.86f : 30.f);
	BeginPose(bDown ? 0 : Seconds);
	if (Man.bMoving)
	{
		Step = FMath::Frac(Step + LFTuning::ManRunSpeed * Seconds / (4.0 * FMath::Max(1.f, Run.Stride) * Scale));
	}
	Run.Sample(float(Step), Stride, Local);
	Crouch.Sample(float(Time * 30 / Crouch.Pelvis.Num()), SitLow, Local);
	// Turn his gun shoulder back toward the telegraph target. Keep the feet, arm
	// length and muzzle attached through the turn, even on a very slow breath.
	Rebuild();
	const FTransform& Facing = Body->GetAttachParent()->GetComponentTransform();
	const FVector Target = Facing.InverseTransformPosition(Player);
	const FVector Mark = Facing.InverseTransformPosition(LFDeck::DrawingHand(Man.Feet)) / Scale;
	const double Swing = FMath::Clamp(FRotator::NormalizeAxis(Mark.Rotation().Yaw - 90.), 15., 115.);
	Turn(Back, FRotator(-6 * SitLow + 5 * Lean, Swing * .62 * Lean - 8 * bAiming, -13 * Lean));
	Turn(Chest, FRotator(0, Swing * .21 * Lean, -5 * Lean));
	LookAt(-Swing * Lean * .62, 9 * SitLow - 8 * Stride, Seconds);
	const float Fall = FMath::SmoothStep(0.f, 1.f, Collapse);
	if (Fall > 0)
	{
		// Curl one leg and roll the weight onto his shoulder. Do not move the rules body.
		Turn(Legs[0].A, FRotator(26 * Fall, 13 * Fall, 0));
		Turn(Legs[0].B, FRotator(-54 * Fall, 0, 0));
		Turn(Back, FRotator(-16 * Fall, 0, 16 * Fall));
		const FQuat Roll = FRotator(83 * Fall, -24 * Fall, -42 * Fall).Quaternion();
		const FVector Hip = Pose[1].GetLocation();
		const FVector To = FMath::Lerp(Hip, FVector(-9, -3, 18.5), double(Fall));
		const FTransform Lie(Roll, To - Roll.RotateVector(Hip));
		Local[0] = MeshToFeet * Lie * MeshToFeet.Inverse();
	}
	if (Revolver)
	{
		const bool bGun = Man.bArmed && !bDown && !bLeaving;
		Revolver->SetHiddenInGame(!bGun, true);
		if (bGun)
		{
			const FVector Shoulder = Pose[Arms[1].A].GetLocation();
			FTransform Gun(FRotator(-54, 0, 8), Shoulder + FVector(22, 12, -26));
			if (bAiming)
			{
				// The previous frame's barrel is where the director starts the shot.
				// Follow his own clock so the kick slows down in Stillness.
				const float Since = LFTuning::LeanSeconds - Man.TimeLeft - LFTuning::LeanFireAt;
				// The sim also consumes the beat when Wick holds his fire.
				const bool bFired = Man.bFiredThisLean && !bWickAiming;
				const float T = bFired ? FMath::Clamp(Since / LFTuning::RecoilSeconds, 0.f, 1.f) : 0.f;
				const float Kick = FMath::SmoothStep(0.f, .19f, T) * (1.f - FMath::SmoothStep(.19f, 1.f, T));
				const FRotator Aim = (Target / Scale - Shoulder).Rotation();
				const FRotator Lift = Aim + FRotator(16 * Kick, 1.5 * Kick, -4 * Kick);
				const FTransform Sighted(Lift, Shoulder + Aim.Vector() * (61 - 5 * Kick) + FVector(0, -5, 2.8 + 6 * Kick));
				// Let the barrel drop back toward his chest before he ducks.
				if (bWickAiming) Gun.BlendWith(Sighted, FMath::SmoothStep(0.f, LFTuning::WickLowerSeconds, Man.TimeLeft));
				else Gun = Sighted;
			}
			if (Lean > 0)
			{
				const FTransform Draw(FRotator(-68, 42, 9), Mark);
				Gun.BlendWith(Draw, Lean);
			}
			const FTransform Wrist = LFRevolver::WristInGrip * Gun;
			const FVector Held = Arm(1, Wrist.GetLocation(), FVector(-.73, 1.39, -.72), Wrist.GetRotation());
			Gun.AddToTranslation(Held - Wrist.GetLocation());
			for (int32 I : Fingers) Local[I].SetRotation(FQuat(Grip[I]));
			Revolver->SetRelativeLocationAndRotation(Gun.GetLocation() * Scale, Gun.GetRotation());
			Revolver->SetRelativeScale3D(FVector(Scale));
		}
	}
	Finish();
}
