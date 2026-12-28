#include "Player/LFArmMotion.h"

#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"

bool FLFArmMotion::Load(const TCHAR* Filename, int32 Source, TArrayView<FLFArmMotion> Tracks)
{
	const FString Path = FPaths::ProjectContentDir() / TEXT("Gunslinger/Motion") / Filename;
	TArray<uint8> Bytes;
	if (!FPaths::FileExists(Path) || !FFileHelper::LoadFileToArray(Bytes, *Path)) return false;
	FMemoryReader Reader(Bytes);
	int32 Magic = 0, Kind = 0, Count = 0;
	Reader << Magic << Kind << Count;
	if (Magic != 0x314d5241 || Kind != Source || Count != Tracks.Num()) return false;
	TArray<FLFArmMotion> Loaded;
	for (int32 I = 0; I < Count; ++I)
	{
		int32 Frames = 0;
		Reader << Frames;
		if (Frames < 4 || Frames > 120) return false;
		auto& Sequence = Loaded.AddDefaulted_GetRef().Keys;
		for (int32 N = 0; N < Frames; ++N)
		{
			FLFArmKey& K = Sequence.AddDefaulted_GetRef();
			Reader << K.X << K.Side << K.Z << K.Pitch << K.Elbow << K.Yaw << K.Lean << K.Finger;
			if (Reader.IsError()) return false;
			for (float V : {K.X, K.Side, K.Z, K.Pitch, K.Elbow, K.Yaw, K.Lean, K.Finger})
			{
				if (!FMath::IsFinite(V) || FMath::Abs(V) > 180.f) return false;
			}
			if (!(Source == 1 && I == 2) && (FMath::Abs(K.X) > 1.1f || FMath::Abs(K.Z) > 1.1f || FMath::Abs(K.Pitch) > 1.1f)) return false;
		}
	}
	if (!Reader.AtEnd()) return false;
	for (int32 I = 0; I < Count; ++I) Tracks[I] = MoveTemp(Loaded[I]);
	return true;
}

FLFArmKey FLFArmMotion::Sample(float T) const
{
	if (Keys.IsEmpty()) return {};
	const float At = FMath::Clamp(T, 0.f, 1.f) * (Keys.Num() - 1);
	const int32 Index = FMath::FloorToInt(At);
	const FLFArmKey& A = Keys[Index];
	const FLFArmKey& B = Keys[FMath::Min(Index + 1, Keys.Num() - 1)];
	const float U = At - Index;
	return {FMath::Lerp(A.X, B.X, U), FMath::Lerp(A.Side, B.Side, U),
		FMath::Lerp(A.Z, B.Z, U), FMath::Lerp(A.Pitch, B.Pitch, U),
		FMath::Lerp(A.Elbow, B.Elbow, U), FMath::Lerp(A.Yaw, B.Yaw, U),
		FMath::Lerp(A.Lean, B.Lean, U), FMath::Lerp(A.Finger, B.Finger, U)};
}
