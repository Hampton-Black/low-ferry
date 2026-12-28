#pragma once

#include "CoreMinimal.h"

/**
 * Plain types shared by every part of the game.
 *
 * Nothing in Rules/ or Story/ may include an engine header beyond CoreMinimal,
 * touch a UObject or read the game world. That is what lets them be unit-tested
 * headless, and what keeps "who is forgotten" a matter of rules alone.
 */

/** The four men who come at dark. The order is fixed: it indexes arrays in the night's record. */
enum class ELFMan : uint8
{
	Teague = 0,
	Pike = 1,
	Marrow = 2,
	Reese = 3
};

inline constexpr int32 LFManCount = 4;
inline int32 LFIndex(ELFMan Man) { return static_cast<int32>(Man); }
inline ELFMan LFManAt(int32 Index) { return static_cast<ELFMan>(Index); }
inline bool LFIsManIndex(int32 Index) { return Index >= 0 && Index < LFManCount; }

/** How a man's fight ended. */
enum class ELFManFate : uint8
{
	/** Still in the fight (or the fight has not happened yet). */
	Standing,
	/** Rattled, heard his secret called, dropped his gun and walked off. Alive and remembered. */
	BackedDown,
	/** The gun was shot out of his hand. He left the deck. Alive and remembered. */
	Disarmed,
	/** Killed. The town forgets him unless the call brings him back. */
	Dead
};

/** The townspeople you can talk to. */
enum class ELFTownsperson : uint8
{
	Bray = 0,
	Nat = 1,
	Hester = 2,
	Ines = 3,
	Tobiah = 4
};

inline constexpr int32 LFTownspersonCount = 5;

/** Where the night has got to. It only moves forward, except that the fight can restart. */
enum class ELFPhase : uint8
{
	/** Walking in. Bray has not given the job yet. */
	Arrive,
	/** The job is taken. Ask around for as long as you like. */
	AskAround,
	/** On the deck, until every man is dead, backed down or disarmed. */
	Fight,
	/** The fight is over. The town has corrected itself and both strange doors are open. */
	Aftermath,
	/** On the phone with the Operator. */
	Call,
	/** The call is over. Walk home and see what the choice did. */
	WalkHome
};

/** One chamber of the revolver. */
enum class ELFChamber : uint8
{
	/** A live round. */
	Live,
	/** A fired round: the casing is still in the gun. */
	Spent,
	/** No round and no casing: the missing sixth, or a cartridge traded away. */
	Empty
};

inline constexpr int32 LFChamberCount = 6;
inline constexpr int32 LFStartingRounds = 5;

/** Who the call brought back. */
enum class ELFReturned : uint8
{
	Nobody,
	Teague,
	Pike,
	Marrow,
	Reese,
	/** Whoever the missing sixth round took: the person from the house with the laid table. */
	OtherLine
};

inline ELFReturned LFReturnedFor(ELFMan Man) { return static_cast<ELFReturned>(LFIndex(Man) + 1); }
inline bool LFReturnedIsMan(ELFReturned Returned) { return Returned >= ELFReturned::Teague && Returned <= ELFReturned::Reese; }
inline ELFMan LFReturnedMan(ELFReturned Returned) { return LFManAt(static_cast<int32>(Returned) - 1); }

/** What a round can touch on the deck. */
enum class ELFProp : uint8
{
	None,
	/** Metal. Bounces. */
	Bell,
	/** Metal. Bounces, and the first hit trips it: the chain runs out and every man is rattled. */
	Winch,
	/** Metal. Bounces. */
	AnchorChain,
	/** Glass. The round passes through; the lamp goes out, the deck goes dark, every man is rattled. */
	Lamp,
	/** Solid. Stops the round. */
	Wheelhouse,
	/** Solid. A crate, a barrel, the rail: stops the round. */
	Cover,
	/** Solid. The deck planks or the ground. */
	Deck,
	/** Solid. Anything else. */
	Other
};

/** How a surface treats a round. */
enum class ELFSurface : uint8
{
	/** Stops the round. */
	Solid,
	/** The round bounces. */
	Metal,
	/** The round passes through. */
	Glass,
	/** A man's body: the round kills him. */
	Man,
	/** A man's gun hand, exposed only while he draws: the round disarms him. */
	GunHand
};

/** The Operator's four moves, from the design doc. */
enum class ELFOperatorMove : uint8
{
	Ask,
	Challenge,
	OfferTrade,
	HangUp
};

/** Who said a line on the phone. */
enum class ELFCallSpeaker : uint8
{
	Operator,
	Haldane,
	/** A line of stage direction, such as the phone ringing. */
	Narration
};

/** One line of the call, as it was said. */
struct FLFCallLine
{
	ELFCallSpeaker Speaker = ELFCallSpeaker::Operator;
	FString Text;
	/** The move behind an Operator line. Meaningless for the other speakers. */
	ELFOperatorMove Move = ELFOperatorMove::Ask;
	/** True when the line came from the AI, false when it was a written line. */
	bool bFromAI = false;
};

/** Things in town you can read or look at. What each one says depends on the night's record. */
enum class ELFReadable : uint8
{
	PopulationSign,
	/** Bray's family photograph, in the saloon. */
	FamilyPhotograph,
	/** Bray's logbook, in the saloon. */
	Logbook,
	/** Hester Pike's photograph of herself and Odell. */
	PikePhotograph,
	/** The lamp in Hester's window. */
	PikeLamp,
	/** The wire pinned on the board in the telegraph office. */
	WireBoard,
	/** The buckets by the well. */
	WellBuckets,
	/** The well itself, chained by Teague. */
	Well,
	/** The table laid for supper in the empty house, seen through its window. */
	LaidTable,
	/** The closet door behind the telegraph counter. */
	ClosetDoor,
	/** The door of the ticket hut at the landing. */
	TicketHutDoor,
	/** The four washing machines in the laundromat, one per man. */
	MachineTeague,
	MachinePike,
	MachineMarrow,
	MachineReese
};
