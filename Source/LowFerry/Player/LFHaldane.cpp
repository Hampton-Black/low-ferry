#include "Player/LFHaldane.h"

#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Fight/LFFightDirector.h"
#include "Fight/LFShowdown.h"
#include "Materials/MaterialInterface.h"
#include "Game/LFGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"
#include "Player/LFPlayerCharacter.h"
#include "Player/LFPlayerController.h"
#include "Player/LFRevolver.h"
#include "Rules/LFNightRecord.h"
#include "Rules/LFTuning.h"

namespace LFHaldanePrivate
{
	// Actor coordinates measured from the soles, in cm. The imported skeleton faces +Y.
	const FTransform MeshToFeet(FRotator(0, -90, 0));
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

void ULFHaldane::ToActor(int32 I)
{
	Pose[I] = Local[I] * (Parent[I] < 0 ? LFHaldanePrivate::MeshToFeet : Pose[Parent[I]]);
}

bool ULFHaldane::Build(ALFPlayerCharacter& Player)
{
	using namespace LFHaldanePrivate;
	USkeletalMesh* Skin = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Gunslinger/SK_Haldane.SK_Haldane"));
	if (!Skin || !FLFBodyClip::Load(Skin->GetRefSkeleton(), TEXT("Haldane.lfm"), MakeArrayView(Motion))
		|| Motion[17].Pelvis.Num() != 1) return false;
	bTravelClips = FLFBodyClip::Load(Skin->GetRefSkeleton(), TEXT("Traversal.lfm"), MakeArrayView(Traverse));
	if (!bTravelClips) UE_LOG(LogTemp, Warning, TEXT("Traversal tracks unavailable. Haldane will use the original gait set."));
	UStaticMesh* Weapon = Metal(TEXT("Revolver"));
	UStaticMesh* Drum = Metal(TEXT("Cylinder"));
	UStaticMesh* Spur = Metal(TEXT("Hammer"));
	UStaticMesh* Bow = Metal(TEXT("Trigger"));
	LiveMesh = Metal(TEXT("Cartridge"));
	SpentMesh = Metal(TEXT("Case"));
	if (!Weapon || !Drum || !Spur || !Bow || !LiveMesh || !SpentMesh) return false;

	Owner = &Player;
	FLFArmMotion::Load(TEXT("Rokoko.lfarm"), 1, MakeArrayView(Rokoko));
	FLFArmMotion::Load(TEXT("Cosindra.lfarm"), 2, MakeArrayView(Cosindra));
	const FReferenceSkeleton& Rig = Skin->GetRefSkeleton();
	IndexFinger = Rig.FindBoneIndex(TEXT("index_01_r"));
	Thumb = Rig.FindBoneIndex(TEXT("thumb_01_r"));
	Upper = Rig.FindBoneIndex(TEXT("upperarm_r"));
	Lower = Rig.FindBoneIndex(TEXT("lowerarm_r"));
	Hand = Rig.FindBoneIndex(TEXT("hand_r"));
	for (int32 I = 0; I < 2; ++I)
	{
		Support[I] = Rig.FindBoneIndex(I ? TEXT("hand_r") : TEXT("hand_l"));
		Knuckle[I] = Rig.FindBoneIndex(I ? TEXT("middle_01_r") : TEXT("middle_01_l"));
		Distal[I] = Rig.FindBoneIndex(I ? TEXT("middle_03_r") : TEXT("middle_03_l"));
		if (Support[I] < 0 || Knuckle[I] < 0 || Distal[I] < 0) bTravelClips = false;
	}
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
	Cylinder = Add(Drum, Frame, LFRevolver::Cylinder);
	Hammer = Add(Spur, Frame, LFRevolver::Hammer);
	Trigger = Add(Bow, Frame, LFRevolver::Trigger);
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

void ULFHaldane::SelectTake(bool bTakeB)
{
	bSelectedB = bTakeB && HasTakeB();
	if (Clock == 0) TakeWeight = bSelectedB ? 1.f : 0.f;
	if (bTakeB && !bSelectedB) UE_LOG(LogTemp, Warning, TEXT("Rokoko arm tracks unavailable. Continuing with A."));
	UE_LOG(LogTemp, Display, TEXT("Haldane animation %s, draw %s"), bSelectedB ? TEXT("B / Rokoko") : TEXT("A / original"),
		bSelectedB && HasDrawClip() ? TEXT("Cosindra") : TEXT("procedural"));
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
FVector ULFHaldane::Tip() const { return Frame->GetComponentTransform().TransformPosition(LFRevolver::Bore); }

void ULFHaldane::Draw(bool bOut)
{
	bDraw = bOut;
}

void ULFHaldane::Restart()
{
	DrawAlpha = Raise = Travel = Run = Step = Tremor = Turn = FeetLag = PivotAngle = 0;
	Sprint = Bank = Low = AirMix = AirSeconds = 0;
	bWasAirborne = bLongJump = bWasVault = false;
	SinceLand = 10;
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
	CallFrom = Rokoko[0].Sample(Raise);
	SinceCall = 0;
	SinceShot = SinceEmpty = 10;
}

void ULFHaldane::SetIron(bool bKa, bool bQuick)
{
	if (!Bronze) Bronze = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ferry/M_Bronze.M_Bronze"));
	UStaticMeshComponent* const Parts[] = { Frame, Cylinder, Hammer, Trigger };
	const bool bFirst = Steel.IsEmpty();
	int32 Next = 0;
	for (UStaticMeshComponent* Part : Parts)
	{
		for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot, ++Next)
		{
			if (bFirst) Steel.Add(Part->GetMaterial(Slot));
			// The grip keeps its wood and the sights their dark.
			const FString Name = Steel[Next] ? Steel[Next]->GetName() : FString();
			if (Name.Contains(TEXT("Blued")) || Name.Contains(TEXT("Steel")))
			{
				Part->SetMaterial(Slot, bKa && Bronze ? Bronze.Get() : Steel[Next].Get());
			}
		}
	}
	LastSlot = 0;
	SinceShot = 10;
	if (bQuick)
	{
		// One gun goes home as the other clears leather. Only the second is worth seeing.
		DrawAlpha = FMath::Min(DrawAlpha, 0.60f);
		Raise = FMath::Min(Raise, 0.25f);
	}
}

void ULFHaldane::Empty()
{
	SinceEmpty = 0;
}

void ULFHaldane::Move(float Seconds)
{
	// The rig is measured up from the soles, including when the capsule resizes.
	Body->SetRelativeLocation(Owner->GetFeetLocation() - Owner->GetActorLocation());
	Low = Owner->LowPose();
	Bank = Owner->LeanSide();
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
	const float Forward = 1 - FMath::SmoothStep(45.f, 86.f, FMath::Abs(Bearing));
	const float SprintT = FMath::SmoothStep(LFTuning::SprintBlendStart, LFTuning::PlayerSpeed, Speed) * Forward;
	Sprint = bTravelClips ? FMath::Lerp(Sprint, SprintT, Approach) : 0;
	const float Diagonal = FMath::Min(1.f, FMath::Abs(Bearing) / 45.f);
	const int32 Fast = Bearing < 0 ? 9 : 11;
	float Stride = FMath::Lerp(WalkCm, RunCm, Run);
	if (bTravelClips)
	{
		Stride = FMath::Lerp(Stride, FMath::Lerp(Traverse[10].Stride, Traverse[Fast].Stride, Diagonal), Sprint);
		Stride = FMath::Lerp(Stride, FMath::Lerp(Traverse[1 + A].Stride, Traverse[1 + B].Stride, Side), Low);
	}
	// Each directional loop contains four aligned left-foot contacts.
	Step = FMath::Frac(Step + Seconds * Speed / (4 * FMath::Max(1.0f, Stride)));
	Motion[0].Sample(Clock * 30 / Motion[0].Pelvis.Num(), 1, Local);

	// Let small changes of view turn the chest over planted boots. At the limit the
	// outside foot lifts, then the other follows. Never steer the capsule or the aim.
	if (Speed < LFTuning::StillMaxSpeed && Low < 0.1f && Owner->GetCharacterMovement()->IsMovingOnGround())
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
	if (!bTravelClips) return;

	auto Pair = [&](int32 First, int32 Second, float Blend, float Weight)
	{
		if (Weight < 0.0001f) return;
		const float Right = Blend * Weight;
		const float Left = (1.f - Blend) * Weight;
		if (Left > 0) Traverse[First].Sample(Step, Left / (1 - Right), Local);
		Traverse[Second].Sample(Step, Right, Local);
	};
	Pair(10, Fast, Diagonal, Sprint);
	if (Low > 0)
	{
		const float IdleWeight = Low * (1 - Travel);
		if (IdleWeight > 0)
		{
			const float Amount = IdleWeight / FMath::Max(0.0001f, 1 - Low * Travel);
			Traverse[0].Sample(Clock * 30 / Traverse[0].Pelvis.Num(), Amount, Local);
		}
		Pair(1 + A, 1 + B, Side, Low * Travel);
		// A planted change of height uses the recorded bend of both knees. Fade
		// out the transition at either end so reversing midway remains continuous.
		const bool bDown = Owner->GoingLow();
		Traverse[bDown ? 12 : 13].Sample(bDown ? Low : 1 - Low, 4 * Low * (1 - Low) * (1 - Travel), Local, false);
	}
	const bool bOver = Owner->IsVaulting();
	const bool bAir = bOver || Owner->GetCharacterMovement()->IsFalling();
	if (bAir)
	{
		if (!bWasAirborne)
		{
			AirSeconds = AirMix = 0;
			bLongJump = Speed > LFTuning::WalkSpeed * 0.65f;
		}
		bWasVault = bOver;
		AirSeconds += Seconds;
		AirMix = FMath::Min(1.f, AirMix + Seconds * 11);
		if (bOver)
		{
			Traverse[Owner->IsRunningVault() ? 20 : 19].Sample(Owner->VaultPhase(), AirMix, Local, false);
			// Face across the load as he plants, even when the camera turns mid-vault.
			const float Phase = Owner->VaultPhase();
			const float Square = FMath::SmoothStep(0.f, .22f, Phase) * (1.f - FMath::SmoothStep(.53f, .98f, Phase));
			const double ToLoad = Owner->GetActorQuat().UnrotateVector(Owner->VaultDirection()).Rotation().Yaw;
			Local[1].SetRotation(FRotator(0, ToLoad * Square, 0).Quaternion() * Local[1].GetRotation());
		}
		else
		{
			const float Up = LFTuning::JumpImpulse;
			const float T = FMath::Clamp((Up - float(Velocity.Z)) / (2 * Up), 0.f, 1.f);
			Traverse[bLongJump ? 15 : 14].Sample(T, AirMix, Local, false);
			Traverse[16].Sample(AirSeconds * 30 / Traverse[16].Pelvis.Num(), FMath::SmoothStep(1.f, 1.4f, -float(Velocity.Z) / Up), Local);
		}
	}
	else
	{
		SinceLand = bWasAirborne ? 0.f : SinceLand + Seconds;
		const float T = SinceLand / LFTuning::LandingSeconds;
		if (T < 1)
		{
			const float Weight = (1 - FMath::SmoothStep(0.14f, 1.f, T)) * (1 - Low);
			Traverse[bLongJump && !bWasVault ? 18 : 17].Sample(T, Weight, Local, false);
		}
	}
	bWasAirborne = bAir;
}

void ULFHaldane::PlantOnLoad()
{
	// The reference vault was captured on a metre-high box. Align the performance
	// with the real lid for the contact frames only. The capsule keeps its sweep.
	const int32 Side = Owner->IsRunningVault() ? 1 : 0;
	const float At = Owner->VaultPhase() * (Traverse[19 + Side].Pelvis.Num() - 1);
	const float Release = Side ? 10.f : 13.f;
	const float Weight = FMath::SmoothStep(3.6f, 6.f, At) * (1.f - FMath::SmoothStep(Release, Release + 2.f, At));
	if (Weight <= 0.f) return;
	const FVector Palm = Pose[Knuckle[Side]].GetLocation();
	const double Bottom = FMath::Min3(Palm.Z - 2.4, Pose[Distal[Side]].GetLocation().Z - 1.5,
		Pose[Support[Side]].GetLocation().Z - 3.1);
	const FVector Aim = Owner->GetActorQuat().UnrotateVector(Owner->VaultPlant() - Owner->GetFeetLocation());
	const FVector Shift = Aim - FVector(Palm.X, Palm.Y, Bottom);
	Body->SetRelativeLocation(Body->GetRelativeLocation() + Shift.GetClampedToMaxSize(23.) * Weight);
}

void ULFHaldane::SetCylinder(const ELFChamber* Chambers, float Cock)
{
	int32 Next = LFChamberCount - 1;
	for (int32 I = 0; I < LFChamberCount; ++I)
	{
		const ELFChamber State = Chambers[I];
		if (State == ELFChamber::Live) Next = FMath::Min(Next, I);
		UStaticMesh* Mesh = State == ELFChamber::Spent ? SpentMesh.Get() : LiveMesh.Get();
		if (Brass[I]->GetStaticMesh() != Mesh) Brass[I]->SetStaticMesh(Mesh);
		const bool bHasBrass = State != ELFChamber::Empty;
		if (Brass[I]->IsVisible() != bHasBrass) Brass[I]->SetVisibility(bHasBrass);
	}
	const bool bLoaded = Next < LFChamberCount - 1;
	const float Slot = FMath::Lerp(float(LastSlot), float(Next), Cock);
	// A reload spins it round as the thumb feeds it.
	Cylinder->SetRelativeRotation(FRotator(0, 0, -60 * Slot - 720 * FMath::SmoothStep(0.f, 1.f, Loading)));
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
	const float Glance = FMath::Max(FMath::SmoothStep(0.0f, 0.3f, CheckTime) * (1 - FMath::SmoothStep(0.55f, 1.0f, CheckTime)),
		// He tips it over and looks down at it for as long as a reload takes.
		FMath::SmoothStep(0.0f, 0.14f, Loading) * (1 - FMath::SmoothStep(0.9f, 1.0f, Loading)));
	const float Breath = FMath::Sin(Clock * (2 * UE_PI / LFTuning::AimLoopSeconds));
	const float Aim = FMath::SmoothStep(0.f, 1.f, Raise);
	// A is the committed Milestone 2 gesture. B blends captured arm trajectories before
	// the same grip constraint. Neither branch waits for a clip on a committed shot.
	const float B = FMath::SmoothStep(0.f, 1.f, TakeWeight);
	const float Quick = HasDrawClip() ? B : 0;
	const float DrawT = FMath::Clamp((DrawAlpha - Contact) / (1.f - Contact), 0.f, 1.f);
	const FLFArmKey Lead = Cosindra[0].Sample(DrawAlpha / Contact);
	const FLFArmKey PullOut = Cosindra[1].Sample(DrawT);
	const float Grip = FMath::Lerp(FMath::SmoothStep(0.f, Contact, DrawAlpha), Lead.X, 0.65f * Quick);
	FLFArmKey Lift = Rokoko[0].Sample(Raise);
	if (SinceCall < LFTuning::CapturedLowerSeconds)
	{
		// A name can interrupt a half-lift. Start the descent at the actual wrist,
		// elbow and shoulder pose, even if the barrel got there before the hand.
		const float T = SinceCall / LFTuning::CapturedLowerSeconds;
		Lift = Rokoko[1].Sample(T);
		const float Keep = 1.f - FMath::SmoothStep(0.f, 0.45f, T);
		Lift.X *= CallFrom.X;
		Lift.Z *= CallFrom.Z;
		Lift.Pitch *= CallFrom.Pitch;
		Lift.Side = Lift.Side * CallFrom.X + CallFrom.Side * Keep;
		Lift.Yaw = Lift.Yaw * CallFrom.X + CallFrom.Yaw * Keep;
		Lift.Elbow = Lift.Elbow * CallFrom.X + CallFrom.Elbow * Keep;
		Lift.Lean = Lift.Lean * CallFrom.X + CallFrom.Lean * Keep;
		Lift.Finger = Lift.Finger * CallFrom.X + CallFrom.Finger * Keep;
	}
	// Accelerate the impact and leave more of the quarter-second for the follow-through.
	const FLFArmKey FirePose = Rokoko[2].Sample(1.f - FMath::Square(1.f - FMath::Min(Shot, 1.f)));
	const float ReachB = Lift.X;
	const float AimBody = FMath::Lerp(Aim, ReachB, B);
	// The source turns into a fully extended shot. Keep the near shoulder
	// behind the wrist until the barrel is clear of Haldane's belt.
	const float ShoulderTurn = FMath::SmoothStep(0.22f, 0.63f, DrawT);
	const float DrawYaw = Quick * FMath::Clamp(Lead.Yaw + ShoulderTurn * PullOut.Yaw, -14.f, 14.f);
	const float Twist = DrawYaw + B * (Lift.Yaw + FirePose.Yaw) * 0.58f;
	const float Tilt = B * (-Lift.Lean - FirePose.Lean) + Quick * FMath::Clamp(-Lead.Lean - ShoulderTurn * PullOut.Lean, -4.f, 4.f);
	const FVector Direction = Owner->GetActorQuat().UnrotateVector(Sight);
	const FRotator Look = Direction.Rotation();
	const float Pitch = FMath::Clamp(float(Look.Pitch), -78.f, 78.f);

	// Lead a turn with the head. Keep his gaze up through a call and let it drop on an empty click.
	// Settle a shoulder into the shot without tipping the horizon or the sight line.
	const float Cant = Bank * LFTuning::AimCantDegrees * AimBody;
	const float Tuck = Low * DrawAlpha;
	const FRotator Back(AimBody * (Pitch * 0.22 - 3 + Breath * 0.40) + Kick * 2 * (1 - B) - Speak * 2 + Tilt - Tuck * 6,
		FeetLag + Turn * 0.4 - AimBody * (12 + B * 9) + Twist - Cant * 0.8 + Tuck * 11, -B * 2.5f * AimBody - Cant);
	const FRotator Head(AimBody * Pitch * 0.36 - Glance * 18 - Tilt * 0.7 + Tuck * 6,
		Turn * 0.6 + AimBody * (12 + B * 9) + Glance * 17 - Twist + Cant * 0.8 - Tuck * 11, 0.62 * Cant);
	for (int32 I = 0; I < Local.Num(); ++I)
	{
		ToActor(I);
		if (I == Spine || I == Neck)
		{
			Pose[I].SetRotation((I == Spine ? Back : Head).Quaternion() * Pose[I].GetRotation());
			Local[I] = Pose[I].GetRelativeTransform(Pose[Parent[I]]);
		}
	}

	if (Owner->IsVaulting()) PlantOnLoad();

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
		const FTransform Original = Mix(Gun, Mix(Ready, Raised, Aim * (1 - Glance)), Present);
		if (B > 0.f)
		{
			// The hand leads the barrel. Preserve the captured differences in extension,
			// height and rotation, with a common hard point at full aim.
			const FVector AtRest(30 - Speak * 14 - Glance * 2, 25 + Speak * 3, 109 - Speak * 17 + Glance * 23 + 0.7 * Breath);
			const FVector Extended = Shoulder + Along.Vector() * 61.5 + FVector(0, -6, 3 + Sway);
			FVector At = FMath::Lerp(AtRest, Extended, ReachB * (1 - Glance));
			At.Z = FMath::Lerp(AtRest.Z, Extended.Z, Lift.Z * (1 - Glance));
			At.Y += Lift.Side;
			At += Along.RotateVector(FVector(FirePose.X, FirePose.Side, FirePose.Z));
			const float Angle = FMath::Lerp(-44.f - 24.f * Speak + 38.f * Glance,
				Pitch + Sway, Lift.Pitch * (1 - Glance));
			const FTransform Carry(FRotator(Angle + FirePose.Pitch, FMath::Lerp(-3., Look.Yaw, ReachB),
				-Glance * 58 - FirePose.Elbow), At);
			FTransform Captured = Mix(Gun, Carry, Present);
			if (HasDrawClip())
			{
				// The leather dictates clearance, even when the source hand lifts late.
				const float LiftOut = FMath::SmoothStep(0.f, 0.46f, DrawT) *
					FMath::Lerp(0.65f, 1.f, FMath::Clamp(PullOut.Z, 0.f, 1.f));
				const float Leave = FMath::SmoothStep(0.40f, 1.f, DrawT);
				const float Forward = FMath::Clamp(PullOut.X, 0.f, 1.f) * FMath::SmoothStep(0.28f, 0.76f, DrawT);
				const float RotateOut = FMath::Clamp(PullOut.Pitch, 0.f, 1.f) * FMath::SmoothStep(0.35f, 0.68f, DrawT);
				const FVector ClearAt = Belt.GetLocation() - Belt.GetUnitAxis(EAxis::X) * (21.5 * LiftOut);
				FVector Flight = FMath::Lerp(ClearAt, At, Forward);
				Flight.Y += FMath::SmoothStep(0.20f, 0.47f, DrawT) *
					(FMath::Clamp(PullOut.Side, -2.f, 6.f) + 4 * LiftOut * (1 - Leave));
				Flight.Z = FMath::Lerp(ClearAt.Z, At.Z, Leave);
				Captured = FTransform(FQuat::Slerp(Belt.GetRotation(), Carry.GetRotation(), RotateOut), Flight);
			}
			Gun = Mix(Original, Captured, B);
		}
		else Gun = Original;
		// Keep the gun on the near side of the crate, away from the planting palm.
		const float FoldIn = FMath::Max(Low, Owner->IsVaulting() ? AirMix : 0.f);
		if (FoldIn > 0)
		{
			const FTransform Close(FRotator(-53, -8, 10), Shoulder + FVector(13, 10, -16));
			Gun = Mix(Gun, Close, FoldIn * Present * (1 - Aim));
		}
	}

	// Solve a two-link arm in actor space. Both Manny right arm bones run along local -X.
	// Move the grip with an unreachable wrist rather than stretching the skin.
	if (Grip > 0)
	{
		const FTransform Target = LFRevolver::WristInGrip * Gun;
		const double Arm = Local[Lower].GetTranslation().Length();
		const double Forearm = Local[Hand].GetTranslation().Length();
		const FVector Offset = Target.GetLocation() - Shoulder;
		const FVector Axis = Offset.GetSafeNormal();
		const double D = FMath::Clamp(Offset.Size(), FMath::Abs(Arm - Forearm) + 1, Arm + Forearm - 0.6);
		const FVector Wrist = Shoulder + Axis * D;
		const float Flare = B * (Lift.Elbow + FirePose.Elbow) + Quick * (Lead.Elbow + PullOut.Elbow);
		// Keep the elbow behind the grip while the forearm folds tight.
		// A downward bend target here can align with the wrist and flip the arm.
		const float Fold = Quick * (1.f - FMath::SmoothStep(0.34f, 0.78f, DrawT));
		const FVector Pole(-1.0 + AimBody * 0.72 - Fold, 0.72 + FMath::Clamp(Flare * 0.08f, -0.38f, 0.67f), -1.0 + Fold);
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
		const FQuat Palm = LFRevolver::WristInGrip.GetRotation();
		Curl(IndexFinger, Palm * FQuat(Motion[17].Pose[Parent[IndexFinger]]),
			FRotator(-Grip * (8 + 8 * Pull) + Grip * B * FMath::Clamp(Lift.Finger + FirePose.Finger, -6.f, 6.f),
				-Grip * (4 + 12 * Pull), 0));
		Curl(Thumb, Palm, FRotator(ThumbRock * 16, ThumbRock * 8, 0));
		if (InHand()) Gun.AddToTranslation(Wrist - Target.GetLocation());
	}
	Frame->SetRelativeLocationAndRotation(Gun.GetLocation() + Body->GetRelativeLocation(), Gun.GetRotation());
	const ALFGameMode* Game = Owner->GetWorld()->GetAuthGameMode<ALFGameMode>();
	const ALFShowdown* Duel = Game ? Game->GetShowdown() : nullptr;
	SetCylinder(Duel ? Duel->Chambers() : Night.Chambers, Cock);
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
	TakeWeight = FMath::FInterpConstantTo(TakeWeight, bSelectedB ? 1.f : 0.f, Seconds, 1.f / LFTuning::TakeBlendSeconds);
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
	const ALFShowdown* Duel = Game->GetShowdown();
	Loading = Duel ? Duel->ReloadAlpha() : 0.f;
	const bool bGunUp = Duel && Duel->IsGunUp();
	if (bGunUp) Sight = Duel->GunSight();
	if (SinceShot < LFTuning::RecoilSeconds) Sight = Committed;
	const bool bAim = ((bStill || bGunUp) && DrawAlpha >= 0.76f) || SinceShot < LFTuning::RecoilSeconds;
	Raise = FMath::Clamp(Raise + (bAim ? Seconds : -Seconds) / LFTuning::RaiseSeconds, 0.f, 1.f);
	// His boots keep to the clock his body is moving on. In Ka-Focus that is not the real one.
	Move(Seconds * Owner->GetActorTimeDilation());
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
