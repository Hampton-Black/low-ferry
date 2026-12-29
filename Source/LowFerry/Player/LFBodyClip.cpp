#include "Player/LFBodyClip.h"

#include "Engine/SkeletalMesh.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"

void FLFBodyClip::Sample(float Phase, float Weight, TArray<FTransform>& Out, bool bLoop) const
{
	if (Weight <= 0.0f || Pelvis.IsEmpty()) return;
	const float Time = bLoop ? FMath::Frac(Phase) * Pelvis.Num() : FMath::Clamp(Phase, 0.f, 1.f) * (Pelvis.Num() - 1);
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

bool FLFBodyClip::Load(const FReferenceSkeleton& Rig, const TCHAR* File, TArrayView<FLFBodyClip> Tracks)
{
	// LFM1: named bones, then each clip's frame count, stride, hip track and frame-major quaternions.
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectContentDir() / TEXT("Gunslinger/Motion") / File))) return false;
	FMemoryReader R(Bytes);
	int32 Magic = 0, Bones = 0, Clips = 0;
	R << Magic << Bones << Clips;
	if (R.IsError() || Bones < 2 || Magic != 0x314d464c || Bones != Rig.GetNum() || Clips != Tracks.Num()) return false;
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
	for (FLFBodyClip& Clip : Tracks)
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
	return R.AtEnd();
}
