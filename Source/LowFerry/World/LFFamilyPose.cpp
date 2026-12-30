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
#include "World/LFPikeHouse.h"

namespace LFFamilyPosePrivate
{
	const FTransform MeshToFeet(FRotator(0, -90, 0));

	FQuat PalmFrame(int32 Side, const FVector& Along, double Roll)
	{
		const double Sign = Side ? 1. : -1.;
		return FQuat(Along.GetSafeNormal(), FMath::DegreesToRadians(Roll))
			* FRotationMatrix::MakeFromXY(Along * -Sign, FVector::DownVector * Sign).ToQuat();
	}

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
	case ELFFamilyRole::Hester: Name = TEXT("Hester"); break;
	case ELFFamilyRole::Odell: Name = TEXT("Odell"); break;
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
	auto CacheFingers = [&](const TCHAR* Hand)
	{
		for (const TCHAR* Digit : {TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky")})
		{
			for (int32 J = 1; J <= 3; ++J)
			{
				HandleFingers.Add(Index(*FString::Printf(TEXT("%s_0%d_%s"), Digit, J, Hand)));
			}
		}
	};
	if (!bFighter)
	{
		if (Role == ELFFamilyRole::Jubal || Role == ELFFamilyRole::Tobiah)
			CacheFingers(Role == ELFFamilyRole::Jubal ? TEXT("l") : TEXT("r"));
		if (Role == ELFFamilyRole::Odell || Role == ELFFamilyRole::Hester)
		{
			CacheFingers(TEXT("l"));
			CacheFingers(TEXT("r"));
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
	EyeRig.Build(Body, Name);
	if (Role == ELFFamilyRole::Odell)
	{
		if (UStaticMesh* Cloth = FLFPikeHouse::CapMesh())
		{
			Cap = NewObject<UStaticMeshComponent>(Root->GetOwner());
			Attach(Cap, Root);
			Cap->SetStaticMesh(Cloth);
			Cap->RegisterComponent();
			// Fit to the hairline in the common import frame, then follow the skull
			// from this frame's pose, not a socket from the preceding frame.
			Local = Rest;
			Rebuild();
			CapOnHead = FTransform(FRotator(5,0,0),FVector(1.42,-.18,177.2)).GetRelativeTransform(Pose[Head]);
			Cap->SetRelativeScale3D(Scale * FVector(1.14,1.12,1.04));
			PlaceCap(WornCap());
		}
	}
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
	return Revolver && IsPresent() && !GunFall.IsSet() && !Revolver->bHiddenInGame
		? Revolver->GetComponentTransform().TransformPosition(LFRevolver::Bore) : Fallback;
}

bool FLFFamilyPose::IsPresent() const
{
	return Body && Body->IsVisible() && Body->GetAttachParent()->IsVisible();
}

void FLFFamilyPose::LeaveFrame()
{
	EyeRig.Hide();
	bGazeActive = false;
	Attention = {};
	bFirst = true;
	Lean = 0;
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
	const double GoalYaw = FMath::Clamp(Yaw, -53., 53.);
	const double GoalPitch = FMath::Clamp(Pitch, -32., 33.);
	if (bGazeActive)
	{
		// The eyes acquire the target before the neck finishes its slower turn.
		EyeRig.Show(Attention.Look(Expression, bFirst ? 0.f : float(GoalYaw - LookYaw),
			bFirst ? 0.f : float(GoalPitch - LookPitch)));
	}
	const double Ease = bFirst ? 1.0 : 1.0 - FMath::Exp(-6.4 * Seconds);
	LookYaw += (GoalYaw - LookYaw) * Ease;
	LookPitch += (GoalPitch - LookPitch) * Ease;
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

void FLFFamilyPose::PlantHand(int32 Side, const FVector& Wrist, const FVector& Along, double ElbowOut, double Roll)
{
	PlantPalm(Side, Wrist, LFFamilyPosePrivate::PalmFrame(Side, Along, Roll), ElbowOut);
}

void FLFFamilyPose::PlantPalm(int32 Side, const FVector& Wrist, const FQuat& Palm, double ElbowOut)
{
	Arm(Side, Wrist / Scale, FVector(-.84, Side ? ElbowOut : -ElbowOut, -1.34), Palm);
	// Relax the whole open hand, including the thumb. The idle clip curls the last two fingers.
	for (int32 I = Arms[Side].End + 1; I < Local.Num(); ++I)
	{
		int32 Ancestor = Parent[I];
		while (Ancestor > Arms[Side].End) Ancestor = Parent[Ancestor];
		if (Ancestor == Arms[Side].End) Local[I] = Rest[I];
	}
}

void FLFFamilyPose::CurlFingers(int32 First, double Amount)
{
	// The thumb stays on the other side of the grip.
	for (int32 I = 0; I < 12; ++I)
	{
		const int32 Joint = HandleFingers[First + I];
		if (Joint == INDEX_NONE) continue;
		const double Arc = I % 3 == 0 ? 14. : I % 3 == 1 ? 28. : 13.;
		const FQuat Curl(FVector::UpVector, FMath::DegreesToRadians(-Arc * Amount));
		Local[Joint].SetRotation(Local[Joint].GetRotation() * Curl);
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
	const double Range = bGazeActive ? LFTuning::GazeRelease : LFTuning::GazeReach;
	bGazeActive = bSpeaking || (Guest.X > -LFTuning::PortraitRearMargin && Guest.SizeSquared2D() < FMath::Square(Range));
	if (!bGazeActive) EyeRig.Hide();
	const bool bNotice = Role == ELFFamilyRole::Wick
		? Guest.X > -12. && Guest.SizeSquared2D() < FMath::Square(LFTuning::WickNotice) : bNear;
	Attention.Advance(Seconds, Role, bNotice || bSpeaking, bSpeaking);
	Expression = {};
	const int32 Detail = bNear || bSpeaking || bGazeActive ? 1 : 0;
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
		// Bray checks where the cloth will stop, then sizes the caller up.
		const float Rag = float((1.-Lean) * (1.-Glance));
		Expression.Side = float(-.23 * Pass) * Rag;
		Expression.Down = .26f * Rag;
		Expression.Narrow = .102f * Lean;
		Expression.Lift = .041f * Lean;
		Expression.Asymmetry = .119f * FLFAttention::Beat(Attention.Speaking(), .22f, .51f, 1.29f, 1.88f);
		Expression.Blink = FLFAttention::Blink(Attention.Speaking() - 1.83f);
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
		const float Father = bHere ? FLFAttention::Beat(Attention.Speaking(), .74f, .85f, 1.37f, 1.48f) : 0.f;
		Expression.Side = .52f * Father;
		Expression.Down = (bGone ? .23f : -.105f) * (1.f - Lean) - .1f * Father;
		Expression.Narrow = .03f * Father;
		Expression.Lift = .15f * FLFAttention::Beat(Attention.Speaking(), .07f, .4f, 1.04f, 1.61f);
		Yaw = FMath::Lerp(Yaw, -7.-12.*Father, double(Lean));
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
		const float Door = FLFAttention::Beat(Attention.Speaking(), .49f, .6f, 1.34f, 1.49f);
		Expression.Side = bReturned ? -.48f * Door : .12f * Door;
		Expression.Down = bReturned ? 0.f : .26f * (1.f-Lean);
		Expression.Narrow = bReturned ? .135f : .026f;
		Expression.Still = bReturned ? Door : 0.f;
		Expression.Lift = bReturned ? -.084f : .047f * Lean;
		Expression.Asymmetry = bReturned ? .062f * Door : 0;
		Yaw = FMath::Lerp(Yaw, bReturned ? 11.*Door : -10., double(Lean));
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
		const bool bMeet = bNear && Guest.X > 0 && (bSpeaking || ((bReturned || !Night.DoorsOpen()) && Glance > .6));
		Yaw = bMeet ? Eyes.Yaw : bAtCounter && !bReturned ? 36 + 9 * Glance : 11 - 32 * Align;
		Pitch = bMeet ? Eyes.Pitch + 6 : bAtCounter && !bReturned ? 5 : -24 + 6 * Glance;
		// An empty counter supplies no cue. Her eyes follow only the key and pages.
		const float Page = (1.f-Lean) * Desk.Square;
		Expression.Side = bAtCounter && !bReturned ? -.29f * (1.f-Lean) : .42f * Page - .18f * (1.f-Lean);
		Expression.Down = (bAtCounter && !bReturned ? .01f : .29f) * (1.f-Lean);
		Expression.Narrow = .09f * Page;
		Expression.Lift = .122f * FLFAttention::Beat(Attention.Speaking(), .18f, .57f, 1.32f, 1.92f);
		Expression.Asymmetry = .043f * Lean;
		Yaw = FMath::Lerp(Yaw, 6., double(Lean));
		Pitch = FMath::Lerp(Pitch, 3.5, double(Lean));
	}
	else
	{
		// The same boots in the same place. Before a return he's asking her the rate.
		// Afterwards he leaves the pen alone and follows the caller along the counter.
		const FLFWireBeat Wire = FLFWireBeat::Sample(Attention, bReturned);
		Expression = Wire.Eyes;
		const double Follow = Wire.Turn * (1. - Lean);
		const double Twist = bReturned
			? FMath::Lerp(-3., FMath::Clamp(Eyes.Yaw * .31, -18., 18.), double(Wire.Turn)) * (1. - Lean)
			: (-19. - 5. * Wire.Release + 4. * Wire.Study) * (1. - Lean);
		const double Lower = (1. - Lean) * Wire.Release;
		Turn(Back, FRotator(bReturned ? -3. : -8. - 4. * Lower, Twist, bReturned ? 1. : -1. - 2. * Lower));
		PlantHand(0, FVector(40, -24, 114.03), FVector(1, .17, .06));
		if (!bReturned) PlantHand(1, FVector(35, 24, 114.1), FVector(1, -.32, .07));
		if (bReturned)
		{
			const float Lead = FLFAttention::Beat(Attention.Approach(), .005f, .09f, .22f, .51f);
			Expression.Side -= Lead * FMath::Clamp(float(Eyes.Yaw - LookYaw) * .046f, -.56f, .56f);
			Yaw = FMath::Lerp(-12. + Glance * 18., Eyes.Yaw - Twist, Follow);
			Pitch = FMath::Lerp(-3., Eyes.Pitch + 1.5, Follow);
			Yaw = FMath::Lerp(Yaw, -9. - 3. * Wire.Hand, double(Lean));
			Pitch = FMath::Lerp(Pitch, -2. - 6. * Wire.Hand, double(Lean));
		}
		else
		{
			Yaw = FMath::Lerp(-44. + 15. * Glance, -35., double(Wire.Study));
			Pitch = FMath::Lerp(3. - 13. * Glance, -17., double(Wire.Study));
			Yaw = FMath::Lerp(Yaw, -9. - 16. * Expression.Side, double(Lean));
			Pitch = FMath::Lerp(Pitch, 6. - 15. * Expression.Down, double(Lean));
		}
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
		Expression.Side = float(.33 * Explain);
		Expression.Down = float(.24 * Explain);
		Expression.Narrow = .11f + .065f * Lean;
		Expression.Lift = .17f * float(Explain);
		Expression.Blink = FLFAttention::Blink(Attention.Speaking() - .93f);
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
		const float Avert = FLFAttention::Beat(Attention.Speaking(), .78f, .91f, 2.03f, 2.46f);
		Expression.Side = float(-.44 * Watch * (1.-Lean)) + (bReturned ? -.33f * Avert : 0.f);
		Expression.Down = float(.21 * (1.-Watch) * (1.-Lean)) + (bReturned ? .35f * Avert : 0.f);
		Expression.Narrow = .096f * float(Reach);
		Expression.Lift = bReturned ? -.093f * Avert : .083f * Lean;
		Yaw = FMath::Lerp(Yaw, bReturned ? -8. : 15., double(Lean));
		Pitch = FMath::Lerp(Pitch, bReturned ? -13. : 5., double(Lean));
	}
	if (Draw)
	{
		CurlFingers(0, bOldMan ? .63 : 1.);
	}
	LookAt(Yaw, Pitch + Lean * FMath::Sin(Time * 3.3) * 1.8, Seconds);
	Finish();
}

void FLFFamilyPose::Disarm(float Travel)
{
	if (!Revolver || !IsPresent() || GunFall.IsSet()) return;
	// Reuse the weapon the player saw in his grip. It belongs to the deck after he leaves.
	FFall& Fall = GunFall.Emplace();
	Fall.Start = Revolver->GetComponentTransform();
	Fall.Feet = Body->GetAttachParent()->GetComponentLocation();
	Fall.Age = -Travel;
	Revolver->AttachToComponent(Revolver->GetOwner()->GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform);
	const FVector Away = (Fall.Start.GetLocation() - Fall.Feet).GetSafeNormal2D();
	FVector At = Fall.Start.GetLocation() + Away * 31;
	const FBox2D Deck = LFDeck::FloorBounds();
	At.X = FMath::Clamp(At.X, Deck.Min.X + 42, Deck.Max.X - 42);
	// A gun on the outer lane glances back off the rail, clear of the hanging nets.
	At.Y = FMath::Clamp(At.Y, Deck.Min.Y + 105, Deck.Max.Y - 105);
	At.Z = LFDeck::FloorZ + 2.3 * Scale;
	Fall.Rest = FTransform(FRotator(0, Away.Rotation().Yaw + 51, 90), At);
}

bool FLFFamilyPose::FollowDisarm(float Seconds, const FLFManSim& Man, FVector& VisualFeet)
{
	if (!GunFall.IsSet()) return false;
	if (Man.bArmed)
	{
		// A new attempt restores the same component to the actor, including the cylinder.
		Revolver->AttachToComponent(Body->GetAttachParent(), FAttachmentTransformRules::KeepRelativeTransform);
		GunFall.Reset();
		bFirst = true;
		return false;
	}
	FFall& Fall = GunFall.GetValue();
	const float Since = Fall.Age;
	Fall.Age += Seconds;
	if (Since < 0) return true; // The committed line is still in flight.
	if (Since < LFTuning::FerryRiseSeconds)
	{
		const float StepOut = FMath::SmoothStep(0.f, LFTuning::FerryRiseSeconds, Since);
		VisualFeet = FMath::Lerp(Fall.Feet, Man.Feet, StepOut);
	}
	if (!Fall.bLanded)
	{
		const double T = FMath::Clamp(Since / LFTuning::FerryDropSeconds, 0.f, 1.f);
		const double Bounce = FMath::Clamp((Since - LFTuning::FerryDropSeconds)/LFTuning::FerrySkipSeconds, 0.f, 1.f);
		const FVector Start = Fall.Start.GetLocation(), Resting = Fall.Rest.GetLocation();
		FVector At = FMath::Lerp(Start, Resting, T);
		At.Z = FMath::Lerp(Start.Z, Resting.Z, T*T) + 11. * Bounce * (1. - Bounce);
		const FQuat TurnToSide = FQuat::Slerp(Fall.Start.GetRotation(), Fall.Rest.GetRotation(), T);
		Revolver->SetWorldLocationAndRotation(At, TurnToSide);
		Fall.bLanded = Bounce >= 1.;
	}
	return false;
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
	const double Range = bGazeActive ? LFTuning::GazeRelease : LFTuning::GazeReach;
	bGazeActive = Target.SizeSquared2D() < FMath::Square(Range);
	if (Body->GetForcedLOD() != int32(bGazeActive)) Body->SetForcedLOD(bGazeActive ? 1 : 0);
	if (bGazeActive)
	{
		Attention.Advance(Seconds, Role, true, false);
		Expression.Side = bLeaving ? .28f : -.15f * Lean;
		Expression.Down = .18f * Lean - .1f * SitLow;
		Expression.Narrow = bAiming ? .17f : .05f;
		Expression.Blink = bDown ? FMath::SmoothStep(0.f, .47f, Collapse) : 0.f;
		Expression.Still = bAiming || bDown ? 1.f : 0.f;
		Expression.Lift = bAiming ? -.088f : 0.f;
	}
	else EyeRig.Hide();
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
	if (Cap)
	{
		Rebuild();
		PlaceCap(WornCap());
	}
	if (Revolver && !GunFall.IsSet())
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

FTransform FLFFamilyPose::WornCap() const
{
	FTransform At = CapOnHead * Pose[Head];
	At.ScaleTranslation(Scale);
	return At;
}

void FLFFamilyPose::PlaceCap(const FTransform& At)
{
	if (Cap) Cap->SetRelativeLocationAndRotation(At.GetLocation(), At.GetRotation());
}

void FLFFamilyPose::SitByWindow(float Weight)
{
	// Shift the pelvis back over the seat. Solve the knees from both hip-to-ankle
	// lengths so the boots stay on the runner instead of swinging through the floor.
	const double W = Weight;
	const double Forward = FMath::Lerp(22., -15., W);
	const double Height = FMath::Lerp(Pose[1].GetLocation().Z * Scale, 55.5, W);
	Local[1].SetTranslation(FVector(0, Forward / Scale, Height / Scale));
	Rebuild();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const double S = Side ? 1 : -1;
		const FLimb& L = Legs[Side];
		const FQuat Sole = Pose[L.End].GetRotation();
		const FVector Hip = Pose[L.A].GetLocation();
		const FVector Foot = Pose[L.End].GetLocation();
		const FVector To = FMath::Lerp(Foot, FVector(24 + 4*S, S*17, 10.1) / Scale, W) - Hip;
		const double Thigh = Local[L.B].GetTranslation().Length();
		const double Shin = Local[L.End].GetTranslation().Length();
		const double Dist = FMath::Clamp(To.Length(), 1., Thigh + Shin - .04);
		const double Along = (Thigh*Thigh + Dist*Dist - Shin*Shin) / (2*Dist);
		const FVector Axis = To.GetSafeNormal();
		const FVector Out = FVector::VectorPlaneProject(FVector(1,S*.24,0), Axis).GetSafeNormal();
		const FVector Bent = Axis*Along + Out*FMath::Sqrt(FMath::Max(0.,Thigh*Thigh-Along*Along));
		auto Point = [&](int32 Joint, int32 Child, const FVector& Direction)
		{
			const FVector Old = Pose[Child].GetLocation() - Pose[Joint].GetLocation();
			const FQuat Swing = FQuat::FindBetweenNormals(Old.GetSafeNormal(), Direction.GetSafeNormal());
			Local[Joint].SetRotation(Pose[Parent[Joint]].GetRotation().Inverse() * Swing * Pose[Joint].GetRotation());
			Rebuild();
		};
		Point(L.A,L.B,Bent);
		Point(L.B,L.End,Axis*Dist-Bent);
		Local[L.End].SetRotation(Pose[L.B].GetRotation().Inverse() * Sole);
	}
	Turn(Back, FRotator(-11 * W - 16 * FMath::Sin(W * UE_DOUBLE_PI), 0, 0));
}

void FLFFamilyPose::AtWindow(float Seconds, const FVector& Player, const FLFNightRecord& Night, bool bSpeaking, const FLFPikeMotion& M)
{
	const FTransform& Feet = Body->GetAttachParent()->GetComponentTransform();
	const FVector Guest = Feet.InverseTransformPosition(Player);
	bool bNear;
	if (!BeginCounter(Seconds, Guest, bSpeaking, bNear)) return;
	const bool bReturned = Night.IsReturned(ELFMan::Pike);
	const double Beat = FMath::Sin(Time * 1.29);
	const double Listen = Lean;
	if (Role == ELFFamilyRole::Hester)
	{
		// A planted skirt with one continuous fall. All the work is above her belt.
		Local[1] = Rest[1];
		for (const FLimb& Leg : Legs)
		{
			Local[Leg.A] = Rest[Leg.A];
			Local[Leg.B] = Rest[Leg.B];
			Local[Leg.End] = Rest[Leg.End];
		}
		Rebuild();
		const double Reach = M.Reach;
		const double Pass = Reach * (1. - M.Settle);
		const double Mend = M.Mend * (1.-M.Tend) * (1.-Listen) * (1.-Reach);
		const double Wick = M.Tend * (1.-Reach);
		const double Yaw = 21 * Wick - 24 * Pass;
		Turn(Back, FRotator(-9 - Wick*6 - 2*Mend + 4*Listen, Yaw, -3*Wick+5*Pass));
		const FVector Sew(26 + 3*Mend, 7, 103 + Mend * 7);
		const FVector Lamp = Feet.InverseTransformPosition(FLFPikeHouse::Lamp);
		const FVector Wheel = Lamp + FVector(-12, -11+M.Straighten, 22);
		const FVector Cloth = Feet.InverseTransformPosition(M.InHands().GetLocation());
		// She takes the crown from below. Slide around the back of the band as she turns it over.
		const double Round = FMath::Sin(UE_DOUBLE_PI * M.Settle);
		const FVector Take = Cloth + FVector(-7 - 11*Round, 16-30*M.Settle, -4+9*M.Settle);
		const FVector Hold = FMath::Lerp(FVector(30,-13,102), Take, Reach);
		const FVector Needle = FMath::Lerp(FMath::Lerp(Sew, Wheel, Wick), Cloth+FVector(-6,15,5), double(M.Settle));
		PlantHand(1, Needle, FVector(1, .38*Wick-.31, -.16-.19*Mend),1.22, 22*Wick-43*M.Settle);
		PlantHand(0, Hold, FVector(1.-.45*Pass,-.08-1.12*Pass+.43*M.Settle,-.1+.31*Pass),1.03, 121*Pass + 46*M.Settle);
		CurlFingers(0, .15+.38*Reach-.49*M.Wait);
		CurlFingers(12, .44+.29*Mend+.24*Wick);
		const double Watch = FMath::Lerp(8 + Wick * 33 - Pass * 46 - M.LookUp * 21, 2., Listen);
		const double Pitch = FMath::Lerp(-26. + Pass*18. + M.LookUp*36. - M.Wait*6. + 2.1*Beat, 15. + Beat, Listen);
		Expression.Side = float((.33*M.LookUp+.21*Pass-.31*Wick)*(1.-Listen));
		Expression.Down = float((.24-.38*M.LookUp-.15*Wick)*(1.-Listen));
		Expression.Still = float(FMath::Max(M.LookUp, M.Wait) * (1.-Listen));
		Expression.Narrow = .047f + .094f * M.Wait;
		Expression.Lift = .168f * M.LookUp - .066f * M.Wait;
		Expression.Asymmetry = .062f * M.Wait + .083f * Lean;
		Expression.Blink = FLFAttention::Blink(Attention.Speaking() - 1.58f);
		LookAt(Watch - Yaw, Pitch, Seconds);
	}
	else
	{
		SitByWindow(M.Sit);
		const double Alert = bReturned ? 1. : 0.;
		Turn(Chest, FRotator(1+4*M.Touch, 6*M.Touch+7*M.Meet-5*M.Road, 1.8*Beat));
		const double Road = bReturned ? -22. * M.Road + 6. * Beat : -9. + 6. * Beat;
		const double Mother = FMath::Lerp(Road, 41., double(M.Meet))
			+ (bReturned ? 0. : 43. * M.LookUp);
		const double Glance = bReturned ? FLFAttention::Beat(Attention.Speaking(), .84f, .97f, 2.24f, 2.39f) : 0.;
		const double Receive = bReturned ? 0. : M.LookUp;
		Expression.Side = float((-.52*M.Seek - .3*M.CheckHand + .28*M.Road - .29*Receive) * (1.-Listen) + .43*Glance);
		Expression.Down = float((-.04*M.Seek + .39*M.CheckHand - .063*M.Road + .14*Receive) * (1.-Listen));
		Expression.Still = float(FMath::Max3(M.Seek,M.Touch,FMath::Max(M.CheckHand,M.LookUp)) * (1.-Listen));
		Expression.Narrow = float(.078*Alert + .096*Glance);
		Expression.Lift = float(.118*M.Seek - .083*M.Road + .109*Receive);
		Expression.Asymmetry = float(.09*Glance);
		Expression.Blink = FLFAttention::Blink(Attention.Speaking() - (bReturned ? 2.48f : .72f));
		LookAt(FMath::Lerp(Mother,9. - 15.*Glance, Listen),
			FMath::Lerp(4.-5*M.Touch-15*M.CheckHand+12*M.Sit-8.*Receive,5.+13*Alert, Listen), Seconds);
		FTransform Held = WornCap();
		const FTransform Offer = M.InHands().GetRelativeTransform(Feet);
		// A hand first finds the peak. Only the spared man actually lifts the cap.
		// Tip the peak down as the crown clears his hair so the elbow never locks.
		Held.AddToTranslation(FVector(8,3,14.5) * M.Lift);
		Held.SetRotation(Held.GetRotation() * FRotator(-13*M.Lift, 0., 14*M.Lift).Quaternion());
		Held.BlendWith(Offer, M.Pass);
		// Swing clear of his forehead before he turns his wrist towards Hester.
		Held.AddToTranslation(FVector(11,0,5) * FMath::Sin(UE_DOUBLE_PI * M.Pass));
		PlaceCap(Held);
		// The thumb stays below the peak and the first two fingers rest above it.
		// Rotate the whole grip with the cap, including the roll around his forearm.
		using LFFamilyPosePrivate::PalmFrame;
		const FVector Pinch = Held.TransformPosition(FVector(15.8,17.5,-1.9));
		const FQuat Grasp = Held.GetRotation() * PalmFrame(1, FVector(-.35,-1,.50), 41);
		const FVector Waiting = FMath::Lerp(FVector(26,26,94), FVector(10,21,66), double(M.Sit));
		const FVector Wrist = FMath::Lerp(Waiting, Pinch, double(M.Touch)) + FVector(12,3,0) * FMath::Sin(UE_DOUBLE_PI*M.Touch);
		const FVector Fall = FMath::Lerp(FVector(.22,-.07,-1), FVector(1,-.09,-.12), double(M.Sit));
		const FQuat Resting = PalmFrame(1, Fall, -12 * (1. - M.Sit));
		PlantPalm(1, Wrist, FQuat::Slerp(Resting, Grasp, double(M.Touch)), 1.14);
		PlantHand(0, FMath::Lerp(FVector(26,-25,96),FVector(8,-18,66),double(M.Sit)), Fall, .64, 61*(1.-M.Sit));
		CurlFingers(0, .46 - .19*M.Sit);
		CurlFingers(12, .36 + .13*M.Touch - .12*M.Sit);
	}
	Finish();
}
