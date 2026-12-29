#include "World/LFFerrySet.h"

#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Actor.h"
#include "LowFerry.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Rules/LFDeckLayout.h"
#include "Rules/LFNightRecord.h"
#include "Rules/LFTuning.h"
#include "World/LFShapeKit.h"

namespace LFFerrySetPrivate
{
	// The props get their positions and dimensions from the solver. Each box was
	// modelled at a specific nominal size, with a little overhang for straps and trim.
	constexpr double CrateDepth = 60.0;
	const FLinearColor Wick(1.0f, 0.49f, 0.21f);
	const FLinearColor Cabin(1.0f, 0.61f, 0.31f);

	// The wall lanterns stand proud of the saloon. Keep the shoulder camera on
	// the deck side of each shade without adding cover or narrowing the door.
	void ClearSconce(AActor* Owner, const FVector& At)
	{
		UBoxComponent* Guard = NewObject<UBoxComponent>(Owner);
		Guard->SetupAttachment(Owner->GetRootComponent());
		Guard->SetWorldLocation(At);
		Guard->InitBoxExtent(FVector(23, 25, 32));
		Guard->SetCanEverAffectNavigation(false);
		Guard->SetGenerateOverlapEvents(false);
		Guard->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Guard->SetCollisionResponseToAllChannels(ECR_Ignore);
		Guard->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
		Owner->AddInstanceComponent(Guard);
		Guard->RegisterComponent();
	}

	void Spill(AActor* Owner, FVector At, float Intensity, float Radius, const FLinearColor& Tint)
	{
		if (UPointLightComponent* Lamp = LFShapeKit::AddPointLight(Owner, At, Intensity, Radius, Tint))
		{
			Lamp->SetCastShadows(false);
			Lamp->SetSourceRadius(14.0f);
		}
	}
}

void FLFFerrySet::Build(AActor* Owner)
{
	using namespace LFFerrySetPrivate;
	if (IsBuilt() || FParse::Param(FCommandLine::Get(), TEXT("LFBlockout")))
	{
		return;
	}

	// Preflight the whole kit before covering a single block. All other references
	// are owned by the resulting components after this function returns.
	const TCHAR* Names[] = {
		TEXT("Planking"), TEXT("Hull"), TEXT("Bulwark"), TEXT("Transom"), TEXT("Davit"),
		TEXT("Gangway"), TEXT("Latch"), TEXT("Parlour"), TEXT("PilotHouse"), TEXT("Doors"),
		TEXT("Express"), TEXT("Stores"), TEXT("Freight"), TEXT("Case"), TEXT("Tea"),
		TEXT("Bell"), TEXT("Lantern"), TEXT("ChimneyGlass"), TEXT("Windlass"), TEXT("Drum"),
		TEXT("ChainBed"), TEXT("PaidOut"), TEXT("Shard"), TEXT("Motes"), TEXT("Sky"),
		TEXT("Basin"), TEXT("Shore"), TEXT("Pump"), TEXT("Vanes"), TEXT("Outfit"),
		TEXT("Backbar"), TEXT("Print"), TEXT("Entry"), TEXT("Bourbon"), TEXT("Cloth"),
		TEXT("Bales"), TEXT("Cask")
	};
	TMap<FName, UStaticMesh*> Kit;
	for (const TCHAR* Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Ferry/SM_%s.SM_%s"), Name, Name);
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn);
		if (!Mesh)
		{
			UE_LOG(LogLowFerry, Warning, TEXT("Missing %s. Using the blockout ferry."), *Path);
			return;
		}
		Kit.Add(FName(Name), Mesh);
	}
	Night = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ferry/M_Twilight.M_Twilight"));
	Family = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Family/M_Family.M_Family"));
	Pair = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Family/M_Pair.M_Pair"));
	Three = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Family/T_Family.T_Family"));
	Two = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Family/T_Pair.T_Pair"));
	if (!Night || !Family || !Pair || !Three || !Two)
	{
		return;
	}

	auto Place = [&](FName Key, FVector At, FRotator Turn = FRotator::ZeroRotator,
		FVector Scale = FVector::OneVector, bool bShadows = true)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetStaticMesh(Kit.FindChecked(Key));
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		Part->SetCastShadow(bShadows);
		Part->SetupAttachment(Owner->GetRootComponent());
		Part->SetWorldTransform(FTransform(Turn, At, Scale));
		Owner->AddInstanceComponent(Part);
		Part->RegisterComponent();
		return Part;
	};
	auto Detail = [&](FName Key, FVector At)
	{
		return Place(Key, At, FRotator::ZeroRotator, FVector::OneVector, false);
	};

	const FBox2D Floor = LFDeck::FloorBounds();
	const FVector Centre(Floor.GetCenter(), LFDeck::FloorZ);
	const FVector Head = LFDeck::GangwayTop();
	const FVector Ramp = Head - LFDeck::GangwayBottom();
	const FRotator Straight = FRotator::ZeroRotator;
	const FVector Size(Floor.GetSize().X / 2600.0, Floor.GetSize().Y / 1600.0, 1.0);

	Place(TEXT("Planking"), Centre, Straight, Size);
	Place(TEXT("Hull"), Centre, Straight, Size);
	UStaticMeshComponent* Davit = Place(TEXT("Davit"), Centre, Straight, Size);
	const int32 FlagSlot = Davit->GetMaterialIndex(TEXT("Pennant"));
	if (FlagSlot != INDEX_NONE)
	{
		Pennant = Davit->CreateDynamicMaterialInstance(FlagSlot);
	}
	Place(TEXT("Outfit"), Centre);
	const FVector Bar(Floor.Max.X + 680, Centre.Y, LFDeck::FloorZ);
	Place(TEXT("Backbar"), Bar);
	Print = Detail(TEXT("Print"), Bar + FVector(92.9, 380, 150));
	Entry = Detail(TEXT("Entry"), Bar);
	Bourbon = Place(TEXT("Bourbon"), Bar + FVector(-8, -290, 108.27));
	Cloth = Place(TEXT("Cloth"), Bar + FVector(6, 23, 108.26));
	DressBar(FLFNightRecord());
	Spill(Owner, Bar + FVector(-2, -228, 132), 548.f, 185.f, Wick);
	Spill(Owner, Bar + FVector(-2, 308, 132), 515.f, 180.f, Wick);
	Spill(Owner, Bar + FVector(-73, -14, 206), 1680.f, 334.f, Cabin);
	Place(TEXT("Gangway"), Head - Ramp * 0.5, Ramp.Rotation(),
		FVector(Ramp.Size() / 509.902, LFDeck::GangwayWidth / 220.0, 1.0));
	Latch = Place(TEXT("Latch"), Head);
	Place(TEXT("Parlour"), FVector(Floor.Max.X, Centre.Y, Centre.Z));
	for (const FLFShape& Shape : LFDeck::StaticShapes())
	{
		const FVector At = Shape.Center;
		const FVector Full = Shape.HalfSize * 2.0;
		const bool bWest = At.Y < Centre.Y;
		const FRotator Turn(0.0, Shape.YawDegrees + (bWest ? 180.0 : 0.0), 0.0);
		switch (Shape.Prop)
		{
		case ELFProp::Cover:
		{
			// The long, thin "cover" shapes in the table are the four rail segments.
			if (Full.Y < CrateDepth && Full.X > LFDeck::GangwayWidth)
			{
				Place(TEXT("Bulwark"), At, Turn, Full / FVector(2600, 10, 90));
			}
			else if (Full.X < CrateDepth && Full.Y > LFDeck::GangwayWidth)
			{
				Place(TEXT("Transom"), At, FRotator(0, 90, 0), FVector(Full.Y, Full.X, Full.Z) / FVector(690, 10, 90));
			}
			else if (FMath::IsNearlyEqual(At.Y, LFDeck::PlayerStartFeet().Y))
			{
				Place(TEXT("Express"), At, Straight, Full / FVector(60, 140, 120));
			}
			else
			{
				const bool bOuter = FMath::Abs(At.Y - Centre.Y) > 0.58 * Floor.GetExtent().Y;
				if (Full.X >= Full.Y)
				{
					const TCHAR* Load = bOuter && bWest ? TEXT("Cask") : bOuter != bWest ? TEXT("Tea") : TEXT("Case");
					Place(Load, At, Turn, Full / FVector(80, 80, 130));
				}
				else
				{
					const bool bStern = At.X < Centre.X - Floor.GetExtent().X * 0.3;
					const bool bBales = bStern ? bOuter && bWest : !bOuter;
					const bool bChests = (bStern != bOuter) != bWest;
					const TCHAR* Load = bBales ? TEXT("Bales") : bChests ? TEXT("Stores") : TEXT("Freight");
					Place(Load, At, Turn, Full / FVector(60, 120, 130));
				}
			}
			break;
		}
		case ELFProp::Wheelhouse:
			Place(TEXT("PilotHouse"), At, Straight, Full / 300.0);
			break;
		case ELFProp::Other:
			if (At.X >= Floor.Max.X && Full.Y >= Floor.GetSize().Y)
			{
				Doors = Place(TEXT("Doors"), FVector(At.X, At.Y, LFDeck::FloorZ + 115.0));
			}
			break;
		case ELFProp::Bell:
			Bell = Place(TEXT("Bell"), At, Straight, FVector(Shape.Radius / 36.0));
			break;
		case ELFProp::Lamp:
			Place(TEXT("Lantern"), At, Straight, FVector(Shape.Radius / 22.0), false);
			Glass = Place(TEXT("ChimneyGlass"), At, Straight, FVector(Shape.Radius / 22.0), false);
			for (int32 I = 0; I < LFTuning::FerryShards; ++I)
			{
				Shards.Add(Detail(TEXT("Shard"), At));
				Shards.Last()->SetVisibility(false);
			}
			break;
		case ELFProp::Winch:
			Place(TEXT("Windlass"), At, Straight, Full / FVector(60, 364, 130));
			Drum = Place(TEXT("Drum"), At + FVector(0, 0, 27));
			LooseChain = Place(TEXT("PaidOut"), FVector(At.X, At.Y, LFDeck::FloorZ));
			break;
		case ELFProp::AnchorChain:
			Place(TEXT("ChainBed"), At, Straight, Full / FVector(12, 355, 80));
			break;
		default:
			break;
		}
	}
	// Sky, eroded rim and vented wind pump stay far outside the shootable bounds.
	Sky = Place(TEXT("Sky"), FVector::ZeroVector, Straight, FVector(10), false);
	Sunset = Sky->GetMaterial(0);
	Detail(TEXT("Basin"), FVector::ZeroVector);
	Place(TEXT("Shore"), FVector::ZeroVector);
	Place(TEXT("Pump"), FVector(1360, -2430, 0));
	Vanes = Place(TEXT("Vanes"), FVector(1470, -2430, 978));
	Motes = Detail(TEXT("Motes"), LFDeck::PropCentre(ELFProp::Lamp));

	// Hooded rail lights and saloon sconces leave the centre to the breakable lamp.
	for (const double Side : { -1.0, 1.0 })
	{
		Spill(Owner, Centre + FVector(-1110, 727 * Side, 161), 3550.0f, 590.0f, Wick);
		const FVector Sconce(Floor.Max.X - 40., Centre.Y + 136 * Side, Centre.Z + 183.);
		ClearSconce(Owner, Sconce);
		Spill(Owner, Sconce - FVector(22, 0, 0), 2670.0f, 529.0f, Cabin);
	}

	Breath = NewObject<UPostProcessComponent>(Owner);
	Breath->SetupAttachment(Owner->GetRootComponent());
	Breath->bUnbound = true;
	Breath->BlendWeight = 0.0f;
	Breath->Settings.bOverride_ColorSaturation = true;
	Breath->Settings.ColorSaturation = FVector4(1.0, 0.95, 0.89, 0.65);
	Breath->Settings.bOverride_VignetteIntensity = true;
	Breath->Settings.VignetteIntensity = 0.51f;
	Owner->AddInstanceComponent(Breath);
	Breath->RegisterComponent();
	UE_LOG(LogLowFerry, Display, TEXT("Ferry ready. %d modules over %d deck shapes."), Kit.Num(), LFDeck::StaticShapes().Num());
}

void FLFFerrySet::DressBar(const FLFNightRecord& Record)
{
	if (!Print) return;
	const bool bKnown = !Record.IsForgotten(ELFMan::Teague);
	UMaterialInterface* Image = bKnown ? Family.Get() : Pair.Get();
	if (Print->GetMaterial(0) != Image) Print->SetMaterial(0, Image);
	Entry->SetVisibility(bKnown);
	Bourbon->SetVisibility(Record.IsHere(ELFMan::Teague) && Record.IsReturned(ELFMan::Teague));
}

UTexture2D* FLFFerrySet::Photograph() const
{
	if (!Print) return nullptr;
	return Print->GetMaterial(0) == Family.Get() ? Three.Get() : Two.Get();
}

bool FLFFerrySet::MatchesBar(const FLFNightRecord& Record) const
{
	const bool bKnown = !Record.IsForgotten(ELFMan::Teague);
	return Print && Print->IsVisible() && Print->GetMaterial(0) == (bKnown ? Family.Get() : Pair.Get())
		&& Entry && Entry->IsVisible() == bKnown
		&& Bourbon && Bourbon->IsVisible() == (Record.IsHere(ELFMan::Teague) && Record.IsReturned(ELFMan::Teague));
}

void FLFFerrySet::SetNight(bool bNight)
{
	if (IsBuilt())
	{
		Sky->SetMaterial(0, bNight ? Night.Get() : Sunset.Get());
	}
}

void FLFFerrySet::SetGates(bool bClosed)
{
	if (Latch) Latch->SetVisibility(bClosed);
	if (Doors) Doors->SetVisibility(bClosed);
}

void FLFFerrySet::Refresh(bool bLampOut, bool bWinchTripped)
{
	if (!IsBuilt()) return;
	if (!bLampOut) bGlassPending = false;
	if (!bWinchTripped) bChainPending = false;
	Glass->SetVisibility(!bLampOut || bGlassPending);
	Motes->SetVisibility(!bLampOut || bGlassPending);
	LooseChain->SetVisibility(bWinchTripped && !bChainPending);
	if (!bLampOut && Fragments >= 0.0f)
	{
		Fragments = -1.0f;
		for (UStaticMeshComponent* Shard : Shards) Shard->SetVisibility(false);
	}
	if (!bWinchTripped && Spin >= 0.0f)
	{
		Spin = -1.0f;
		Drum->SetWorldRotation(FRotator::ZeroRotator);
	}
}

bool FLFFerrySet::Matches(bool bLampOut, bool bWinchTripped, bool bInFight) const
{
	return IsBuilt() && Glass && Doors && Latch && LooseChain && Motes && Pennant
		&& Glass->IsVisible() == !bLampOut && Motes->IsVisible() == !bLampOut
		&& LooseChain->IsVisible() == bWinchTripped
		&& Doors->IsVisible() == bInFight && Latch->IsVisible() == bInFight;
}

void FLFFerrySet::OnShot(const FLFShotRecord& Shot)
{
	if (!IsBuilt()) return;
	bGlassPending |= Shot.bPutOutLamp;
	bChainPending |= Shot.bTrippedWinch;
}

bool FLFFerrySet::Contact(ELFProp Prop)
{
	if (!IsBuilt()) return false;
	if (Prop == ELFProp::Bell) Ring = 0.0f;
	if (Prop == ELFProp::Lamp && bGlassPending)
	{
		bGlassPending = false;
		Glass->SetVisibility(false);
		Motes->SetVisibility(false);
		Fragments = 0.0f;
		return true;
	}
	if (Prop == ELFProp::Winch && bChainPending)
	{
		bChainPending = false;
		LooseChain->SetVisibility(true);
		Spin = 0.0f;
		return true;
	}
	return false;
}

void FLFFerrySet::Tick(float Seconds, bool bStill)
{
	if (!IsBuilt()) return;
	Breath->BlendWeight = FMath::FInterpConstantTo(Breath->BlendWeight, bStill ? 1.0f : 0.0f,
		Seconds, 1.0f / LFTuning::FerryBreathBlend);
	// Only ambient movement hangs in the air. The camera and aim are never moved.
	if (!bStill)
	{
		Wind += Seconds;
		if (Pennant)
		{
			// One clock for the pump, suspended dust and both waves in the cloth.
			const float Gust = Wind * 0.81f + 0.112f * FMath::Sin(Wind * 2.71f);
			Pennant->SetScalarParameterValue(TEXT("Wind"), FMath::Frac(Gust));
		}
		Vanes->SetWorldRotation(FRotator(0, 0, 11.0 * Wind + 5.0 * FMath::Sin(Wind * 0.63)));
		if (Motes->IsVisible())
		{
			Motes->SetWorldLocationAndRotation(LFDeck::PropCentre(ELFProp::Lamp)
				+ FVector(18.0 * FMath::Sin(0.56 * Wind), 43.0 * FMath::Cos(0.33 * Wind), -106.0 + 12.0 * FMath::Sin(0.68 * Wind)),
				FRotator(0.0, 1.8 * Wind, 0.0));
		}
	}
	if (Ring >= 0.0f)
	{
		Ring += Seconds;
		// Rotate about the lifting eye, never the centre of the shot volume.
		const float Angle = 5.2f * FMath::Sin(11.3f * Ring) * FMath::Exp(-1.74f * Ring);
		if (Ring > LFTuning::FerryBellSeconds) Ring = -1.0f;
		const FRotator Tilt(Ring < 0.0f ? 0.0f : Angle, 0.0f, 0.0f);
		const FVector Eye(0, 0, 33);
		Bell->SetWorldLocationAndRotation(LFDeck::PropCentre(ELFProp::Bell) + Eye - Tilt.RotateVector(Eye), Tilt);
	}
	if (Spin >= 0.0f)
	{
		Spin += Seconds;
		const float Left = FMath::Max(0.f, 1.0f - Spin / LFTuning::FerryDrumSeconds);
		Drum->SetWorldRotation(FRotator(720.0 * Left * Left, 0.0, 0.0));
		if (Left <= 0.0f) Spin = -1.0f;
	}
	if (Fragments >= 0.0f)
	{
		Fragments += Seconds;
		for (int32 I = 0; I < Shards.Num(); ++I)
		{
			const double T = Fragments;
			const double Arc = 2.399963 * I;
			const double Spread = 14.0 + (47 + (I * 43) % 128) * T;
			const FVector At = LFDeck::PropCentre(ELFProp::Lamp) + FVector(Spread * FMath::Cos(Arc),
				Spread * FMath::Sin(Arc), (105 - (I * 29) % 181) * T - 490.0 * T * T);
			const bool bFlying = At.Z > LFDeck::FloorZ && T < LFTuning::FerryGlassSeconds;
			Shards[I]->SetVisibility(bFlying);
			if (bFlying)
			{
				Shards[I]->SetWorldLocationAndRotation(At, FRotator(527 * T, I * 81, (206 + 29 * I) * T));
			}
		}
		if (Fragments >= LFTuning::FerryGlassSeconds) Fragments = -1.0f;
	}
}
