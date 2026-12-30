#pragma once

#include "CoreMinimal.h"
#include "Rules/LFShowdownRules.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"

/** Something on the deck the screen marks: a place in viewport pixels. */
struct FLFShowdownMark
{
	FVector2D Screen = FVector2D::ZeroVector;
	FString Text;
	/** 0 to 1: how much of being rattled is left. */
	float Left01 = 0.0f;
	bool bLocked = false;
};

/** Everything the showdown's screen shows, as plain data. The showdown writes it every frame. */
struct FLFShowdownView
{
	bool bHidden = false;
	/** 0 to 1. */
	float Focus = 0.0f;
	float Breath01 = 1.0f;
	/** The black bars of the bullet camera, 0 to 1. */
	float Bars = 0.0f;
	/** The thicker ones of the standoff, 0 to 1. They slide away as he draws. */
	float StandoffBars = 0.0f;

	int32 Loaded = LFShowdownTuning::ScrapChambers;
	int32 Reserve = 0;
	float ScrapShown = 0.0f;
	bool bReloading = false;
	bool bReloadTried = false;
	bool bReloadQuick = false;
	float Reload01 = 0.0f;
	/** 1 as the trick lands, fading. */
	float QuickFlash = 0.0f;

	int32 KaRounds = LFShowdownTuning::KaRounds;
	float KaShown = 0.0f;

	bool bCrosshair = false;
	/** Half the gap between the crosshair's ticks, in screen units. */
	float Spread = 8.0f;
	/** 1 as a scrap round lands, fading. */
	float HitFlash = 0.0f;
	bool bHitKilled = false;

	ELFKaShot Lock = ELFKaShot::None;
	FVector2D LockScreen = FVector2D::ZeroVector;
	FString LockLabel;
	TArray<FLFShowdownMark> Glints;
	/** The prepared shot's way, as runs of points on screen. */
	TArray<TArray<FVector2D>> Arc;

	TArray<FLFShowdownMark> Rattled;
	/** The man who would hear it now, for the key prompt. */
	FString SpeakTo;

	int32 HitsLeft = LFShowdownTuning::PlayerHits;
	bool bLegend = true;
};

/** Paints FLFShowdownView over the whole viewport. Holds nothing. */
class SLFShowdownHud : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SLFShowdownHud) {}
		SLATE_ARGUMENT(TSharedPtr<FLFShowdownView>, View)
	SLATE_END_ARGS()

	SLFShowdownHud();
	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

private:
	TSharedPtr<FLFShowdownView> View;
	FSlateColorBrush White;
	FSlateRoundedBoxBrush Round;
};
