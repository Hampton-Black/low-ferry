#include "Misc/AutomationTest.h"
#include "Rules/LFDeckLayout.h"
#include "Rules/LFTraversal.h"
#include "Rules/LFTuning.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFLoadTest, "LowFerry.Rules.Traversal.Faces", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFLoadTest::RunTest(const FString& Parameters)
{
	const FVector Start = LFDeck::PlayerStartFeet();
	const FVector In = FRotator(0, LFDeck::PlayerStartYaw(), 0).Vector();
	const FLFLoadFace Face = LFTraversal::FindLoad(Start, In);
	TestTrue(TEXT("the first load faces the player"), Face.CanCross() && Face.CanShelter());
	TestFalse(TEXT("turning away releases cover"), LFTraversal::FindLoad(Start, -In).CanShelter());
	TestFalse(TEXT("no vault from the top"), LFTraversal::FindLoad(Start + FVector::UpVector * Face.Height, In).CanCross());
	TestFalse(TEXT("no vault at shoulder height off the end"), LFTraversal::FindLoad(Start + FVector::RightVector * (Face.Room - 5), In).CanCross());
	TestFalse(TEXT("no vault from too far away"), LFTraversal::FindLoad(Start - In * LFTuning::VaultReach, In).CanCross());
	const FLFLoadFace Oblique = LFTraversal::FindLoad(Start, In.RotateAngleAxis(47.0, FVector::UpVector));
	TestTrue(TEXT("an oblique sightline shelters without taking over jump"), Oblique.CanShelter() && !Oblique.CanCross());
	int32 Turned = 0;
	for (const FLFShape& Piece : LFDeck::StaticShapes())
	{
		if (!LFDeck::IsCargo(Piece) || FMath::IsNearlyZero(Piece.YawDegrees)) continue;
		const FVector Normal = FRotator(0, Piece.YawDegrees, 0).Vector();
		FVector Feet = Piece.Center + Normal * (Piece.HalfSize.X + 45);
		Feet.Z = LFDeck::FloorZ;
		const FLFLoadFace Side = LFTraversal::FindLoad(Feet, -Normal);
		TestTrue(TEXT("rotated loads use their local face"), Side.CanShelter() && Side.Through.Equals(-Normal, 0.01));
		++Turned;
	}
	TestTrue(TEXT("rotated loads present"), Turned > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFVaultTest, "LowFerry.Rules.Traversal.Plant", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFVaultTest::RunTest(const FString& Parameters)
{
	FLFLoadFace Face = LFTraversal::FindLoad(LFDeck::PlayerStartFeet(), FRotator(0, LFDeck::PlayerStartYaw(), 0).Vector());
	for (double Gap : {34.0, 70.0, double(LFTuning::VaultReach)})
	{
		Face.Gap = Gap;
		for (bool bRun : {false, true})
		{
			TestTrue(TEXT("start without a pop"), Face.Offset(0, bRun).IsNearlyZero());
			TestTrue(TEXT("land beyond the load"), Face.Offset(1, bRun).Equals(Face.Through * (Gap + Face.Depth + LFTuning::VaultLanding), .01));
			double Last = 0;
			for (int32 I = 0; I <= 120; ++I)
			{
				const FVector P = Face.Offset(I / 120.f, bRun);
				const double Across = P.Dot(Face.Through);
				TestTrue(TEXT("forward and above the floor"), Across + .001 >= Last && P.Z >= -.001);
				if (Across >= Gap && Across <= Gap + Face.Depth)
				{
					TestTrue(TEXT("boots clear the load"), P.Z > .97 * Face.Height);
				}
				Last = Across;
			}
		}
	}
	return true;
}

#endif
