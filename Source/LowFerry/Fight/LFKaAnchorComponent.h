#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Rules/LFTypes.h"
#include "LFKaAnchorComponent.generated.h"

/**
 * One prepared shot, waiting on something the player can aim at. Investigation opens it: it
 * stays dark until the secret it needs is known. The route is written here, never worked out,
 * so it always ends the same way.
 */
UCLASS()
class ULFKaAnchorComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	/** What the round meets on the way, in order. The first is what the glint sits on. */
	TArray<ELFProp> Hops;
	/** The man whose secret opens it, and whose gun the round ends in. */
	int32 Man = INDEX_NONE;
	/** The strike itself frightens everybody, wherever they are. */
	bool bRattlesAll = false;
	/** Said beside the lock: "Bell, lamp, Odell's gun". */
	FString Label;
	bool bUsed = false;

	/** Places on the first prop a player might see it by. The glint takes the first with a clear view. */
	TArray<FVector> Faces;
	/** Where the glint is now, and whether it can be seen from the eye. Set every frame of focus. */
	FVector Glint = FVector::ZeroVector;
	bool bInView = false;
};
