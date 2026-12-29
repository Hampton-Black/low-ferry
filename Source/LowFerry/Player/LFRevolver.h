#pragma once

#include "CoreMinimal.h"

/** Local centimetres on the revolver frame. The same weapon fits either right hand. */
namespace LFRevolver
{
	inline const FVector Bore(25.6, 0, 5.88);
	inline const FVector Cylinder(7.7, 0, 4.5);
	inline const FVector Hammer(1.35, 0, 3.35);
	inline const FVector Trigger(4.15, 0, 2.45);
	inline const FTransform WristInGrip(FQuat(-.071, -.008, .997, -.030).GetNormalized(), FVector(-9.4, 1.35, -.85));
}
