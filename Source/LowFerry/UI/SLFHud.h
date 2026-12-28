#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

struct FLFHudModel;
class SEditableTextBox;

/**
 * The whole screen layer, in plain Slate: the cylinder, the prompt, the banner, the speech
 * box, cards, the fight read-outs, the call panel and the fade. It reads FLFHudModel every
 * frame (bind text and visibility with lambdas) and holds no game state.
 *
 * Look: quiet and legible. Off-white text (#E9E2D0) on translucent near-black panels,
 * one warm accent (#D9A441) for what you can act on, a cold white for the call panel
 * (the laundromat is "nothing like the town"). Default engine font
 * (FCoreStyle::GetDefaultFontStyle), no assets.
 */
class SLFHud : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SLFHud) {}
		SLATE_ARGUMENT(TSharedPtr<FLFHudModel>, Model)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** Gives the keyboard to the call's text box (or, while the offer is up or the call is over, to the panel so number keys and Escape work). */
	void FocusCall();

	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	TSharedPtr<FLFHudModel> Model;
	TSharedPtr<SEditableTextBox> CallBox;
	int32 SeenDraftSerial = 0;
	int32 SeenCallLines = 0;
	TSharedPtr<class SScrollBox> CallScroll;
	/** The call's lines as built, oldest first, so the oldest can be put away when the panel is full. */
	TArray<TSharedPtr<SWidget>> CallEntries;
	int32 CallEntriesPutAway = 0;
};
