#include "World/LFStreetSet.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "LowFerry.h"
#include "Rules/LFNightRecord.h"
#include "Rules/LFTuning.h"
#include "World/LFShapeKit.h"
#include "World/LFWellSet.h"

namespace LFStreetPrivate
{
	const FVector Hut(-4400, 600, 0);
	const FVector Sign(-3600, 430, 0);
	const FVector House(-3600, -725, 0);
	const FVector Wright(-2050, -725, 0);
	const FVector Feed(800, 725, 0);
	const FVector Goods(1275, -750, 0);

	FName CountKey(int32 Residents)
	{
		return FName(*FString::Printf(TEXT("Pop%d"), Residents));
	}

	void Pool(AActor* Owner, FVector At, float Power, float Range)
	{
		if (UPointLightComponent* Light = LFShapeKit::AddPointLight(Owner, At, Power, Range, FLinearColor(1, .65f, .36f)))
		{
			Light->SetCastShadows(false);
			Light->SetSourceRadius(21.f);
		}
	}
}

UStaticMeshComponent* FLFStreetSet::Place(FName Key, USceneComponent* Parent, FVector Local) const
{
	AActor* Owner = Parent->GetOwner();
	auto* Part = NewObject<UStaticMeshComponent>(Owner);
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetStaticMesh(Kit.FindChecked(Key));
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetGenerateOverlapEvents(false);
	Part->SetCanEverAffectNavigation(false);
	Part->SetupAttachment(Parent);
	Part->SetRelativeLocation(Local);
	Owner->AddInstanceComponent(Part);
	Part->RegisterComponent();
	return Part;
}

void FLFStreetSet::Build(AActor* Owner, USceneComponent* TicketHinge, FVector LaundryCentre)
{
	using namespace LFStreetPrivate;
	if (IsBuilt() || !TicketHinge) return;
	// Check the full set first. Incomplete installations retain the original visible primitives.
	for (const TCHAR* Key : {TEXT("Tickets"), TEXT("Leaf"), TEXT("Lock"), TEXT("Dusk"), TEXT("Sign"),
		TEXT("Pop5"), TEXT("Pop6"), TEXT("Pop7"), TEXT("Pop8"), TEXT("Pop9"), TEXT("Pop10"),
		TEXT("Home"), TEXT("Supper"), TEXT("Watcher"), TEXT("Wright"), TEXT("Feed"), TEXT("Goods"),
		TEXT("South"), TEXT("North"), TEXT("Laundry"), TEXT("Seats"), TEXT("Call"), TEXT("Dial"),
		TEXT("Paddle"), TEXT("Coat"), TEXT("OfficeBelt"), TEXT("WellDrum")})
	{
		const FName Id(Key);
		const bool bShared = Id == TEXT("OfficeBelt") || Id == TEXT("WellDrum");
		const FString Name = FString(bShared ? TEXT("SM_") : TEXT("SM_Street")) + Key;
		const FString Path = FString::Printf(TEXT("/Game/Ferry/%s.%s"), *Name, *Name);
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn);
		if (!Mesh)
		{
			UE_LOG(LogLowFerry, Warning, TEXT("Using the blockout street. Missing %s"), *Path);
			Kit.Empty();
			return;
		}
		Kit.Add(Id, Mesh);
	}

	USceneComponent* Root = Owner->GetRootComponent();
	Place(TEXT("Tickets"), Root, Hut);
	Place(TEXT("Leaf"), TicketHinge, FVector::ZeroVector);
	Lock = Place(TEXT("Lock"), Root, Hut);
	Dusk = Place(TEXT("Dusk"), Root, Hut);
	Dusk->SetCastShadow(false);
	Place(TEXT("Sign"), Root, Sign);
	Population = Place(CountKey(LFTuning::StartingPopulation), Root, Sign);
	Population->SetCastShadow(false);
	Place(TEXT("Home"), Root, House);
	Place(TEXT("Supper"), Root, House)->SetCullDistance(LFTuning::StreetInteriorRange);
	Watcher = Place(TEXT("Watcher"), Root, House);
	Place(TEXT("Wright"), Root, Wright);
	Place(TEXT("Feed"), Root, Feed);
	Place(TEXT("Goods"), Root, Goods);
	Place(TEXT("South"), Root, FVector(-3700,0,0));
	Place(TEXT("North"), Root, FVector(140,0,0));
	for (const TCHAR* Key : {TEXT("Laundry"), TEXT("Seats"), TEXT("Call")})
	{
		auto* Part = Place(FName(Key), Root, LaundryCentre);
		Part->SetCullDistance(LFTuning::LaundryRange);
		Part->SetCastShadow(false);
	}

	Pool(Owner, Hut + FVector(-191,0,176), LFTuning::TicketLamp, LFTuning::StreetLanternReach);
	for (const FVector& At : {House + FVector(-293,323,163), House + FVector(272,323,163),
		Wright + FVector(95,345,193), Feed + FVector(95,-345,193), Goods + FVector(95,370,193)})
	{
		Pool(Owner, At, LFTuning::PorchLamp, LFTuning::StreetLanternReach);
	}
	for (const FVector& At : {Wright, Feed, Goods})
	{
		Pool(Owner, At + FVector(0,0,197), LFTuning::ShopLight, LFTuning::ShopReach);
	}
	UE_LOG(LogLowFerry, Display, TEXT("Street ready. %d meshes including shared loads and tubs."), Kit.Num());
}

UStaticMesh* FLFStreetSet::PaintedCount(int32 Residents) const
{
	return Kit.FindRef(LFStreetPrivate::CountKey(Residents)).Get();
}

void FLFStreetSet::Refresh(const FLFNightRecord& Night)
{
	if (!IsBuilt()) return;
	Lock->SetVisibility(!Night.DoorsOpen());
	Dusk->SetVisibility(Night.DoorsOpen());
	Watcher->SetVisibility(Night.OtherLineTaken());
	if (UStaticMesh* Count = PaintedCount(Night.Population()))
	{
		if (Population->GetStaticMesh() != Count) Population->SetStaticMesh(Count);
	}
}

bool FLFStreetSet::Matches(const FLFNightRecord& Night) const
{
	return IsBuilt() && Lock->IsVisible() != Night.DoorsOpen() && Dusk->IsVisible() == Night.DoorsOpen()
		&& Watcher->IsVisible() == Night.OtherLineTaken() && Population->GetStaticMesh()
		&& Population->GetStaticMesh() == PaintedCount(Night.Population());
}

UStaticMeshComponent* FLFStreetSet::FitLoad(USceneComponent* Axle, UStaticMeshComponent* Housing, bool bBelt) const
{
	if (!IsBuilt()) return nullptr;
	auto* Item = FLFWellSet::Recess(Axle, Housing, Kit.FindChecked(bBelt ? TEXT("OfficeBelt") : TEXT("Coat")));
	// The original belt sits outside a flat machine. Move it behind the new glass.
	if (Item && bBelt) Item->SetRelativeLocation(FVector(0, 0, -22));
	return Item;
}

void FLFStreetSet::FitControls(USceneComponent* Axle) const
{
	// The dial stays level. The steel paddles stop with the returned man's drum.
	auto* Dial = Place(TEXT("Dial"), Axle->GetAttachParent(), Axle->GetRelativeLocation());
	auto* Paddle = Place(TEXT("Paddle"), Axle, FVector::ZeroVector);
	for (auto* Part : {Dial, Paddle})
	{
		Part->SetCullDistance(LFTuning::LaundryRange);
		Part->SetCastShadow(false);
	}
}
