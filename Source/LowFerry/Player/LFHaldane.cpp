#include "Player/LFHaldane.h"

#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Fight/LFFightDirector.h"
#include "Game/LFGameMode.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Player/LFPlayerCharacter.h"
#include "Player/LFPlayerController.h"
#include "Rules/LFNightRecord.h"
#include "Rules/LFTuning.h"
#include "Serialization/MemoryReader.h"

namespace LFHaldanePrivate
{
	// Actor coordinates measured from the soles, in cm. The imported skeleton faces +Y.
	const FTransform MeshToFeet(FRotator(0, -90, 0));
	const FVector Bore(25.6, 0, 5.88);
	const FTransform WristInGrip(FQuat(-0.071, -0.008, 0.997, -0.030).GetNormalized(), FVector(-9.4, 1.35, -0.85));
	constexpr float Contact = 0.32f;

	FTransform Mix(const FTransform& A, const FTransform& B, float T)
	{
		FTransform Result;
		Result.Blend(A, B, T);
		return Result;
	}

	void NoCollision(UPrimitiveComponent& Part)
	{
		Part.SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part.SetGenerateOverlapEvents(false);
		Part.SetCanEverAffectNavigation(false);
	}

	UStaticMesh* Metal(const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/Gunslinger/Revolver/SM_%s.SM_%s"), Name, Name);
		return LoadObject<UStaticMesh>(nullptr, *Path);
	}
}

void FLFHaldaneMotion::Sample(float Phase, float Weight, TArray<FTransform>& Out) const
{
	if (Weight <= 0.0f) return;
	const float Time = FMath::Frac(Phase) * Pelvis.Num();
	const int32 A = FMath::FloorToInt(Time) % Pelvis.Num();
	const int32 B = (A + 1) % Pelvis.Num();
	const float T = FMath::Frac(Time);
	const FVector Hip(FMath::Lerp(Pelvis[A], Pelvis[B], T));
	Out[1].SetTranslation(FMath::Lerp(Out[1].GetTranslation(), Hip, Weight));
	for (int32 Bone = 1; Bone < Out.Num(); ++Bone)
	{
		const FQuat Q(FQuat4f::FastLerp(Pose[A * Out.Num() + Bone], Pose[B * Out.Num() + Bone], T).GetNormalized());
		Out[Bone].SetRotation(Weight >= 1.0f ? Q : FQuat::FastLerp(Out[Bone].GetRotation(), Q, Weight).GetNormalized());
	}
}

bool ULFHaldane::LoadMotion(const FReferenceSkeleton& Rig)
{
	// LFM1: named bones, then each clip's frame count, stride, hip track and frame-major quaternions.
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectContentDir() / TEXT("Gunslinger/Motion/Haldane.lfm")))) return false;
	FMemoryReader R(Bytes);
	int32 Magic = 0, Bones = 0, Clips = 0;
	R << Magic << Bones << Clips;
	if (Magic != 0x314d464c || Bones != Rig.GetNum() || Clips != UE_ARRAY_COUNT(Motion)) return false;
	TArray<int32> Map;
	for (int32 I = 0; I < Bones; ++I)
	{
		ANSICHAR Name[33] = {};
		R.Serialize(Name, 32);
		const int32 Index = Rig.FindBoneIndex(FName(ANSI_TO_TCHAR(Name)));
		if (R.IsError() || Index < 0 || Map.Contains(Index)) return false;
		Map.Add(Index);
	}
	if (Map[1] != 1 || Rig.GetBoneName(1) != TEXT("pelvis")) return false;
	for (FLFHaldaneMotion& Clip : Motion)
	{
		int32 Count = 0;
		R << Count << Clip.Stride;
		if (Count <= 0 || Count > 1200 || !FMath::IsFinite(Clip.Stride)) return false;
		Clip.Pelvis.SetNumUninitialized(Count);
		Clip.Pose.SetNumUninitialized(Count * Bones);
		R.Serialize(Clip.Pelvis.GetData(), Count * sizeof(FVector3f));
		if (R.IsError()) return false;
		for (int32 FrameIndex = 0; FrameIndex < Count; ++FrameIndex)
		{
			if (Clip.Pelvis[FrameIndex].ContainsNaN()) return false;
			for (const int32 Index : Map)
			{
				FQuat4f& Q = Clip.Pose[FrameIndex * Bones + Index];
				R.Serialize(&Q, sizeof(Q));
				if (R.IsError() || !Q.IsNormalized()) return false;
			}
		}
	}
	return R.AtEnd() && Motion[17].Pelvis.Num() == 1;
}

void ULFHaldane::ToActor(int32 I)
{
	Pose[I] = Local[I] * (Parent[I] < 0 ? LFHaldanePrivate::MeshToFeet : Pose[Parent[I]]);
}

bool ULFHaldane::Build(ALFPlayerCharacter& Player)
{
	using namespace LFHaldanePrivate;
	USkeletalMesh* Skin = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Gunslinger/SK_Haldane.SK_Haldane"));
	if (!Skin || !LoadMotion(Skin->GetRefSkeleton())) return false;
	UStaticMesh* Weapon = Metal(TEXT("Revolver"));
	UStaticMesh* Drum = Metal(TEXT("Cylinder"));
	UStaticMesh* Spur = Metal(TEXT("Hammer"));
	UStaticMesh* Bow = Metal(TEXT("Trigger"));
	LiveMesh = Metal(TEXT("Cartridge"));
	SpentMesh = Metal(TEXT("Case"));
	if (!Weapon || !Drum || !Spur || !Bow || !LiveMesh || !SpentMesh) return false;

	Owner = &Player;
	const FReferenceSkeleton& Rig = Skin->GetRefSkeleton();
	IndexFinger = Rig.FindBoneIndex(TEXT("index_01_r"));
	Thumb = Rig.FindBoneIndex(TEXT("thumb_01_r"));
	Upper = Rig.FindBoneIndex(TEXT("upperarm_r"));
	Lower = Rig.FindBoneIndex(TEXT("lowerarm_r"));
	Hand = Rig.FindBoneIndex(TEXT("hand_r"));
	Thigh = Rig.FindBoneIndex(TEXT("thigh_r"));
	Spine = Rig.FindBoneIndex(TEXT("spine_03"));
	Neck = Rig.FindBoneIndex(TEXT("neck_01"));
	if (IndexFinger < 0 || Thumb < 0 || Upper < 0 || Lower < 0 || Hand < 0 || Thigh < 0 || Spine < 0 || Neck < 0) return false;
	Local = Rig.GetRefBonePose();
	Pose.SetNum(Local.Num());
	for (int32 I = 0; I < Local.Num(); ++I)
	{
		Parent.Add(Rig.GetParentIndex(I));
		if (Parent[I] == Hand || Fingers.Contains(Parent[I])) Fingers.Add(I);
		if (Rig.GetBoneName(I).ToString().Contains(TEXT("arm_twist")) && (Parent[I] == Upper || Parent[I] == Lower)) Twists.Add(I);
		ToActor(I);
	}
	const FTransform Belt(FRotator(-90, 0, 0), FVector(2.35, 21.4, 106.8));
	GunInLeather = Belt.GetRelativeTransform(Pose[Thigh]);
	Body = NewObject<UPoseableMeshComponent>(&Player, TEXT("Haldane"));
	Body->SetupAttachment(Player.GetRootComponent());
	Body->SetRelativeLocationAndRotation(Player.GetFeetLocation() - Player.GetActorLocation(), MeshToFeet.GetRotation());
	NoCollision(*Body);
	Body->SetSkinnedAssetAndUpdate(Skin);
	Body->RegisterComponent();

	auto Add = [&Player](UStaticMesh* Asset, USceneComponent* Base, FVector At)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(&Player);
		Part->SetupAttachment(Base);
		Part->SetStaticMesh(Asset);
		Part->SetRelativeLocation(At);
		LFHaldanePrivate::NoCollision(*Part);
		Part->RegisterComponent();
		return Part;
	};
	Frame = Add(Weapon, Player.GetRootComponent(), FVector::ZeroVector);
	Cylinder = Add(Drum, Frame, FVector(7.7, 0, 4.5));
	Hammer = Add(Spur, Frame, FVector(1.35, 0, 3.35));
	Trigger = Add(Bow, Frame, FVector(4.15, 0, 2.45));
	for (int32 Slot = 0; Slot < LFChamberCount; ++Slot)
	{
		const FVector Position = FRotator(0, 0, Slot * 60.0).RotateVector(FVector(0, 0, 1.38));
		Brass.Add(Add(LiveMesh, Cylinder, Position));
	}
	LastYaw = Player.GetActorRotation().Yaw;
	bProfile = FParse::Param(FCommandLine::Get(), TEXT("LFProfile"));
	Advance(0);
	UE_LOG(LogTemp, Display, TEXT("Haldane: %d bones, %d LODs, 17 motion loops, two pivots and one grip"), Rig.GetNum(), Skin->GetLODNum());
	return true;
}

void ULFHaldane::Show(bool bSeen)
{
	Body->SetOwnerNoSee(!bSeen);
	Frame->SetOwnerNoSee(!bSeen);
	Cylinder->SetOwnerNoSee(!bSeen);
	Hammer->SetOwnerNoSee(!bSeen);
	Trigger->SetOwnerNoSee(!bSeen);
	for (UStaticMeshComponent* Part : Brass) Part->SetOwnerNoSee(!bSeen);
}

bool ULFHaldane::IsSeen() const { return !Body->bOwnerNoSee; }
bool ULFHaldane::InHand() const { return DrawAlpha >= LFHaldanePrivate::Contact; }
FVector ULFHaldane::Bone(FName Name) const { return Body->GetSocketLocation(Name); }
FVector ULFHaldane::Tip() const { return Frame->GetComponentTransform().TransformPosition(LFHaldanePrivate::Bore); }

void ULFHaldane::Draw(bool bOut)
{
	bDraw = bOut;
}

void ULFHaldane::Restart()
{
	DrawAlpha = Raise = Travel = Run = Step = Tremor = Turn = FeetLag = PivotAngle = 0;
	PivotTime = 1;
	SinceShot = SinceCall = SinceEmpty = 10;
	LastSlot = 0;
	LastYaw = Owner->GetActorRotation().Yaw;
	Advance(0);
}

void ULFHaldane::Fire(const TArray<FVector>& Path, int32 Chamber)
{
	// Even a shot on the first frame of the draw gets a muzzle at the committed angle.
	Committed = Path.Num() >= 2 ? (Path[1] - Path[0]).GetSafeNormal() : Owner->GetControlRotation().Vector();
	DrawAlpha = Raise = 1;
	SinceShot = 0;
	SinceCall = SinceEmpty = 10;
	LastSlot = Chamber;
	Advance(0);
}

void ULFHaldane::Speak()
{
	SinceCall = 0;
	SinceShot = SinceEmpty = 10;
}

void ULFHaldane::Empty()
{
	SinceEmpty = 0;
}

void ULFHaldane::Move(float Seconds)
{
	const FQuat Facing = Owner->GetActorQuat();
	const FVector Velocity = Facing.UnrotateVector(Owner->GetVelocity());
	const float Speed = Velocity.Size2D();
	const float Approach = 1 - FMath::Exp(-Seconds * 17);
	Travel = FMath::Lerp(Travel, FMath::Clamp(Speed / 110.0f, 0.0f, 1.0f), Approach);
	Run = FMath::Lerp(Run, FMath::SmoothStep(LFTuning::JogStartSpeed, LFTuning::JogFullSpeed, Speed), Approach);
	if (Speed > 1)
	{
		const float Desired = FMath::RadiansToDegrees(FMath::Atan2(Velocity.Y, Velocity.X));
		Bearing = Travel < 0.10f ? Desired : FRotator::NormalizeAxis(Bearing + FMath::FindDeltaAngleDegrees(Bearing, Desired) * Approach);
	}
	const double Yaw = Owner->GetActorRotation().Yaw;
	const float Turned = FMath::FindDeltaAngleDegrees(LastYaw, Yaw);
	const float Lead = FMath::Clamp(Turned / FMath::Max(double(Seconds), 0.002) * 0.04, -13.0, 13.0);
	Turn = FMath::Lerp(Turn, Lead, Approach);
	LastYaw = Yaw;

	const float Sector = (Bearing + 360) / 45;
	const int32 A = FMath::FloorToInt(Sector) % 8;
	const int32 B = (A + 1) % 8;
	const float Side = FMath::Frac(Sector);
	const float WalkCm = FMath::Lerp(Motion[1 + A].Stride, Motion[1 + B].Stride, Side);
	const float RunCm = FMath::Lerp(Motion[9 + A].Stride, Motion[9 + B].Stride, Side);
	// Each directional loop contains four aligned left-foot contacts.
	Step = FMath::Frac(Step + Seconds * Speed / (4 * FMath::Max(1.0f, FMath::Lerp(WalkCm, RunCm, Run))));
	Motion[0].Sample(Clock * 30 / Motion[0].Pelvis.Num(), 1, Local);

	// Let small changes of view turn the chest over planted boots. At the limit the
	// outside foot lifts, then the other follows. Never steer the capsule or the aim.
	if (Speed < LFTuning::StillMaxSpeed)
	{
		FeetLag = FMath::Clamp(FeetLag + Turned, -66.f, 66.f);
		if (PivotTime >= 1 && FMath::Abs(FeetLag) >= LFTuning::PivotDegrees)
		{
			PivotAngle = FeetLag;
			PivotTime = 0;
		}
	}
	else
	{
		FeetLag *= 1 - Approach;
		PivotAngle *= 1 - Approach;
	}
	if (PivotTime < 1)
	{
		const float Previous = PivotTime;
		PivotTime = FMath::Min(1.f, PivotTime + Seconds / LFTuning::PivotSeconds);
		FeetLag -= PivotAngle * (FMath::SmoothStep(0.f, 0.39f, PivotTime) - FMath::SmoothStep(0.f, 0.39f, Previous));
		const float Weight = FMath::Abs(PivotAngle) / 90 * (1 - FMath::SmoothStep(0.7f, 1.f, PivotTime));
		Motion[PivotAngle < 0 ? 18 : 19].Sample(PivotTime * (30.f / 31.f), Weight, Local);
	}
	const FQuat FeetRotation = FRotator(0, -FeetLag, 0).Quaternion();
	Local[1].SetRotation(FeetRotation * Local[1].GetRotation());
	Local[1].SetTranslation(FeetRotation.RotateVector(Local[1].GetTranslation()));
	float Total = 1 - Travel;
	auto Layer = [&](int32 Index, float Weight)
	{
		if (Weight < 0.0001f) return;
		Total += Weight;
		Motion[Index].Sample(Step, Weight / Total, Local);
	};
	Layer(1 + A, Travel * (1 - Run) * (1 - Side));
	Layer(1 + B, Travel * (1 - Run) * Side);
	Layer(9 + A, Travel * Run * (1 - Side));
	Layer(9 + B, Travel * Run * Side);
}

void ULFHaldane::SetCylinder(const FLFNightRecord& Night, float Cock)
{
	int32 Next = LFChamberCount - 1;
	for (int32 I = 0; I < LFChamberCount; ++I)
	{
		const ELFChamber State = Night.Chambers[I];
		if (State == ELFChamber::Live) Next = FMath::Min(Next, I);
		UStaticMesh* Mesh = State == ELFChamber::Spent ? SpentMesh.Get() : LiveMesh.Get();
		if (Brass[I]->GetStaticMesh() != Mesh) Brass[I]->SetStaticMesh(Mesh);
		const bool bHasBrass = State != ELFChamber::Empty;
		if (Brass[I]->IsVisible() != bHasBrass) Brass[I]->SetVisibility(bHasBrass);
	}
	const bool bLoaded = Next < LFChamberCount - 1;
	const float Slot = FMath::Lerp(float(LastSlot), float(Next), Cock);
	Cylinder->SetRelativeRotation(FRotator(0, 0, -60 * Slot));
	Hammer->SetRelativeRotation(FRotator(bLoaded ? 32 * Cock * DrawAlpha : 0, 0, 0));
	const float Pull = 1 - FMath::SmoothStep(0.04f, 0.19f, FMath::Min(SinceShot, SinceEmpty));
	Trigger->SetRelativeRotation(FRotator(-17 * Pull, 0, 0));
}

void ULFHaldane::Perform(const FLFNightRecord& Night)
{
	using namespace LFHaldanePrivate;
	const float Shot = SinceShot / LFTuning::RecoilSeconds;
	const float Kick = FMath::SmoothStep(0.0f, 0.17f, Shot) * (1 - FMath::SmoothStep(0.17f, 1.0f, Shot));
	const float Cock = FMath::SmoothStep(0.19f, LFTuning::RecockSeconds, SinceShot);
	const float SpeakTime = SinceCall / LFTuning::LowerToSpeakSeconds;
	const float Speak = FMath::SmoothStep(0.0f, 0.4f, SpeakTime) * (1 - FMath::SmoothStep(0.68f, 1.0f, SpeakTime));
	const float CheckTime = SinceEmpty / LFTuning::EmptySeconds;
	const float Glance = FMath::SmoothStep(0.0f, 0.3f, CheckTime) * (1 - FMath::SmoothStep(0.55f, 1.0f, CheckTime));
	const float Breath = FMath::Sin(Clock * (2 * UE_PI / LFTuning::AimLoopSeconds));
	const float Aim = FMath::SmoothStep(0.f, 1.f, Raise);
	const float Grip = FMath::SmoothStep(0.f, Contact, DrawAlpha);
	const FVector Direction = Owner->GetActorQuat().UnrotateVector(Sight);
	const FRotator Look = Direction.Rotation();
	const float Pitch = FMath::Clamp(float(Look.Pitch), -78.f, 78.f);

	// Lead a turn with the head. Keep his gaze up through a call and let it drop on an empty click.
	const FRotator Back(Aim * (Pitch * 0.22 - 3 + Breath * 0.40) + Kick * 2 - Speak * 2, FeetLag + Turn * 0.4 - Aim * 12, 0);
	const FRotator Head(Aim * Pitch * 0.36 - Glance * 18, Turn * 0.6 + Aim * 12 + Glance * 17, 0);
	for (int32 I = 0; I < Local.Num(); ++I)
	{
		ToActor(I);
		if (I == Spine || I == Neck)
		{
			Pose[I].SetRotation((I == Spine ? Back : Head).Quaternion() * Pose[I].GetRotation());
			Local[I] = Pose[I].GetRelativeTransform(Pose[Parent[I]]);
		}
	}

	// The holster follows the weighted thigh. Separate the gun only after the fingers close.
	const FTransform Belt = GunInLeather * Pose[Thigh];
	FTransform Gun = Belt;
	const FVector Shoulder = Pose[Upper].GetLocation();
	const float Clear = FMath::SmoothStep(Contact, 0.67f, DrawAlpha);
	const float Present = FMath::SmoothStep(0.61f, 1.0f, DrawAlpha);
	if (Clear > 0)
	{
		Gun.AddToTranslation((-Belt.GetUnitAxis(EAxis::X) * 21 + FVector(0, 3, 0)) * Clear);
		const FTransform Ready(FRotator(-34 - Speak * 21 + Glance * 29, -3, -Glance * 58),
			FVector(36 - Speak * 11 - Glance * 5, 24 - Glance * 7, 114 - Speak * 15 + Glance * 17 + 0.7 * Breath));
		const float Sway = Shot < 1 ? 0 : 0.18f * Breath + Tremor * 0.42f * FMath::Sin(Clock * 31);
		const FRotator Along(Pitch, Look.Yaw, 0);
		const FVector Reach = Shoulder + Along.Vector() * (62 - 7 * Kick) + FVector(0, -5, 1 + Kick * 6 + Sway);
		const FTransform Raised(FRotator(Pitch + Kick * 24 + Sway, Look.Yaw, -4 * Kick), Reach);
		Gun = Mix(Gun, Mix(Ready, Raised, Aim * (1 - Glance)), Present);
	}

	// Solve a two-link arm in actor space. Both Manny right arm bones run along local -X.
	// Move the grip with an unreachable wrist rather than stretching the skin.
	if (Grip > 0)
	{
		const FTransform Target = WristInGrip * Gun;
		const double Arm = Local[Lower].GetTranslation().Length();
		const double Forearm = Local[Hand].GetTranslation().Length();
		const FVector Offset = Target.GetLocation() - Shoulder;
		const FVector Axis = Offset.GetSafeNormal();
		const double D = FMath::Clamp(Offset.Size(), FMath::Abs(Arm - Forearm) + 1, Arm + Forearm - 0.6);
		const FVector Wrist = Shoulder + Axis * D;
		const FVector Pole(-1.0 + Aim * 0.72, 0.72, -1.0);
		const FVector Out = FVector::VectorPlaneProject(Pole, Axis).GetSafeNormal();
		const double Project = (Arm * Arm + D * D - Forearm * Forearm) / (2 * D);
		const FVector Elbow = Shoulder + Axis * Project + Out * FMath::Sqrt(FMath::Max(0., Arm * Arm - Project * Project));
		const FVector Normal = FVector::CrossProduct(Elbow - Shoulder, Wrist - Elbow).GetSafeNormal();
		const FQuat Bicep = FRotationMatrix::MakeFromXZ(Shoulder - Elbow, Normal).ToQuat();
		const FQuat Radius = FRotationMatrix::MakeFromXZ(Elbow - Wrist, Normal).ToQuat();
		auto Rotate = [&](int32 I, FQuat Q)
		{
			Local[I].SetRotation(FQuat::Slerp(Local[I].GetRotation(), Q, Grip));
		};
		Rotate(Upper, Pose[Parent[Upper]].GetRotation().Inverse() * Bicep);
		Rotate(Lower, Bicep.Inverse() * Radius);
		Rotate(Hand, Radius.Inverse() * Target.GetRotation());
		for (int32 I : Twists) Rotate(I, FQuat(Motion[17].Pose[I]));
		for (int32 I : Fingers) Rotate(I, FQuat(Motion[17].Pose[I]));

		// Fold the index into the guard and sweep the thumb over the spur on recovery.
		const float Pull = 1 - FMath::SmoothStep(0.04f, 0.19f, FMath::Min(SinceShot, SinceEmpty));
		const float ThumbRock = Night.LiveRounds() > 0 ? FMath::Sin(Cock * UE_PI) : 0;
		auto Curl = [&](int32 I, FQuat DigitInGrip, FRotator Delta)
		{
			const FQuat InJoint = DigitInGrip.Inverse() * Delta.Quaternion() * DigitInGrip;
			Local[I].SetRotation(InJoint * Local[I].GetRotation());
		};
		const FQuat Palm = WristInGrip.GetRotation();
		Curl(IndexFinger, Palm * FQuat(Motion[17].Pose[Parent[IndexFinger]]),
			FRotator(-Grip * (8 + 8 * Pull), -Grip * (4 + 12 * Pull), 0));
		Curl(Thumb, Palm, FRotator(ThumbRock * 16, ThumbRock * 8, 0));
		if (InHand()) Gun.AddToTranslation(Wrist - Target.GetLocation());
	}
	Frame->SetRelativeLocationAndRotation(Gun.GetLocation() + Body->GetRelativeLocation(), Gun.GetRotation());
	SetCylinder(Night, Cock);
	Body->BoneSpaceTransforms = Local;
	Body->MarkRefreshTransformDirty();
	Body->RefreshBoneTransforms();
}

void ULFHaldane::Advance(float Seconds)
{
	const double Start = bProfile ? FPlatformTime::Seconds() : 0.0;
	const ALFGameMode* Game = Owner->GetWorld()->GetAuthGameMode<ALFGameMode>();
	if (!Game) return;
	const ALFFightDirector* Director = Game->GetFightDirector();
	const ALFPlayerController* Controller = Cast<ALFPlayerController>(Owner->GetController());
	if (Seconds > 0 && Controller && Controller->IsCardOpen()) return;
	const bool bCovered = Controller && Controller->IsFading();
	const bool bStill = bDraw && Director && Director->IsFightOn() && Director->GetSim().Player().bStill;
	Clock += Seconds;
	SinceShot += Seconds;
	SinceCall += Seconds;
	SinceEmpty += Seconds;
	if (!bCovered || !bDraw)
	{
		DrawAlpha = FMath::Clamp(DrawAlpha + (bDraw ? Seconds / LFTuning::DrawSeconds : -Seconds / LFTuning::HolsterSeconds), 0.f, 1.f);
	}
	Sight = Owner->GetControlRotation().Vector();
	Tremor = 0;
	if (bStill)
	{
		const FLFFightSim& Sim = Director->GetSim();
		const TArray<FVector>& Path = Sim.Preview().Points;
		if (Path.Num() > 1) Sight = (Path[1] - Path[0]).GetSafeNormal();
		Tremor = 1 - FMath::SmoothStep(0.f, 1.1f, Sim.Player().BreathLeft);
	}
	if (SinceShot < LFTuning::RecoilSeconds) Sight = Committed;
	const bool bAim = (bStill && DrawAlpha >= 0.76f) || SinceShot < LFTuning::RecoilSeconds;
	Raise = FMath::Clamp(Raise + (bAim ? Seconds : -Seconds) / LFTuning::RaiseSeconds, 0.f, 1.f);
	Move(Seconds);
	Perform(Game->GetRecord());
	if (bProfile)
	{
		Cost += FPlatformTime::Seconds() - Start;
		if (++Samples % 150 == 0)
		{
			UE_LOG(LogTemp, Display, TEXT("Haldane animation + component updates: %.3f ms mean over %d samples"), Cost * 1000 / Samples, Samples);
		}
	}
}
