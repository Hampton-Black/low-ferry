#pragma once

#include "CoreMinimal.h"
#include "Rules/LFTypes.h"

/** The kinds of thing the player can walk up to and press E on. */
enum class ELFInteractKind : uint8
{
	/** Id is an ELFTownsperson. */
	Townsperson,
	/** One of the four men, in town after the fight. Id is an ELFMan. */
	Man,
	/** Something to look at. Id is an ELFReadable. The closet door and the ticket hut door are readables that turn into doors once the fight is over. */
	Readable,
	/** The payphone in the laundromat. */
	Phone,
	/** The way back from the laundromat to the telegraph office. */
	LaundromatExit
};

/** One place the player can press E. The town owns the list and keeps bEnabled current. */
struct FLFInteractPoint
{
	ELFInteractKind Kind = ELFInteractKind::Readable;
	int32 Id = 0;
	/** Where it is, at about chest height. */
	FVector Location = FVector::ZeroVector;
	/** A clear spot on the floor about 150 cm away from which it can be used, for scripted runs. */
	FVector StandFeet = FVector::ZeroVector;
	/** What the prompt says after the key: "Talk to Captain Bray", "Look at the photograph", "Try the door". Must never name a forgotten man. */
	FString Label;
	bool bEnabled = true;
};
