#include "UI/SLFHud.h"

#include "Rules/LFTuning.h"
#include "Rules/LFTypes.h"
#include "Story/LFStory.h"
#include "UI/LFHudModel.h"

#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateImageBrush.h"
#include "Engine/Texture2D.h"
#include "Brushes/SlateNoResource.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/FontMeasure.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformTime.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "InputCoreTypes.h"
#include "Layout/Geometry.h"
#include "Layout/Visibility.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateLayoutTransform.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Types/SlateEnums.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

/**
 * A note on sizes. The game viewport scales everything in here by the engine's DPI curve:
 * 1.0 at 1080 lines, about 0.67 at 720 and 0.83 at 900. So every number below is in
 * "1080p units", and a font size of 18 is roughly 16 pixels tall on a 720p window.
 */
namespace LFHudPrivate
{
	// --- Colours ---------------------------------------------------------------

	/** A colour written as it appears on screen (sRGB bytes), turned into the linear values Slate wants. */
	FLinearColor Srgb(uint8 Red, uint8 Green, uint8 Blue, float Alpha = 1.0f)
	{
		FLinearColor Colour(FColor(Red, Green, Blue));
		Colour.A = Alpha;
		return Colour;
	}

	/** The same colour, more see-through. */
	FLinearColor Faded(const FLinearColor& Colour, float Alpha)
	{
		return FLinearColor(Colour.R, Colour.G, Colour.B, Colour.A * Alpha);
	}

	/** The same colour, darker, as opaque as before. */
	FLinearColor Dulled(const FLinearColor& Colour, float Light)
	{
		return FLinearColor(Colour.R * Light, Colour.G * Light, Colour.B * Light, Colour.A);
	}

	// The town: warm, on near-black.
	const FLinearColor OffWhite = Srgb(0xE9, 0xE2, 0xD0);
	const FLinearColor Accent = Srgb(0xD9, 0xA4, 0x41);
	const FLinearColor PanelBlack = Srgb(0x09, 0x08, 0x07, 0.72f);
	const FLinearColor MutedRed = Srgb(0xB5, 0x48, 0x3A);
	const FLinearColor LethalInk = Srgb(0xFF, 0x98, 0x88);
	const FLinearColor DisarmInk = Srgb(0xAB, 0xDE, 0xFF);
	const FLinearColor Soot = Srgb(0x0B, 0x0A, 0x09);
	/** Text for something you can't do right now. */
	const FLinearColor DimInk = Srgb(0xE9, 0xE2, 0xD0, 0.38f);

	// The call: cold and flat, nothing like the town.
	const FLinearColor ColdPanel = Srgb(0x1B, 0x24, 0x30, 0.92f);
	const FLinearColor ColdWhite = Srgb(0xF3, 0xF6, 0xF8);
	const FLinearColor ColdDim = Srgb(0xF3, 0xF6, 0xF8, 0.55f);
	const FLinearColor ColdField = Srgb(0x27, 0x33, 0x43);

	// The gun.
	const FLinearColor BrassDeep = Srgb(0x9C, 0x72, 0x28);
	const FLinearColor Steel = Srgb(0x1B, 0x19, 0x17, 0.90f);
	const FLinearColor SteelRim = Srgb(0x55, 0x4F, 0x47, 0.90f);
	const FLinearColor SpentDark = Srgb(0x24, 0x20, 0x1C);

	/** Laid over the whole screen while the player is still, so the world reads as held. */
	const FLinearColor StillWash = Srgb(0x8F, 0xB8, 0xD8, 0.08f);

	// --- Sizes -----------------------------------------------------------------

	/** Rows built up front for a card's choices; the ones a card doesn't use stay collapsed. */
	inline constexpr int32 MaxCardChoices = 6;
	/** Rows built up front for the trade: one per number key. */
	inline constexpr int32 MaxOfferChoices = 9;

	inline constexpr float BannerFadeInSeconds = 0.4f;
	inline constexpr float BannerFadeOutSeconds = 0.6f;

	/** Thin rules are a little over one unit so they survive being scaled down to 720p. */
	inline constexpr float RuleThickness = 1.5f;

	// The cylinder's widget is wider and taller than the gun, to leave room for the names around it.
	inline constexpr float CylinderWidth = 372.0f;
	inline constexpr float CylinderHeight = 266.0f;
	/** How far down the cylinder's centre sits inside its widget. */
	inline constexpr float CylinderCentreY = 118.0f;
	inline constexpr float CylinderBodyDiameter = 148.0f;
	/** From the cylinder's centre to the centre of each chamber. */
	inline constexpr float ChamberOrbit = 46.0f;
	inline constexpr float ChamberDiameter = 38.0f;
	/** How far from the centre a casing's leader line runs before its name. */
	inline constexpr float CasingLeaderReach = 88.0f;
	/** The cylinder's distance from the right and bottom edges of the screen. */
	inline constexpr float CylinderMarginRight = 30.0f;
	inline constexpr float CylinderMarginBottom = 28.0f;
	/** Clear space kept between the speech box and the cylinder's plate. */
	inline constexpr float SpeechGapToCylinder = 12.0f;
	/** Space between two beats of one line of the call. */
	inline constexpr float CallBeatGap = 9.0f;

	// --- Fonts and styles --------------------------------------------------------

	/** The engine's default font. Tracking is extra space between letters, in thousandths of an em. */
	FSlateFontInfo HudFont(const TCHAR* Typeface, float Size, int32 Tracking = 0)
	{
		FSlateFontInfo Info = FCoreStyle::GetDefaultFontStyle(FName(Typeface), Size);
		Info.LetterSpacing = Tracking;
		return Info;
	}

	/**
	 * Every brush, widget style and font the screen uses, built once and kept for the life of
	 * the program: Slate widgets hold pointers to these, so they must outlive every widget.
	 */
	struct FHudStyle
	{
		FSlateColorBrush White;
		/** The small box a key's name sits in. */
		FSlateRoundedBoxBrush KeyBox;

		/** A choice row on a card: nothing until the mouse is over it. */
		FButtonStyle Row;
		/** The same, for the trade in the call panel. */
		FButtonStyle ColdRow;
		FEditableTextBoxStyle CallBox;
		FScrollBoxStyle CallScroll;

		FSlateFontInfo Banner;
		FSlateFontInfo Hint;
		FSlateFontInfo Body;
		FSlateFontInfo BodyItalic;
		FSlateFontInfo Speaker;
		FSlateFontInfo Key;
		FSlateFontInfo Action;
		FSlateFontInfo CardTitle;
		FSlateFontInfo CardLine;
		FSlateFontInfo ChoiceNumber;
		FSlateFontInfo CallHeading;
		FSlateFontInfo CallLabel;
		FSlateFontInfo CallText;
		FSlateFontInfo CallNarration;
		FSlateFontInfo CallWaiting;
		FSlateFontInfo Legend;

		FHudStyle()
			: White(FLinearColor::White)
			, KeyBox(Faded(Soot, 0.55f), 3.0f, Faded(OffWhite, 0.6f), RuleThickness)
		{
			Banner = HudFont(TEXT("Regular"), 26.0f);
			Hint = HudFont(TEXT("Regular"), 15.0f);
			Body = HudFont(TEXT("Regular"), 18.0f);
			BodyItalic = HudFont(TEXT("Italic"), 18.0f);
			Speaker = HudFont(TEXT("Bold"), 15.0f, 40);
			Key = HudFont(TEXT("Bold"), 14.0f);
			Action = HudFont(TEXT("Regular"), 16.0f);
			CardTitle = HudFont(TEXT("Regular"), 24.0f);
			CardLine = HudFont(TEXT("Regular"), 17.0f);
			ChoiceNumber = HudFont(TEXT("Bold"), 18.0f);
			CallHeading = HudFont(TEXT("Bold"), 15.0f, 220);
			CallLabel = HudFont(TEXT("Bold"), 12.0f, 180);
			CallText = HudFont(TEXT("Regular"), 17.0f);
			CallNarration = HudFont(TEXT("Italic"), 14.0f);
			CallWaiting = HudFont(TEXT("Italic"), 15.0f);
			Legend = HudFont(TEXT("Regular"), 13.0f);

			Row = FButtonStyle()
				.SetNormal(FSlateNoResource())
				.SetHovered(FSlateRoundedBoxBrush(Faded(OffWhite, 0.10f), 2.0f))
				.SetPressed(FSlateRoundedBoxBrush(Faded(OffWhite, 0.20f), 2.0f))
				.SetDisabled(FSlateNoResource())
				.SetNormalPadding(FMargin(0.0f))
				.SetPressedPadding(FMargin(0.0f));

			ColdRow = FButtonStyle()
				.SetNormal(FSlateNoResource())
				.SetHovered(FSlateRoundedBoxBrush(Faded(ColdWhite, 0.10f), 2.0f))
				.SetPressed(FSlateRoundedBoxBrush(Faded(ColdWhite, 0.20f), 2.0f))
				.SetDisabled(FSlateNoResource())
				.SetNormalPadding(FMargin(0.0f))
				.SetPressedPadding(FMargin(0.0f));

			// Start from the engine's own text box so the caret and selection are already right.
			CallBox = FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
			CallBox.SetBackgroundImageNormal(FSlateRoundedBoxBrush(ColdField, 2.0f, Faded(ColdWhite, 0.35f), RuleThickness));
			CallBox.SetBackgroundImageHovered(FSlateRoundedBoxBrush(ColdField, 2.0f, Faded(ColdWhite, 0.35f), RuleThickness));
			CallBox.SetBackgroundImageFocused(FSlateRoundedBoxBrush(ColdField, 2.0f, Faded(ColdWhite, 0.85f), RuleThickness));
			CallBox.SetBackgroundImageReadOnly(FSlateRoundedBoxBrush(Faded(ColdField, 0.45f), 2.0f, Faded(ColdWhite, 0.15f), RuleThickness));
			CallBox.SetPadding(FMargin(12.0f, 9.0f));
			CallBox.SetBackgroundColor(FSlateColor(FLinearColor::White));
			CallBox.SetForegroundColor(FSlateColor(ColdWhite));
			CallBox.SetFocusedForegroundColor(FSlateColor(ColdWhite));
			CallBox.SetReadOnlyForegroundColor(FSlateColor(ColdDim));
			CallBox.TextStyle.SetFont(CallText);
			CallBox.TextStyle.SetColorAndOpacity(FSlateColor::UseForeground());

			// The panel is flat, but for the engine's own soft edge at the top: a line that has slid
			// partly out of view then reads as scrolled text and not as a drawing fault.
			CallScroll = FScrollBoxStyle()
				.SetTopShadowBrush(FCoreStyle::Get().GetWidgetStyle<FScrollBoxStyle>("ScrollBox").TopShadowBrush)
				.SetBottomShadowBrush(FSlateNoResource())
				.SetLeftShadowBrush(FSlateNoResource())
				.SetRightShadowBrush(FSlateNoResource());
		}
	};

	const FHudStyle& HudStyle()
	{
		static const FHudStyle Instance;
		return Instance;
	}

	// --- Small helpers -----------------------------------------------------------

	/** How visible the banner is right now, 0 to 1: in over the first moments, out over the last. */
	float BannerAlpha(const FLFHudModel& Model)
	{
		if (Model.Banner.IsEmpty() || Model.bSpeechOpen)
		{
			return 0.0f;
		}
		const double Now = FPlatformTime::Seconds();
		if (Now <= Model.BannerShownAt || Now >= Model.BannerUntil)
		{
			return 0.0f;
		}
		const float In = FMath::Clamp(static_cast<float>((Now - Model.BannerShownAt) / BannerFadeInSeconds), 0.0f, 1.0f);
		const float Out = FMath::Clamp(static_cast<float>((Model.BannerUntil - Now) / BannerFadeOutSeconds), 0.0f, 1.0f);
		const float Alpha = FMath::Min(In, Out);
		return Alpha * Alpha * (3.0f - 2.0f * Alpha);
	}

	/** The words after the key in the prompt. Tolerates a prompt that already starts with the key ("E   Talk to ..."). */
	FString PromptLabel(const FString& Prompt)
	{
		if (Prompt.Len() > 3 && Prompt[0] == TEXT('E') && FChar::IsWhitespace(Prompt[1]) && FChar::IsWhitespace(Prompt[2]))
		{
			return Prompt.RightChop(1).TrimStart();
		}
		return Prompt;
	}

	/** The waiting line without its full stop, so the dots can be drawn moving. */
	FString WaitingBase()
	{
		FString Base = LFStory::ScreenLine(ELFScreenLine::OperatorWaiting).TrimStartAndEnd();
		while (Base.Len() > 0)
		{
			const TCHAR Last = Base[Base.Len() - 1];
			if (Last != TEXT('.') && Last != static_cast<TCHAR>(0x2026) && !FChar::IsWhitespace(Last))
			{
				break;
			}
			Base.LeftChopInline(1);
		}
		return Base;
	}

	/** 0 for the 1 key, 8 for the 9 key, on the top row or the number pad. INDEX_NONE for any other key. */
	int32 NumberKeyIndex(const FKey& Key)
	{
		static const FKey TopRow[9] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
		static const FKey NumPad[9] = { EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine };
		for (int32 Index = 0; Index < 9; ++Index)
		{
			if (Key == TopRow[Index] || Key == NumPad[Index])
			{
				return Index;
			}
		}
		return INDEX_NONE;
	}

	/** True while the caller's text box belongs on the call panel: he may type, or she is about to answer. Not during the offer, and not once the call is over. */
	bool CallBoxShown(const FLFHudModel& Model)
	{
		return !Model.bOfferUp && (Model.bCallCanType || Model.bCallWaiting);
	}

	// --- Painting ----------------------------------------------------------------

	/** What the hand-drawn parts of the screen share: where to draw, and the few shapes they are made of. Positions are in the widget's own space. */
	struct FHudPaint
	{
		FSlateWindowElementList& Out;
		const FGeometry& Geometry;
		FLinearColor Tint;

		void Box(int32 Layer, const FSlateBrush* Brush, const FVector2f& TopLeft, const FVector2f& Size, const FLinearColor& Colour) const
		{
			FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(TopLeft)), Brush, ESlateDrawEffect::None, Colour * Tint);
		}

		/** RoundBrush must be a rounded-box brush with no fixed radius: drawn square, it comes out as a disc. */
		void Disc(int32 Layer, const FSlateBrush* RoundBrush, const FVector2f& Centre, float Diameter, const FLinearColor& Colour) const
		{
			const FVector2f Size(Diameter, Diameter);
			FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Centre - Size * 0.5f)), RoundBrush, ESlateDrawEffect::NoPixelSnapping, Colour * Tint);
		}

		void Path(int32 Layer, TArray<FVector2f> Points, const FLinearColor& Colour, float Thickness) const
		{
			FSlateDrawElement::MakeLines(Out, Layer, Geometry.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None, Colour * Tint, true, Thickness);
		}

		void Line(int32 Layer, const FVector2f& From, const FVector2f& To, const FLinearColor& Colour, float Thickness) const
		{
			TArray<FVector2f> Points;
			Points.Add(From);
			Points.Add(To);
			Path(Layer, MoveTemp(Points), Colour, Thickness);
		}

		void Ring(int32 Layer, const FVector2f& Centre, float Radius, const FLinearColor& Colour, float Thickness) const
		{
			const int32 Segments = 40;
			TArray<FVector2f> Points;
			Points.Reserve(Segments + 1);
			for (int32 Index = 0; Index <= Segments; ++Index)
			{
				const float Angle = UE_TWO_PI * static_cast<float>(Index) / static_cast<float>(Segments);
				Points.Add(Centre + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius);
			}
			Path(Layer, MoveTemp(Points), Colour, Thickness);
		}

		FVector2f Measure(const FString& Phrase, const FSlateFontInfo& Font) const
		{
			return FVector2f(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(FStringView(Phrase), Font));
		}

		/** Draws the words twice, the first time dark and a touch off, so they read over a pale floor. */
		void Words(int32 Layer, const FString& Text, const FSlateFontInfo& Font, const FVector2f& TopLeft, const FVector2f& Size, const FLinearColor& Colour) const
		{
			const FLinearColor Shade = Faded(Soot, 0.75f * Colour.A);
			FSlateDrawElement::MakeText(Out, Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(TopLeft + FVector2f(1.0f, 1.0f))), Text, Font, ESlateDrawEffect::None, Shade * Tint);
			FSlateDrawElement::MakeText(Out, Layer + 1, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(TopLeft)), Text, Font, ESlateDrawEffect::None, Colour * Tint);
		}
	};

	/** Colour laid over the whole screen: the cool wash while the player is still, and the red at the edges when hit. */
	class SLFHudWash : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SLFHudWash) {}
			SLATE_ARGUMENT(TSharedPtr<FLFHudModel>, Model)
		SLATE_END_ARGS()

		SLFHudWash()
			: White(FLinearColor::White)
		{
		}

		void Construct(const FArguments& InArgs)
		{
			Model = InArgs._Model;
			SetCanTick(false);
			// It reads the model every time it is drawn, so it is never cached.
			ForceVolatile(true);
		}

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
		{
			if (!Model.IsValid())
			{
				return LayerId;
			}
			const FHudPaint Pen{ OutDrawElements, AllottedGeometry, InWidgetStyle.GetColorAndOpacityTint() };
			const FVector2f Size = FVector2f(AllottedGeometry.GetLocalSize());

			if (Model->bStill)
			{
				Pen.Box(LayerId, &White, FVector2f::ZeroVector, Size, Faded(StillWash, FMath::Clamp(Model->Breath01 * 4.0f, 0.0f, 1.0f)));
			}

			const float Hurt = FMath::Clamp(Model->HurtAlpha, 0.0f, 1.0f);
			if (Hurt > 0.001f)
			{
				// A faint red over everything, then four bands that are strongest at the screen's edge.
				Pen.Box(LayerId + 1, &White, FVector2f::ZeroVector, Size, Faded(MutedRed, 0.07f * Hurt));

				const float Depth = 0.2f * FMath::Min(Size.X, Size.Y);
				const FLinearColor Edge = Faded(MutedRed, 0.6f * Hurt) * Pen.Tint;
				const FLinearColor Clear = Faded(MutedRed, 0.0f);
				const int32 BandLayer = LayerId + 2;

				// Orient_Horizontal runs a gradient top to bottom; Orient_Vertical runs it left to right.
				const FVector2f AcrossSize(Size.X, Depth);
				const FVector2f DownSize(Depth, Size.Y);
				Band(OutDrawElements, BandLayer, AllottedGeometry, FVector2f::ZeroVector, AcrossSize, Edge, Clear, Orient_Horizontal);
				Band(OutDrawElements, BandLayer, AllottedGeometry, FVector2f(0.0f, Size.Y - Depth), AcrossSize, Clear, Edge, Orient_Horizontal);
				Band(OutDrawElements, BandLayer, AllottedGeometry, FVector2f::ZeroVector, DownSize, Edge, Clear, Orient_Vertical);
				Band(OutDrawElements, BandLayer, AllottedGeometry, FVector2f(Size.X - Depth, 0.0f), DownSize, Clear, Edge, Orient_Vertical);
			}
			if (Model->bSpeechOpen && Model->Photograph.IsValid())
			{
				UTexture2D* Print = Model->Photograph.Get();
				const float Aspect = float(Print->GetSizeX()) / FMath::Max(1, Print->GetSizeY());
				const float H = FMath::Min(Size.Y * .58f, Size.X * .85f / Aspect);
				const FVector2f Extent(H * Aspect, H);
				const FVector2f At((Size.X - Extent.X) * .5f, Size.Y * .053f);
				const FSlateImageBrush Photo(Print, FVector2D(Extent));
				Pen.Box(LayerId + 3, &White, FVector2f::ZeroVector, Size, FLinearColor(.009f, .006f, .004f, .81f));
				Pen.Box(LayerId + 4, &White, At - FVector2f(5, 5), Extent + FVector2f(10, 10), FLinearColor(.23f, .17f, .115f));
				Pen.Box(LayerId + 5, &Photo, At, Extent, FLinearColor::White);
				return LayerId + 5;
			}
			return LayerId + 2;
		}

		virtual FVector2D ComputeDesiredSize(float) const override
		{
			return FVector2D::ZeroVector;
		}

	private:
		/** One strip that fades from First at its top or left to Second at its bottom or right. */
		static void Band(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2f& TopLeft, const FVector2f& Size, const FLinearColor& First, const FLinearColor& Second, EOrientation Orientation)
		{
			TArray<FSlateGradientStop> Stops;
			Stops.Emplace(FVector2f::ZeroVector, First);
			Stops.Emplace(Size, Second);
			FSlateDrawElement::MakeGradient(Out, Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(TopLeft)), MoveTemp(Stops), Orientation, ESlateDrawEffect::None);
		}

		TSharedPtr<FLFHudModel> Model;
		FSlateColorBrush White;
	};

	/** The fight's read-outs that sit on the view itself: the crosshair at the exact centre, the breath under it, the words over the men's heads, and the hits taken at the top left. */
	class SLFHudSight : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SLFHudSight) {}
			SLATE_ARGUMENT(TSharedPtr<FLFHudModel>, Model)
		SLATE_END_ARGS()

		SLFHudSight()
			: White(FLinearColor::White)
			, Round(FLinearColor::White)
		{
		}

		void Construct(const FArguments& InArgs)
		{
			Model = InArgs._Model;
			WordFont = HudFont(TEXT("Bold"), 15.0f);
			PipFont = HudFont(TEXT("Regular"), 13.0f);
			SetCanTick(false);
			ForceVolatile(true);
		}

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
		{
			if (!Model.IsValid())
			{
				return LayerId;
			}
			const FLFHudModel& M = *Model;
			const FHudPaint Pen{ OutDrawElements, AllottedGeometry, InWidgetStyle.GetColorAndOpacityTint() };
			const FVector2f Size = FVector2f(AllottedGeometry.GetLocalSize());
			const FVector2f Centre = Size * 0.5f;
			const int32 UnderLayer = LayerId;
			const int32 OverLayer = LayerId + 1;
			const FLinearColor Under = Faded(Soot, 0.5f);

			// The words over the men's heads: one size on screen however far off the man stands, each on
			// its own dark plate. The game gives the places in viewport pixels; this widget covers the
			// viewport, so dividing by its scale gives its own units.
			if (M.bInFight && !M.bCardOpen)
			{
				const float PixelsPerUnit = FMath::Max(AllottedGeometry.Scale, 0.01f);
				const FVector2f PlatePad(8.0f, 3.0f);
				TArray<FVector2f> PlacedAt;
				TArray<FVector2f> PlacedSize;
				// Reserve the reticle and the readout before placing any nameplates.
				PlacedAt.Add(Centre - FVector2f(28.f, 28.f));
				PlacedSize.Add(FVector2f(56.f, 56.f));
				const FString& Readout = M.bStill ? M.ShotReadout : M.NextBreath;
				if (!Readout.IsEmpty() || M.Recovery01 > 0.0f || M.bStill)
				{
					const float Half = FMath::Max(104.0f, Pen.Measure(Readout, WordFont).X * 0.5f + 16.f);
					PlacedAt.Add(FVector2f(Centre.X - Half, Size.Y * 0.68f - 6.f));
					PlacedSize.Add(FVector2f(Half * 2.f, 55.f));
				}
				if (!M.HandLabel.IsEmpty())
				{
					const FVector2f Extent = Pen.Measure(M.HandLabel, WordFont);
					const FVector2f Plate = Extent + PlatePad * 2.f;
					const FVector2f Edge = FVector2f(M.HandEdge) * Size;
					const bool bSide = Edge.X < 1 || Edge.X > Size.X - 1;
					const FVector2f Arrow = bSide ? FVector2f(Edge.X < Centre.X ? -1.f : 1.f, 0)
						: FVector2f(0, Edge.Y < Centre.Y ? -1.f : 1.f);
					const FVector2f Wing(-Arrow.Y, Arrow.X);
					const FVector2f Tip = Edge - Arrow * 9.f;
					// Keep the cue on the far side of the bank line from the other men's names.
					// At the rail the descending line leaves just enough room above the cylinder.
					const float Bottom = Size.Y - CylinderHeight - CylinderMarginBottom - 8.f;
					FVector2f Corner = Tip - Arrow * (Plate * .5f + FVector2f(18.f,18.f)) - Plate * .5f;
					if (bSide)
					{
						const bool bRoomBelow = Tip.Y >= Centre.Y && Tip.Y + 8.f + Plate.Y <= Bottom;
						Corner.Y = bRoomBelow ? Tip.Y + 12.f : Tip.Y - Plate.Y * 2.4f;
					}
					Corner.X = FMath::Clamp(Corner.X, 6.f, FMath::Max(6.f, Size.X - Plate.X - 6.f));
					Corner.Y = FMath::Clamp(Corner.Y, 6.f, FMath::Max(6.f, Bottom - Plate.Y));
					PlacedAt.Add(Corner - FVector2f(0.f, 9.f));
					PlacedSize.Add(Plate + FVector2f(0.f, 18.f));
					Pen.Box(UnderLayer, &White, Corner, Plate, Faded(Soot, .84f));
					Pen.Words(OverLayer, M.HandLabel, WordFont, Corner + PlatePad, Extent, DisarmInk);
					for (float Side : {-1.f, 1.f})
					{
						const FVector2f Tail = Tip - Arrow * 10.f + Wing * (Side * 8.f);
						Pen.Line(UnderLayer, Tail, Tip, Soot, 5.f);
						Pen.Line(OverLayer, Tail, Tip, DisarmInk, 2.4f);
					}
				}
				for (const FLFHudManWord& Word : M.ManWords)
				{
					if (!Word.bShown || Word.Text.IsEmpty())
					{
						continue;
					}
					const FVector2f Head(static_cast<float>(Word.Screen.X) / PixelsPerUnit, static_cast<float>(Word.Screen.Y) / PixelsPerUnit);
					const FVector2f TextSize = Pen.Measure(Word.Text, WordFont);
					const FVector2f PlateSize = TextSize + PlatePad * 2.0f;
					// Centred on the man and sitting on the point given, kept inside the screen.
					FVector2f PlateAt(Head.X - PlateSize.X * 0.5f, Head.Y - PlateSize.Y);
					PlateAt.X = FMath::Clamp(PlateAt.X, 0.0f, FMath::Max(Size.X - PlateSize.X, 0.0f));
					PlateAt.Y = FMath::Clamp(PlateAt.Y, 0.0f, FMath::Max(Size.Y - PlateSize.Y, 0.0f));
					// Two men close together on screen: the later word steps up clear of the earlier ones.
					for (int32 Pass = 0; Pass < PlacedAt.Num(); ++Pass)
					{
						bool bMoved = false;
						for (int32 Other = 0; Other < PlacedAt.Num(); ++Other)
						{
							const bool bApartAcross = PlateAt.X >= PlacedAt[Other].X + PlacedSize[Other].X || PlacedAt[Other].X >= PlateAt.X + PlateSize.X;
							const bool bApartDown = PlateAt.Y >= PlacedAt[Other].Y + PlacedSize[Other].Y || PlacedAt[Other].Y >= PlateAt.Y + PlateSize.Y;
							if (!bApartAcross && !bApartDown)
							{
								PlateAt.Y = PlacedAt[Other].Y - PlateSize.Y - 2.0f;
								bMoved = true;
							}
						}
						if (!bMoved)
						{
							break;
						}
					}
					if (PlateAt.Y < 0.0f) continue;
					PlacedAt.Add(PlateAt);
					PlacedSize.Add(PlateSize);
					Pen.Box(UnderLayer, &White, PlateAt, PlateSize, Faded(Soot, Word.bAimed ? 0.92f : 0.72f));
					if (Word.bAimed)
					{
						Pen.Box(OverLayer, &White, PlateAt, FVector2f(3.0f, PlateSize.Y), Accent);
					}
					if (Word.bListening)
					{
						// The line runs on the man's clock. It barely moves during a breath.
						const float Pulse = 0.78f + 0.22f * FMath::Sin(static_cast<float>(FPlatformTime::Seconds() * 5.0));
						Pen.Box(OverLayer, &White, PlateAt + FVector2f(0.0f, PlateSize.Y - 2.0f),
							FVector2f(PlateSize.X * Word.Listening01, 2.0f), Faded(ColdWhite, Pulse));
					}
					const FLinearColor Ink = Word.bListening ? ColdWhite : (Word.bAimed || Word.bRattled) ? Accent : OffWhite;
					Pen.Words(OverLayer, Word.Text, WordFont, PlateAt + PlatePad, TextSize, Ink);
				}
			}

			if (M.bShowCrosshair)
			{
				if (M.bLineValid)
				{
					// Four ticks and a dot. Warm while a bend is held and has a line.
					const FLinearColor Ink = M.bBending || M.bAssistedShot ? Accent : OffWhite;
					for (int32 Index = 0; Index < 4; ++Index)
					{
						const float Angle = UE_HALF_PI * static_cast<float>(Index);
						const FVector2f Dir(FMath::Cos(Angle), FMath::Sin(Angle));
						Pen.Line(UnderLayer, Centre + Dir * 7.0f, Centre + Dir * 18.0f, Under, 4.5f);
						Pen.Line(OverLayer, Centre + Dir * 8.0f, Centre + Dir * 17.0f, Ink, 2.0f);
					}
					Pen.Disc(UnderLayer, &Round, Centre, 6.0f, Under);
					Pen.Disc(OverLayer, &Round, Centre, 3.5f, Ink);
				}
				else
				{
					// No curve is clear: a cross, so the player knows the shot can't be bent.
					const FVector2f Rise(9.0f, -9.0f);
					const FVector2f Fall(9.0f, 9.0f);
					Pen.Line(UnderLayer, Centre - Fall, Centre + Fall, Under, 5.0f);
					Pen.Line(UnderLayer, Centre - Rise, Centre + Rise, Under, 5.0f);
					Pen.Line(OverLayer, Centre - Fall, Centre + Fall, MutedRed, 2.5f);
					Pen.Line(OverLayer, Centre - Rise, Centre + Rise, MutedRed, 2.5f);
				}
			}

			// The breath: a bar that closes toward its middle as the breath runs out.
			const float BarY = Size.Y * 0.68f;
			if (M.bStill)
			{
				const float FullWidth = 200.0f;
				const float Height = 5.0f;
				const float Breath = FMath::Clamp(M.Breath01, 0.0f, 1.0f);
				const float Width = FullWidth * Breath;
				Pen.Box(UnderLayer, &White, FVector2f(Centre.X - FullWidth * 0.5f - 1.0f, BarY - 1.0f), FVector2f(FullWidth + 2.0f, Height + 2.0f), Under);
				if (Width > 0.5f)
				{
					Pen.Box(OverLayer, &White, FVector2f(Centre.X - Width * 0.5f, BarY), FVector2f(Width, Height), Breath < 0.25f ? MutedRed : OffWhite);
				}
			}
			else if (M.Recovery01 > 0.001f)
			{
				// Getting the breath back: thinner and quieter, gone when the player can go still again.
				const float Width = 140.0f * FMath::Clamp(M.Recovery01, 0.0f, 1.0f);
				Pen.Box(UnderLayer, &White, FVector2f(Centre.X - Width * 0.5f - 1.0f, BarY + 1.0f), FVector2f(Width + 2.0f, 4.0f), Faded(Soot, 0.35f));
				Pen.Box(OverLayer, &White, FVector2f(Centre.X - Width * 0.5f, BarY + 2.0f), FVector2f(Width, 2.0f), Faded(OffWhite, 0.6f));
			}

			// Keep the result close to the aim. During recovery it gives way to the opening to speak.
			const FString& Cue = M.bStill ? M.ShotReadout : M.NextBreath;
			if (!M.bCardOpen && !Cue.IsEmpty())
			{
				const FVector2f Extent = Pen.Measure(Cue, WordFont);
				const FVector2f At(Centre.X - Extent.X * 0.5f, BarY + 18.0f);
				const FVector2f Pad(12.0f, 5.0f);
				const FLinearColor Ink = M.bLethal ? LethalInk : M.bDisarm ? DisarmInk
					: (M.bWarning || !M.bStill) ? Accent : OffWhite;
				Pen.Box(UnderLayer, &White, At - Pad, Extent + Pad * 2.0f, Faded(Soot, 0.82f));
				Pen.Words(OverLayer, Cue, WordFont, At, Extent, Ink);
			}

			// Hits: one pip for each the player can take, filled as they land, with the count beside
			// them. Nothing is shown until the first lands, so the pips arrive with the red flash.
			if (M.bInFight && M.Hits > 0)
			{
				const int32 PipCount = LFTuning::HitsSurvived + 1;
				for (int32 Index = 0; Index < PipCount; ++Index)
				{
					const FVector2f At(56.0f + 28.0f * static_cast<float>(Index), 56.0f);
					Pen.Disc(UnderLayer, &Round, At, 18.0f, Under);
					if (Index < M.Hits)
					{
						Pen.Disc(OverLayer, &Round, At, 13.0f, MutedRed);
					}
					else
					{
						Pen.Ring(OverLayer, At, 6.0f, Faded(OffWhite, 0.7f), 1.5f);
					}
				}
				const FString Count = FString::Printf(TEXT("Hit %d of %d"), FMath::Min(M.Hits, PipCount), PipCount);
				const FVector2f CountSize = Pen.Measure(Count, PipFont);
				Pen.Words(OverLayer, Count, PipFont, FVector2f(56.0f + 28.0f * static_cast<float>(PipCount), 56.0f - CountSize.Y * 0.5f), CountSize, Faded(OffWhite, 0.85f));
			}
			// Words() uses the layer it is given and the one above it.
			return OverLayer + 1;
		}

		virtual FVector2D ComputeDesiredSize(float) const override
		{
			return FVector2D::ZeroVector;
		}

	private:
		TSharedPtr<FLFHudModel> Model;
		FSlateColorBrush White;
		FSlateRoundedBoxBrush Round;
		FSlateFontInfo WordFont;
		FSlateFontInfo PipFont;
	};

	/**
	 * The revolver's cylinder seen from behind: six chambers in a ring, the first at the top.
	 * A live round is brass, a spent one is a dark casing with a brass rim and the dent of the
	 * pin, an empty chamber is only an outline. A casing that still has its name wears it at
	 * the end of a thin line. The night's number sits underneath.
	 */
	class SLFHudCylinder : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SLFHudCylinder) {}
			SLATE_ARGUMENT(TSharedPtr<FLFHudModel>, Model)
		SLATE_END_ARGS()

		SLFHudCylinder()
			: Round(FLinearColor::White)
			, Plate(FLinearColor::White, 6.0f)
		{
		}

		void Construct(const FArguments& InArgs)
		{
			Model = InArgs._Model;
			NameFont = HudFont(TEXT("Bold"), 12.0f, 120);
			NightFont = HudFont(TEXT("Regular"), 13.0f);
			SetCanTick(false);
			ForceVolatile(true);
		}

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
		{
			if (!Model.IsValid())
			{
				return LayerId;
			}
			const FLFHudModel& M = *Model;
			const FHudPaint Pen{ OutDrawElements, AllottedGeometry, InWidgetStyle.GetColorAndOpacityTint() };
			const FVector2f Size = FVector2f(AllottedGeometry.GetLocalSize());
			const FVector2f Centre(Size.X * 0.5f, CylinderCentreY);

			// Holstered, the brass is dull and the lettering quiet. Drawn, it is at full strength.
			const float Light = M.bGunDrawn ? 1.0f : 0.45f;
			const float Ink = M.bGunDrawn ? 1.0f : 0.62f;

			// Shapes that lie on top of one another go on separate layers so they keep their order.
			const int32 PlateLayer = LayerId;
			const int32 BodyLayer = LayerId + 1;
			const int32 FaceLayer = LayerId + 2;
			const int32 ChamberLayer = LayerId + 3;
			const int32 InnerLayer = LayerId + 4;
			const int32 MarkLayer = LayerId + 5;
			const int32 InkLayer = LayerId + 6;

			Pen.Box(PlateLayer, &Plate, FVector2f::ZeroVector, Size, Faded(Soot, 0.34f));
			Pen.Disc(BodyLayer, &Round, Centre, CylinderBodyDiameter, SteelRim);
			Pen.Disc(FaceLayer, &Round, Centre, CylinderBodyDiameter - 5.0f, Steel);
			// The pin the cylinder turns on.
			Pen.Disc(ChamberLayer, &Round, Centre, 15.0f, Dulled(SteelRim, 0.8f));
			Pen.Disc(InnerLayer, &Round, Centre, 8.0f, Soot);

			const float Step = 360.0f / static_cast<float>(LFChamberCount);
			for (int32 Index = 0; Index < LFChamberCount; ++Index)
			{
				const float Angle = FMath::DegreesToRadians(-90.0f + Step * static_cast<float>(Index));
				const FVector2f Dir(FMath::Cos(Angle), FMath::Sin(Angle));
				const FVector2f At = Centre + Dir * ChamberOrbit;
				const ELFChamber Chamber = M.Chambers[Index];

				if (Chamber == ELFChamber::Live)
				{
					Pen.Disc(ChamberLayer, &Round, At, ChamberDiameter, Dulled(BrassDeep, Light));
					Pen.Disc(InnerLayer, &Round, At, ChamberDiameter - 5.0f, Dulled(Accent, Light));
					Pen.Disc(MarkLayer, &Round, At, 12.0f, Dulled(BrassDeep, Light));
				}
				else if (Chamber == ELFChamber::Spent)
				{
					Pen.Disc(ChamberLayer, &Round, At, ChamberDiameter, Dulled(BrassDeep, Light));
					Pen.Disc(InnerLayer, &Round, At, ChamberDiameter - 6.0f, SpentDark);
					Pen.Disc(MarkLayer, &Round, At, 9.0f, Soot);
				}
				else
				{
					Pen.Ring(MarkLayer, At, ChamberDiameter * 0.5f - 1.0f, Faded(OffWhite, 0.30f * Ink), 1.5f);
				}

				// The name on a casing, tied to its chamber by a thin line running outward.
				const FString Name = M.CasingNames[Index].ToUpper();
				if (Chamber == ELFChamber::Spent && !Name.IsEmpty())
				{
					const FLinearColor Leader = Faded(Accent, 0.75f * Ink);
					const FVector2f From = Centre + Dir * (ChamberOrbit + ChamberDiameter * 0.5f + 3.0f);
					const FVector2f To = Centre + Dir * CasingLeaderReach;
					const FVector2f NameSize = Pen.Measure(Name, NameFont);
					FVector2f NameAt;
					if (FMath::Abs(Dir.X) < 0.2f)
					{
						// Straight up or straight down: the name is centred beyond the line's end.
						Pen.Line(InkLayer, From, To, Leader, 1.5f);
						NameAt = FVector2f(To.X - NameSize.X * 0.5f, Dir.Y < 0.0f ? To.Y - 3.0f - NameSize.Y : To.Y + 3.0f);
					}
					else
					{
						// Off to one side: the line turns level, and the name reads away from the gun.
						const float Side = Dir.X > 0.0f ? 1.0f : -1.0f;
						const FVector2f Elbow = To + FVector2f(Side * 10.0f, 0.0f);
						TArray<FVector2f> Points;
						Points.Add(From);
						Points.Add(To);
						Points.Add(Elbow);
						Pen.Path(InkLayer, MoveTemp(Points), Leader, 1.5f);
						NameAt = FVector2f(Side > 0.0f ? Elbow.X + 5.0f : Elbow.X - 5.0f - NameSize.X, Elbow.Y - NameSize.Y * 0.5f);
					}
					Pen.Words(InkLayer, Name, NameFont, NameAt, NameSize, Faded(OffWhite, 0.95f * Ink));
				}
			}

			const FString Night = FString::Printf(TEXT("Night %d"), M.Night);
			const FVector2f NightSize = Pen.Measure(Night, NightFont);
			Pen.Words(InkLayer, Night, NightFont, FVector2f(Centre.X - NightSize.X * 0.5f, Size.Y - 8.0f - NightSize.Y), NightSize, Faded(OffWhite, 0.7f * Ink));

			// Words() uses the layer it is given and the one above it.
			return InkLayer + 1;
		}

		virtual FVector2D ComputeDesiredSize(float) const override
		{
			return FVector2D(CylinderWidth, CylinderHeight);
		}

	private:
		TSharedPtr<FLFHudModel> Model;
		/** White, with corners rounded by half its height: drawn square it is a disc of whatever colour it is tinted. */
		FSlateRoundedBoxBrush Round;
		/** The soft dark plate behind the gun, so it reads over a pale room. */
		FSlateRoundedBoxBrush Plate;
		FSlateFontInfo NameFont;
		FSlateFontInfo NightFont;
	};

	// --- Building blocks ---------------------------------------------------------

	/** One key's name in a small box: "E", "Shift". */
	TSharedRef<SWidget> MakeKey(const FString& Key, TAttribute<FSlateColor> Ink)
	{
		const FHudStyle& St = HudStyle();
		const FSlateBrush* KeyBox = &St.KeyBox;
		return SNew(SBox)
			.MinDesiredWidth(30.0f)
			.Visibility(EVisibility::HitTestInvisible)
			[
				SNew(SBorder)
				.BorderImage(KeyBox)
				.Padding(FMargin(8.0f, 2.0f, 8.0f, 3.0f))
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text(FText::FromString(Key))
					.Font(St.Key)
					.ColorAndOpacity(Ink)
				]
			];
	}

	/** A thin level line. */
	TSharedRef<SWidget> MakeRule(const FLinearColor& Colour)
	{
		const FSlateBrush* White = &HudStyle().White;
		return SNew(SBox)
			.HeightOverride(RuleThickness)
			.Visibility(EVisibility::HitTestInvisible)
			[
				SNew(SImage)
				.Image(White)
				.ColorAndOpacity(Colour)
			];
	}

	/** A numbered row that can be clicked: "1   Step through". */
	TSharedRef<SWidget> MakeChoiceRow(int32 Index, const FButtonStyle* ButtonStyle, const FLinearColor& NumberInk, const FLinearColor& LabelInk, TAttribute<FText> Label, TAttribute<EVisibility> Shown, FOnClicked OnClicked)
	{
		const FHudStyle& St = HudStyle();
		return SNew(SButton)
			.ButtonStyle(ButtonStyle)
			.ContentPadding(FMargin(12.0f, 7.0f))
			.HAlign(HAlign_Fill)
			.VAlign(VAlign_Center)
			// A click must not take the keyboard away from the call's text box.
			.IsFocusable(false)
			.Visibility(Shown)
			.OnClicked(OnClicked)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Top)
				[
					SNew(SBox)
					.WidthOverride(36.0f)
					[
						SNew(STextBlock)
						.Text(FText::FromString(FString::FromInt(Index + 1)))
						.Font(St.ChoiceNumber)
						.ColorAndOpacity(NumberInk)
					]
				]
				+ SHorizontalBox::Slot()
				.FillWidth(1.0f)
				.VAlign(VAlign_Top)
				[
					SNew(STextBlock)
					.Text(Label)
					.Font(St.Body)
					.ColorAndOpacity(LabelInk)
					.AutoWrapText(true)
				]
			];
	}

	/** Bottom centre: the key, then what it does here. */
	TSharedRef<SWidget> MakePrompt(TSharedPtr<FLFHudModel> M)
	{
		const FHudStyle& St = HudStyle();
		const FSlateBrush* White = &St.White;
		return SNew(SBorder)
			.BorderImage(White)
			.BorderBackgroundColor(PanelBlack)
			.Padding(FMargin(14.0f, 9.0f, 20.0f, 9.0f))
			.Visibility_Lambda([M]()
			{
				// Anything that takes the screen also takes the prompt's place.
				const bool bShow = !M->Prompt.IsEmpty() && !M->bSpeechOpen && !M->bCardOpen && !M->bCallOpen;
				return bShow ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					MakeKey(TEXT("E"), Accent)
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(12.0f, 0.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock)
					.Font(St.Body)
					.ColorAndOpacity(OffWhite)
					.Text_Lambda([M]() { return FText::FromString(PromptLabel(M->Prompt)); })
				]
			];
	}

	/**
	 * The banner and the hint. The banner sits just above a line a little over a quarter of the
	 * way down and grows upward; the hint hangs just below that line, so neither moves the other.
	 */
	TSharedRef<SWidget> MakeBannerColumn(TSharedPtr<FLFHudModel> M)
	{
		const FHudStyle& St = HudStyle();
		const FSlateBrush* White = &St.White;
		return SNew(SVerticalBox)
			.Visibility_Lambda([M]()
			{
				// A card or the call panel would sit on top of these, so they step aside.
				return (M->bCardOpen || M->bCallOpen) ? EVisibility::Collapsed : EVisibility::HitTestInvisible;
			})
			+ SVerticalBox::Slot()
			.FillHeight(0.27f)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Bottom)
			[
				SNew(SBorder)
				.BorderImage(White)
				.Padding(FMargin(30.0f, 14.0f, 30.0f, 16.0f))
				.BorderBackgroundColor_Lambda([M]() -> FSlateColor { return Faded(PanelBlack, 0.85f * BannerAlpha(*M)); })
				.ColorAndOpacity_Lambda([M]() -> FLinearColor { return FLinearColor(1.0f, 1.0f, 1.0f, BannerAlpha(*M)); })
				// Hidden, not collapsed, with no banner: the slot keeps its height, so the hint below never moves.
				.Visibility_Lambda([M]() { return BannerAlpha(*M) > 0.0f ? EVisibility::HitTestInvisible : EVisibility::Hidden; })
				[
					SNew(STextBlock)
					.Font(St.Banner)
					.ColorAndOpacity(OffWhite)
					.Justification(ETextJustify::Center)
					.WrapTextAt(1180.0f)
					.LineHeightPercentage(1.1f)
					.Text_Lambda([M]() { return FText::FromString(M->Banner); })
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.0f, 10.0f, 0.0f, 0.0f)
			[
				SNew(SBorder)
				.BorderImage(White)
				.BorderBackgroundColor(Faded(PanelBlack, 0.7f))
				.Padding(FMargin(18.0f, 7.0f, 18.0f, 8.0f))
				.Visibility_Lambda([M]() { return M->Hint.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
				[
					SNew(STextBlock)
					.Font(St.Hint)
					.ColorAndOpacity(Faded(OffWhite, 0.9f))
					.Justification(ETextJustify::Center)
					.WrapTextAt(1000.0f)
					.Text_Lambda([M]() { return FText::FromString(M->Hint); })
				]
			]
			+ SVerticalBox::Slot()
			.FillHeight(0.73f)
			[
				SNew(SSpacer)
			];
	}

	/** Lower third: who is speaking, what they say, and the mark that says E moves on. Narration has no name and leans. */
	TSharedRef<SWidget> MakeSpeech(TSharedPtr<FLFHudModel> M)
	{
		const FHudStyle& St = HudStyle();
		const FSlateBrush* White = &St.White;
		const FSlateFontInfo Said = St.Body;
		const FSlateFontInfo Seen = St.BodyItalic;
		return SNew(SHorizontalBox)
			.Visibility_Lambda([M]() { return M->bSpeechOpen ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			+ SHorizontalBox::Slot()
			.FillWidth(0.25f)
			[
				SNew(SSpacer)
			]
			+ SHorizontalBox::Slot()
			.FillWidth(0.75f)
			[
				SNew(SBorder)
				.BorderImage(White)
				.BorderBackgroundColor(PanelBlack)
				.Padding(FMargin(30.0f, 20.0f, 24.0f, 16.0f))
				[
					SNew(SBox)
					.MinDesiredHeight(118.0f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(0.0f, 0.0f, 0.0f, 8.0f)
						[
							SNew(STextBlock)
							.Font(St.Speaker)
							.ColorAndOpacity(Accent)
							.Visibility_Lambda([M]() { return M->Speaker.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
							.Text_Lambda([M]() { return FText::FromString(M->Speaker); })
						]
						+ SVerticalBox::Slot()
						.FillHeight(1.0f)
						[
							SNew(STextBlock)
							.AutoWrapText(true)
							.LineHeightPercentage(1.18f)
							.Font_Lambda([M, Said, Seen]() -> FSlateFontInfo { return M->Speaker.IsEmpty() ? Seen : Said; })
							.ColorAndOpacity_Lambda([M]() -> FSlateColor { return M->Speaker.IsEmpty() ? Faded(OffWhite, 0.86f) : OffWhite; })
							.Text_Lambda([M]() { return FText::FromString(M->SpeechText); })
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Right)
						.Padding(0.0f, 10.0f, 0.0f, 0.0f)
						[
							MakeKey(TEXT("E"), Faded(Accent, 0.9f))
						]
					]
				]
			]
			// The cylinder's own width is kept clear on the right, so the box stops short of its plate at any window shape.
			+ SHorizontalBox::Slot()
			.AutoWidth()
			[
				SNew(SBox)
				.WidthOverride(CylinderWidth + CylinderMarginRight + SpeechGapToCylinder)
			];
	}

	/** Settings can be changed with a click or the labelled key. Keep the live values in one place. */
	TSharedRef<SWidget> MakePauseHelp(TSharedPtr<FLFHudModel> M)
	{
		const FHudStyle& St = HudStyle();
		TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox)
			.Visibility_Lambda([M]() { return M->bPauseHelp ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 0.0f, 0.0f, 14.0f)
			[
				SNew(STextBlock)
				.Font(St.Hint)
				.ColorAndOpacity(OffWhite)
				.LineHeightPercentage(1.3f)
				.AutoWrapText(true)
				.Text_Lambda([M]()
				{
					return FText::FromString(FString::Printf(TEXT("WASD move. Ctrl walk or jog. Hold Shift to sprint.\n")
						TEXT("C crouch or stand. X jump or vault. Space jumps in town.\n")
						TEXT("Face cargo and stop to duck. %s Q or Right Mouse to rise.\n")
						TEXT("Left Mouse or Space fires. Aim at metal to bank a shot.\n")
						TEXT("Hold Shift to bend toward a man whose secret you know.\n")
						TEXT("Shoot the lamp or winch, then call out with F while still."),
						M->bToggle ? TEXT("Tap") : TEXT("Hold")));
				})
			];
		static const TCHAR* const Labels[] = { TEXT("Combat"), TEXT("Stillness"), TEXT("Breath"), TEXT("Ricochet assist"), TEXT("Warning window") };
		for (int32 Key = 6; Key <= 10; ++Key)
		{
			Rows->AddSlot().AutoHeight()
			[
				SNew(SButton)
				.ButtonStyle(&St.Row)
				.ContentPadding(FMargin(10.0f, 6.0f))
				.HAlign(HAlign_Fill)
				.IsFocusable(false)
				.IsEnabled_Lambda([M, Key]()
				{
					return Key == 7 || Key == 8 || (!M->bInFight && (Key == 6 || !M->bClassic));
				})
				.OnClicked_Lambda([M, Key]()
				{
					if (M->bPauseHelp && M->OnCombatSetting) M->OnCombatSetting(Key);
					return FReply::Handled();
				})
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(SBox).WidthOverride(62.0f)
						[
							SNew(STextBlock).Font(St.Key).ColorAndOpacity(Accent)
							.Text(FText::FromString(FString::Printf(TEXT("F%d"), Key)))
						]
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f)
					[
						SNew(STextBlock).Font(St.Action).ColorAndOpacity(OffWhite)
						.Text(FText::FromString(Labels[Key - 6]))
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(STextBlock).Font(St.Speaker).ColorAndOpacity(Accent)
						.Text_Lambda([M, Key]()
						{
							switch (Key)
							{
							case 6: return FText::FromString(M->bClassic ? TEXT("Classic") : TEXT("Trial"));
							case 7: return FText::FromString(M->bToggle ? TEXT("Toggle") : TEXT("Hold"));
							case 8:
							{
								const float Seconds = M->bExtended ? LFTuning::ExtendedBreath : M->bClassic ? LFTuning::BreathSeconds : LFTuning::TrialBreath;
								return FText::FromString(FString::Printf(TEXT("%.0f s"), Seconds));
							}
							case 9: return FText::FromString(M->bAssist ? TEXT("On") : TEXT("Off"));
							default: return FText::FromString(FString::Printf(TEXT("%.0f s"), M->bLongWarning ? LFTuning::LongWarning : LFTuning::RattledSeconds));
							}
						})
					]
				]
			];
		}
		Rows->AddSlot().AutoHeight().Padding(0.0f, 12.0f, 0.0f, 12.0f)
		[
			SNew(STextBlock).Font(St.Legend).ColorAndOpacity(Faded(OffWhite, 0.82f))
			.Text_Lambda([M]()
			{
				if (M->bInFight) return FText::FromString(TEXT("Only Stillness and breath can change during a fight."));
				if (M->bClassic) return FText::FromString(TEXT("Choose Trial to adjust ricochets and warning time."));
				return FText::FromString(TEXT("Click a setting or press its key to change it."));
			})
		];
		Rows->AddSlot().AutoHeight()[MakeRule(Faded(Accent, 0.6f))];
		return Rows;
	}

	/** Centre: a title, some lines, and numbered choices that can also be clicked. The view behind it is dimmed. */
	TSharedRef<SWidget> MakeCard(TSharedPtr<FLFHudModel> M)
	{
		const FHudStyle& St = HudStyle();
		const FSlateBrush* White = &St.White;

		TSharedRef<SVerticalBox> Choices = SNew(SVerticalBox);
		for (int32 Index = 0; Index < MaxCardChoices; ++Index)
		{
			Choices->AddSlot()
			.AutoHeight()
			.Padding(0.0f, 2.0f)
			[
				MakeChoiceRow(Index, &St.Row, Accent, OffWhite,
					TAttribute<FText>::CreateLambda([M, Index]() { return M->CardChoices.IsValidIndex(Index) ? FText::FromString(M->CardChoices[Index]) : FText::GetEmpty(); }),
					TAttribute<EVisibility>::CreateLambda([M, Index]() { return M->CardChoices.IsValidIndex(Index) ? EVisibility::Visible : EVisibility::Collapsed; }),
					FOnClicked::CreateLambda([M, Index]()
					{
						if (M->bCardOpen && M->CardChoices.IsValidIndex(Index))
						{
							// A copy, because choosing usually closes the card and may replace the function.
							const TFunction<void(int32)> Choose = M->OnCardChoice;
							if (Choose)
							{
								Choose(Index);
							}
						}
						return FReply::Handled();
					}))
			];
		}

		return SNew(SOverlay)
			.Visibility_Lambda([M]() { return M->bCardOpen ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
			+ SOverlay::Slot()
			[
				SNew(SImage)
				.Image(White)
				.ColorAndOpacity(Faded(Soot, 0.4f))
				.Visibility(EVisibility::HitTestInvisible)
			]
			+ SOverlay::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(SBox)
				.WidthOverride(680.0f)
				[
					SNew(SBorder)
					.Visibility(EVisibility::SelfHitTestInvisible)
					.BorderImage(White)
					.BorderBackgroundColor(PanelBlack)
					.Padding(FMargin(38.0f, 30.0f, 38.0f, 26.0f))
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot()
						.AutoHeight()
						[
							SNew(STextBlock)
							.Font(St.CardTitle)
							.ColorAndOpacity(OffWhite)
							.AutoWrapText(true)
							.LineHeightPercentage(1.1f)
							.Visibility_Lambda([M]() { return M->CardTitle.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
							.Text_Lambda([M]() { return FText::FromString(M->CardTitle); })
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(0.0f, 14.0f, 0.0f, 16.0f)
						[
							SNew(SBox)
							.Visibility_Lambda([M]() { return M->CardTitle.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
							[
								MakeRule(Faded(Accent, 0.6f))
							]
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						[
							MakePauseHelp(M)
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(0.0f, 0.0f, 0.0f, 18.0f)
						[
							SNew(STextBlock)
							.Font(St.CardLine)
							.ColorAndOpacity(Faded(OffWhite, 0.92f))
							.AutoWrapText(true)
							// An exact binary fraction keeps adjacent baselines consistent
							// in Slate on the longer night cards (including Odell's return).
							.LineHeightPercentage(83.f / 64.f)
							.Visibility_Lambda([M]() { return M->CardLines.Num() == 0 ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
							.Text_Lambda([M]() { return FText::FromString(FString::Join(M->CardLines, TEXT("\n"))); })
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						[
							Choices
						]
					]
				]
			];
	}

	/** One verb in the line of what the player can do while still. */
	TSharedRef<SWidget> MakeVerb(TAttribute<FText> Words, TAttribute<FSlateColor> Ink)
	{
		return SNew(STextBlock)
			.Font(HudStyle().Action)
			.Text(Words)
			.ColorAndOpacity(Ink);
	}

	/** While still: what can be done right now. Warm means it will work, dim means it won't, and a dim call says why. */
	TSharedRef<SWidget> MakeFightActions(TSharedPtr<FLFHudModel> M)
	{
		const FSlateBrush* White = &HudStyle().White;
		const TAttribute<FSlateColor> FireInk = TAttribute<FSlateColor>::CreateLambda([M]() -> FSlateColor { return M->bLineValid ? OffWhite : DimInk; });
		const TAttribute<FText> BendWords = TAttribute<FText>::CreateLambda([M]()
		{
			if (M->AimedName.IsEmpty() || !M->bHasRound) return FText::FromString(TEXT("bend"));
			if (!M->bCanBend) return FText::FromString(TEXT("bend blocked"));
			if (M->bReleaseShift) return FText::FromString(TEXT("release and hold again to bend"));
			return FText::FromString(FString::Printf(TEXT("%s %s"), M->bBending ? TEXT("bending to") : TEXT("hold to bend to"), *M->AimedName));
		});
		const TAttribute<FSlateColor> BendInk = TAttribute<FSlateColor>::CreateLambda([M]() -> FSlateColor { return M->bCanBend ? Accent : DimInk; });
		const TAttribute<FSlateColor> CallInk = TAttribute<FSlateColor>::CreateLambda([M]() -> FSlateColor { return M->bCanCall ? Accent : DimInk; });
		const TAttribute<FText> CallWords = TAttribute<FText>::CreateLambda([M]()
		{
			return FText::FromString(M->bCanCall ? FString::Printf(TEXT("Call out %s"), *M->AimedName) : FString(TEXT("call out")));
		});

		return SNew(SBorder)
			.BorderImage(White)
			.BorderBackgroundColor(Faded(PanelBlack, 0.8f))
			.Padding(FMargin(18.0f, 9.0f))
			.Visibility_Lambda([M]() { return (M->bStill && !M->bCardOpen) ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					MakeKey(TEXT("Left Mouse"), FireInk)
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(8.0f, 0.0f, 8.0f, 0.0f)
				[
					MakeVerb(FText::FromString(TEXT("or")), DimInk)
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					MakeKey(TEXT("Space"), FireInk)
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(8.0f, 0.0f, 0.0f, 0.0f)
				[
					MakeVerb(FText::FromString(TEXT("fire")), FireInk)
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(28.0f, 0.0f, 0.0f, 0.0f)
				[
					MakeKey(TEXT("Shift"), BendInk)
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(8.0f, 0.0f, 0.0f, 0.0f)
				[
					MakeVerb(BendWords, BendInk)
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(28.0f, 0.0f, 0.0f, 0.0f)
				[
					MakeKey(TEXT("F"), CallInk)
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(8.0f, 0.0f, 0.0f, 0.0f)
				[
					MakeVerb(CallWords, CallInk)
				]
				// Why a call would not work right now, e.g. "not rattled". Gone when it would.
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(10.0f, 0.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock)
					.Font(HudStyle().Hint)
					.ColorAndOpacity(Faded(OffWhite, 0.7f))
					.Visibility_Lambda([M]() { return (M->CallHint.IsEmpty() || M->bCanCall) ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
					.Text_Lambda([M]() { return FText::FromString(M->AimedName.IsEmpty() ? M->CallHint : FString(TEXT("steady · costs a breath"))); })
				]
			];
	}

	/** What was said in one line of the call: a block for each beat (a line break in the text), with a little space between beats. */
	TSharedRef<SWidget> MakeCallWords(const FString& Said, const FSlateFontInfo& Font, const FLinearColor& Ink, ETextJustify::Type Side)
	{
		TArray<FString> Beats;
		Said.ParseIntoArrayLines(Beats, true);
		const TSharedRef<SVerticalBox> Column = SNew(SVerticalBox);
		for (int32 Beat = 0; Beat < Beats.Num(); ++Beat)
		{
			Column->AddSlot()
			.AutoHeight()
			.Padding(0.0f, Beat == 0 ? 0.0f : CallBeatGap, 0.0f, 0.0f)
			[
				SNew(STextBlock)
				.Text(FText::FromString(Beats[Beat].TrimStartAndEnd()))
				.Font(Font)
				.ColorAndOpacity(Ink)
				.Justification(Side)
				.AutoWrapText(true)
				.LineHeightPercentage(1.15f)
			];
		}
		return Column;
	}

	/**
	 * One line of the call. Hers is on the left under "OPERATOR", the caller's on the right
	 * under his name, and stage direction is small and centred. A line is fixed once it is
	 * built: the call only ever adds lines, and a new call builds them all again.
	 */
	TSharedRef<SWidget> MakeCallLine(TSharedPtr<FLFHudModel> M, int32 Index)
	{
		const FHudStyle& St = HudStyle();
		const ELFCallSpeaker Speaker = M->CallLines.IsValidIndex(Index) ? M->CallLines[Index].Speaker : ELFCallSpeaker::Narration;
		const FString Spoken = M->CallLines.IsValidIndex(Index) ? M->CallLines[Index].Text : FString();

		if (Speaker == ELFCallSpeaker::Narration)
		{
			return SNew(STextBlock)
				.Text(FText::FromString(Spoken))
				.Font(St.CallNarration)
				.ColorAndOpacity(ColdDim)
				.Justification(ETextJustify::Center)
				.AutoWrapText(true);
		}

		const bool bCaller = Speaker == ELFCallSpeaker::Haldane;
		const ETextJustify::Type Side = bCaller ? ETextJustify::Right : ETextJustify::Left;
		const FString Label = bCaller ? FString(LFStory::PlayerName()).ToUpper() : FString(TEXT("OPERATOR"));

		const TSharedRef<SWidget> Said = SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(STextBlock)
				.Text(FText::FromString(Label))
				.Font(St.CallLabel)
				.ColorAndOpacity(ColdDim)
				.Justification(Side)
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 4.0f, 0.0f, 0.0f)
			[
				MakeCallWords(Spoken, St.CallText, bCaller ? Faded(ColdWhite, 0.82f) : ColdWhite, Side)
			];

		// Each side keeps to its own four fifths of the panel, so the two voices never line up.
		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		if (bCaller)
		{
			Row->AddSlot().FillWidth(0.18f)[ SNew(SSpacer) ];
		}
		Row->AddSlot().FillWidth(0.82f)[ Said ];
		if (!bCaller)
		{
			Row->AddSlot().FillWidth(0.18f)[ SNew(SSpacer) ];
		}
		return Row;
	}
}

void SLFHud::Construct(const FArguments& InArgs)
{
	namespace Hud = LFHudPrivate;

	Model = InArgs._Model;
	if (!Model.IsValid())
	{
		// Never leave the bound lambdas with nothing to read.
		Model = MakeShared<FLFHudModel>();
	}
	const TSharedPtr<FLFHudModel> M = Model;
	const Hud::FHudStyle& St = Hud::HudStyle();
	const FSlateBrush* White = &St.White;
	const TWeakPtr<SLFHud> WeakSelf = SharedThis(this);

	// Negative means the call panel is shut and its lines are not built.
	SeenCallLines = INDEX_NONE;

	// The game keeps the mouse: only the buttons and the text box can be hit.
	SetVisibility(EVisibility::SelfHitTestInvisible);
	SetCanTick(true);

	// --- The call panel's working parts -----------------------------------------

	const TSharedRef<SVerticalBox> Offers = SNew(SVerticalBox)
		.Visibility_Lambda([M]() { return M->bOfferUp ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; });
	for (int32 Index = 0; Index < Hud::MaxOfferChoices; ++Index)
	{
		Offers->AddSlot()
		.AutoHeight()
		.Padding(0.0f, 2.0f)
		[
			Hud::MakeChoiceRow(Index, &St.ColdRow, Hud::ColdWhite, Hud::ColdWhite,
				TAttribute<FText>::CreateLambda([M, Index]() { return M->OfferChoices.IsValidIndex(Index) ? FText::FromString(M->OfferChoices[Index]) : FText::GetEmpty(); }),
				TAttribute<EVisibility>::CreateLambda([M, Index]() { return M->OfferChoices.IsValidIndex(Index) ? EVisibility::Visible : EVisibility::Collapsed; }),
				FOnClicked::CreateLambda([M, Index]()
				{
					if (M->bCallOpen && M->bOfferUp && M->OfferChoices.IsValidIndex(Index))
					{
						const TFunction<void(int32)> Choose = M->OnOfferChoice;
						if (Choose)
						{
							Choose(Index);
						}
					}
					return FReply::Handled();
				}))
		];
	}

	const FString WaitingWords = Hud::WaitingBase();

	const TSharedRef<SWidget> CallColumn = SNew(SBorder)
		.Visibility(EVisibility::SelfHitTestInvisible)
		.BorderImage(White)
		.BorderBackgroundColor(Hud::ColdPanel)
		.Padding(0.0f)
		[
			SNew(SVerticalBox)

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(30.0f, 24.0f, 30.0f, 14.0f)
			[
				SNew(SHorizontalBox)
				.Visibility(EVisibility::HitTestInvisible)
				+ SHorizontalBox::Slot()
				.FillWidth(1.0f)
				.VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("LOW FERRY EXCHANGE")))
					.Font(St.CallHeading)
					.ColorAndOpacity(Hud::ColdWhite)
				]
				// Outside the story: whether this call is the AI speaking or the written lines.
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Font(St.Legend)
					.ColorAndOpacity(Hud::Faded(Hud::ColdWhite, 0.45f))
					.Text_Lambda([M]() { return FText::FromString(M->bOperatorLive ? TEXT("AI") : TEXT("written")); })
				]
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(30.0f, 0.0f, 30.0f, 0.0f)
			[
				Hud::MakeRule(Hud::Faded(Hud::ColdWhite, 0.9f))
			]

			// The lines of the call. Nothing in here can be clicked; Tick keeps the newest in view.
			+ SVerticalBox::Slot()
			.FillHeight(1.0f)
			.Padding(30.0f, 18.0f, 30.0f, 6.0f)
			[
				SAssignNew(CallScroll, SScrollBox)
				.Style(&St.CallScroll)
				.Visibility(EVisibility::HitTestInvisible)
				.ScrollBarVisibility(EVisibility::Collapsed)
				.AllowOverscroll(EAllowOverscroll::No)
				.AnimateWheelScrolling(false)
			]

			// She is thinking. The line keeps its place when it isn't showing, so nothing jumps.
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(30.0f, 4.0f, 30.0f, 12.0f)
			[
				SNew(STextBlock)
				.Font(St.CallWaiting)
				.ColorAndOpacity(Hud::ColdDim)
				.Visibility_Lambda([M]() { return M->bCallWaiting ? EVisibility::HitTestInvisible : EVisibility::Hidden; })
				.Text_Lambda([WaitingWords]()
				{
					const int32 Dots = 1 + static_cast<int32>(static_cast<int64>(FPlatformTime::Seconds() * 2.5) % 3);
					return FText::FromString(WaitingWords + FString::ChrN(Dots, TEXT('.')));
				})
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(30.0f, 0.0f, 30.0f, 0.0f)
			[
				Hud::MakeRule(Hud::Faded(Hud::ColdWhite, 0.3f))
			]

			// Where the caller types. Gone while the offer is up: then only the choices answer. Once the
			// call is over it is hidden but keeps its room, so her last line does not jump.
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(30.0f, 16.0f, 30.0f, 4.0f)
			[
				SNew(SVerticalBox)
				.Visibility_Lambda([M]()
				{
					if (M->bOfferUp)
					{
						return EVisibility::Collapsed;
					}
					return Hud::CallBoxShown(*M) ? EVisibility::SelfHitTestInvisible : EVisibility::Hidden;
				})
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(STextBlock)
					.Visibility(EVisibility::HitTestInvisible)
					.Text(FText::FromString(FString(LFStory::PlayerName()).ToUpper()))
					.Font(St.CallLabel)
					.ColorAndOpacity(Hud::ColdDim)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 6.0f, 0.0f, 0.0f)
				[
					SAssignNew(CallBox, SEditableTextBox)
					.Style(&St.CallBox)
					.Font(St.CallText)
					.HintText_Lambda([M]() { return M->bCallCanType ? FText::FromString(TEXT("Say something")) : FText::GetEmpty(); })
					.IsReadOnly_Lambda([M]() { return !M->bCallCanType; })
					.ClearKeyboardFocusOnCommit(false)
					.SelectAllTextWhenFocused(false)
					.RevertTextOnEscape(false)
					.AllowContextMenu(false)
					.MaximumLength(LFTuning::PlayerLineMaxChars)
					.OnTextCommitted_Lambda([M, WeakSelf](const FText& Text, ETextCommit::Type CommitType)
					{
						// Losing focus also "commits"; only Enter says the line.
						if (CommitType != ETextCommit::OnEnter)
						{
							return;
						}
						const FString Line = Text.ToString().TrimStartAndEnd();
						const bool bMaySay = M->bCallOpen && M->bCallCanType && !M->bOfferUp;
						if (!Line.IsEmpty() && !bMaySay)
						{
							return;
						}
						const TSharedPtr<SLFHud> Self = WeakSelf.Pin();
						if (Self.IsValid() && Self->CallBox.IsValid())
						{
							Self->CallBox->SetText(FText::GetEmpty());
						}
						if (Line.IsEmpty())
						{
							return;
						}
						const TFunction<void(const FString&)> Say = M->OnCallerLine;
						if (Say)
						{
							Say(Line);
						}
					})
					.OnKeyDownHandler_Lambda([M](const FGeometry&, const FKeyEvent& KeyEvent) -> FReply
					{
						if (KeyEvent.GetKey() != EKeys::Escape)
						{
							return FReply::Unhandled();
						}
						if (!KeyEvent.IsRepeat())
						{
							const TFunction<void()> PutDown = M->OnCallEscape;
							if (PutDown)
							{
								PutDown();
							}
						}
						return FReply::Handled();
					})
				]
			]

			// The trade. The rows carry their own side padding, so the slot's is smaller.
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(18.0f, 12.0f, 18.0f, 4.0f)
			[
				Offers
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(30.0f, 8.0f, 30.0f, 22.0f)
			[
				SNew(STextBlock)
				.Visibility(EVisibility::HitTestInvisible)
				.Font(St.Legend)
				.ColorAndOpacity(Hud::Faded(Hud::ColdWhite, 0.45f))
				.Text_Lambda([M]() -> FText
				{
					if (M->bOfferUp)
					{
						return FText::FromString(TEXT("Press a number.   Esc to put the phone down."));
					}
					if (M->bCallCanType)
					{
						return FText::FromString(TEXT("Enter to say it.   Esc to put the phone down."));
					}
					// She is about to answer. Once the call is over there is nothing left to press.
					return M->bCallWaiting ? FText::FromString(TEXT("Esc to put the phone down.")) : FText::GetEmpty();
				})
			]
		];

	// A tall column right of centre: the phone stays in view on the left, the gun on the right.
	const TSharedRef<SWidget> CallPanel = SNew(SVerticalBox)
		.Visibility_Lambda([M]() { return M->bCallOpen ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		+ SVerticalBox::Slot()
		.FillHeight(0.07f)
		[
			SNew(SSpacer)
		]
		+ SVerticalBox::Slot()
		.FillHeight(0.86f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.FillWidth(0.34f)
			[
				SNew(SSpacer)
			]
			+ SHorizontalBox::Slot()
			.FillWidth(0.42f)
			[
				CallColumn
			]
			+ SHorizontalBox::Slot()
			.FillWidth(0.24f)
			[
				SNew(SSpacer)
			]
		]
		+ SVerticalBox::Slot()
		.FillHeight(0.07f)
		[
			SNew(SSpacer)
		];

	// --- The whole screen, bottom layer first -------------------------------------

	ChildSlot
	[
		SNew(SOverlay)

		+ SOverlay::Slot()
		[
			SNew(Hud::SLFHudWash)
			.Model(M)
			.Visibility(EVisibility::HitTestInvisible)
		]

		+ SOverlay::Slot()
		[
			SNew(Hud::SLFHudSight)
			.Model(M)
			.Visibility(EVisibility::HitTestInvisible)
		]

		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(0.0f, 0.0f, 0.0f, 112.0f)
		[
			Hud::MakeFightActions(M)
		]

		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Bottom)
		.Padding(0.0f, 0.0f, Hud::CylinderMarginRight, Hud::CylinderMarginBottom)
		[
			SNew(Hud::SLFHudCylinder)
			.Model(M)
			.Visibility_Lambda([M]() { return M->bRehearsalView ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
		]

		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(0.0f, 0.0f, 0.0f, 112.0f)
		[
			Hud::MakePrompt(M)
		]

		+ SOverlay::Slot()
		[
			Hud::MakeBannerColumn(M)
		]

		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Top)
		.Padding(24.f, 22.f, 0.f, 0.f)
		[
			SNew(SBorder)
			.BorderImage(White)
			.BorderBackgroundColor(Hud::PanelBlack)
			.Visibility_Lambda([M]()
			{
				return !M->AnimationLabel.IsEmpty() && !M->bCardOpen && !M->bCallOpen && !M->bSpeechOpen
					? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			.Padding(FMargin(14.f, 9.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Font(St.Hint)
					.ColorAndOpacity(Hud::Accent)
					.Text_Lambda([M]() { return FText::FromString(M->AnimationLabel); })
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Font(St.Legend)
					.ColorAndOpacity(Hud::OffWhite)
					.Text_Lambda([M]() { return FText::FromString(M->bAnimationCompare
						? TEXT("T  Switch take      R  Replay deck") : TEXT("R  Replay deck")); })
				]
			]
		]

		+ SOverlay::Slot()
		.VAlign(VAlign_Bottom)
		.Padding(0.0f, 0.0f, 0.0f, 128.0f)
		[
			Hud::MakeSpeech(M)
		]

		+ SOverlay::Slot()
		[
			Hud::MakeCard(M)
		]

		+ SOverlay::Slot()
		[
			CallPanel
		]

		// The fade covers everything, so it comes last.
		+ SOverlay::Slot()
		[
			SNew(SImage)
			.Image(White)
			.Visibility_Lambda([M]() { return M->FadeAlpha > 0.001f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			.ColorAndOpacity_Lambda([M]() -> FSlateColor
			{
				FLinearColor Colour = M->FadeColor;
				Colour.A = FMath::Clamp(M->FadeAlpha, 0.0f, 1.0f);
				return Colour;
			})
		]
	];
}

void SLFHud::FocusCall()
{
	if (!Model.IsValid() || !FSlateApplication::IsInitialized())
	{
		return;
	}
	// While the offer is up, and once the call is over, there is no text box, so the panel itself
	// listens for the number keys and Escape.
	TSharedPtr<SWidget> Target;
	if (!LFHudPrivate::CallBoxShown(*Model))
	{
		Target = AsShared();
	}
	else
	{
		Target = CallBox;
	}
	if (Target.IsValid())
	{
		FSlateApplication::Get().SetKeyboardFocus(Target, EFocusCause::SetDirectly);
	}
}

void SLFHud::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

	if (!Model.IsValid() || !CallBox.IsValid() || !CallScroll.IsValid())
	{
		return;
	}

	// A scripted run shows what it is about to say by putting it in the box.
	if (Model->CallDraftSerial != SeenDraftSerial)
	{
		SeenDraftSerial = Model->CallDraftSerial;
		CallBox->SetText(FText::FromString(Model->CallDraft));
	}

	if (!Model->bCallOpen)
	{
		const bool bJustShut = SeenCallLines != INDEX_NONE;
		if (bJustShut)
		{
			CallScroll->ClearChildren();
			CallEntries.Reset();
			CallEntriesPutAway = 0;
			SeenCallLines = INDEX_NONE;
			CallBox->SetText(FText::GetEmpty());
		}

		// The screen wants the keyboard only for the call. It can be left holding it when the call
		// shuts, or when a row on a card is clicked: a click gives the keyboard to the nearest widget
		// that takes keys, and that is this one. Hand it back to the game. While a card is up the
		// hand-back waits for the card to close, so it can never land between a press and its release.
		if (FSlateApplication::IsInitialized())
		{
			const bool bBoxHasKeys = CallBox->HasKeyboardFocus();
			const bool bScreenHasKeys = HasKeyboardFocus();
			const bool bWaitForCard = Model->bCardOpen && !bJustShut && !bBoxHasKeys;
			if ((bBoxHasKeys || bScreenHasKeys) && !bWaitForCard)
			{
				FSlateApplication::Get().SetAllUserFocusToGameViewport();
			}
		}
		return;
	}

	// Build the lines the panel hasn't got yet. A list that shrank is a new call: start again.
	const int32 LineCount = Model->CallLines.Num();
	const bool bFresh = SeenCallLines == INDEX_NONE || LineCount < SeenCallLines;
	if (bFresh)
	{
		CallScroll->ClearChildren();
		CallEntries.Reset();
		CallEntriesPutAway = 0;
		SeenCallLines = 0;
	}
	for (; SeenCallLines < LineCount; ++SeenCallLines)
	{
		// Once the caller's line is on the page it has been said, however it was sent: empty the box.
		if (!bFresh && Model->CallLines[SeenCallLines].Speaker == ELFCallSpeaker::Haldane)
		{
			CallBox->SetText(FText::GetEmpty());
		}
		const TSharedRef<SWidget> Entry = LFHudPrivate::MakeCallLine(Model, SeenCallLines);
		CallEntries.Add(Entry);
		CallScroll->AddSlot()
		.Padding(0.0f, 0.0f, 0.0f, 16.0f)
		[
			Entry
		];
	}

	// When the call is longer than the panel, put the oldest line away, one a frame, so the view
	// always starts at the top of a whole line and never between a name and its words. The newest
	// line is never put away. The panel's height is only known once it has been drawn.
	const float PanelHeight = CallScroll->GetTickSpaceGeometry().GetLocalSize().Y;
	const float LinesHeight = CallScroll->GetDesiredSize().Y;
	if (PanelHeight > 1.0f && LinesHeight > PanelHeight + 1.0f && CallEntriesPutAway < CallEntries.Num() - 1)
	{
		if (CallEntries[CallEntriesPutAway].IsValid())
		{
			CallEntries[CallEntriesPutAway]->SetVisibility(EVisibility::Collapsed);
		}
		++CallEntriesPutAway;
	}

	// Nothing in the panel can be scrolled by hand, so it is simply kept at the newest line. Asked
	// for every frame because a new line's wrapped height is only known a frame or two after it is added.
	CallScroll->ScrollToEnd();

	// A stray click hands the keyboard to the game's viewport. Take it back.
	if (FSlateApplication::IsInitialized())
	{
		const bool bHasKeyboard = LFHudPrivate::CallBoxShown(*Model) ? CallBox->HasKeyboardFocus() : HasKeyboardFocus();
		if (!bHasKeyboard)
		{
			FocusCall();
		}
	}
}

FReply SLFHud::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (!Model.IsValid() || !Model->bCallOpen)
	{
		return FReply::Unhandled();
	}

	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape)
	{
		if (!InKeyEvent.IsRepeat())
		{
			const TFunction<void()> PutDown = Model->OnCallEscape;
			if (PutDown)
			{
				PutDown();
			}
		}
		return FReply::Handled();
	}

	if (Model->bOfferUp)
	{
		const int32 Choice = LFHudPrivate::NumberKeyIndex(Key);
		if (Choice != INDEX_NONE)
		{
			if (!InKeyEvent.IsRepeat() && Model->OfferChoices.IsValidIndex(Choice))
			{
				const TFunction<void(int32)> Choose = Model->OnOfferChoice;
				if (Choose)
				{
					Choose(Choice);
				}
			}
			return FReply::Handled();
		}
	}

	return FReply::Unhandled();
}
