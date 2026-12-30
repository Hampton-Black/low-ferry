#include "UI/SLFShowdownHud.h"

#include "Fonts/FontMeasure.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformTime.h"
#include "Layout/Geometry.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateLayoutTransform.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

namespace SLFShowdownHudPrivate
{
	const FLinearColor Ink(0.82f, 0.76f, 0.63f);
	const FLinearColor Soot(0.004f, 0.004f, 0.004f);
	const FLinearColor Iron(0.20f, 0.20f, 0.21f);
	const FLinearColor IronEdge(0.42f, 0.42f, 0.43f);
	/** Rose-gold: the only warm thing in Ka-Focus. */
	const FLinearColor RoseGold(1.0f, 0.46f, 0.30f);
	const FLinearColor RosePale(1.0f, 0.76f, 0.62f);
	const FLinearColor Silver(0.80f, 0.74f, 0.74f);
	const FLinearColor Crimson(0.78f, 0.02f, 0.035f);
	const FLinearColor Amber(0.75f, 0.42f, 0.07f);

	FLinearColor Faded(FLinearColor Colour, float Alpha)
	{
		Colour.A *= Alpha;
		return Colour;
	}

	struct FPen
	{
		FSlateWindowElementList& Out;
		const FGeometry& Geometry;
		const FSlateBrush& White;
		const FSlateBrush& Round;

		void Box(int32 Layer, const FVector2f& At, const FVector2f& Size, const FLinearColor& Colour) const
		{
			FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(At)), &White, ESlateDrawEffect::None, Colour);
		}
		void Disc(int32 Layer, const FVector2f& Centre, float Across, const FLinearColor& Colour) const
		{
			const FVector2f Size(Across, Across);
			FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Centre - Size * 0.5f)), &Round, ESlateDrawEffect::NoPixelSnapping, Colour);
		}
		void Path(int32 Layer, TArray<FVector2f> Points, const FLinearColor& Colour, float Thickness) const
		{
			FSlateDrawElement::MakeLines(Out, Layer, Geometry.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None, Colour, true, Thickness);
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
			TArray<FVector2f> Points;
			for (int32 I = 0; I <= 48; ++I)
			{
				const float Angle = UE_TWO_PI * I / 48.0f;
				Points.Add(Centre + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius);
			}
			Path(Layer, MoveTemp(Points), Colour, Thickness);
		}
		FVector2f Measure(const FString& Text, const FSlateFontInfo& Font) const
		{
			return FVector2f(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(FStringView(Text), Font));
		}
		void Words(int32 Layer, const FString& Text, const FSlateFontInfo& Font, const FVector2f& At, const FLinearColor& Colour) const
		{
			const FVector2f Size = Measure(Text, Font);
			FSlateDrawElement::MakeText(Out, Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(At + FVector2f(1.0f, 1.0f))), Text, Font, ESlateDrawEffect::None, Faded(Soot, 0.8f * Colour.A));
			FSlateDrawElement::MakeText(Out, Layer + 1, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(At)), Text, Font, ESlateDrawEffect::None, Colour);
		}
		/** Centred words on a dark plate. */
		void Plate(int32 Layer, const FString& Text, const FSlateFontInfo& Font, const FVector2f& Middle, const FLinearColor& Colour) const
		{
			const FVector2f Size = Measure(Text, Font);
			const FVector2f Pad(10.0f, 4.0f);
			Box(Layer, Middle - Size * 0.5f - Pad, Size + Pad * 2.0f, Faded(Soot, 0.72f * Colour.A));
			Words(Layer + 1, Text, Font, Middle - Size * 0.5f, Colour);
		}
	};
}

SLFShowdownHud::SLFShowdownHud()
	: White(FLinearColor::White)
	, Round(FLinearColor::White)
{
}

void SLFShowdownHud::Construct(const FArguments& InArgs)
{
	View = InArgs._View;
	SetCanTick(false);
	ForceVolatile(true);
}

int32 SLFShowdownHud::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	using namespace SLFShowdownHudPrivate;
	namespace T = LFShowdownTuning;
	if (!View.IsValid() || View->bHidden) return LayerId;

	const FLFShowdownView& V = *View;
	const FPen Pen{ OutDrawElements, AllottedGeometry, White, Round };
	const FVector2f Size = FVector2f(AllottedGeometry.GetLocalSize());
	const FVector2f Centre = Size * 0.5f;
	const float PerUnit = FMath::Max(AllottedGeometry.Scale, 0.01f);
	const auto Local = [PerUnit](const FVector2D& Pixel) { return FVector2f(Pixel) / PerUnit; };
	const FSlateFontInfo Small = FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 13);
	const FSlateFontInfo Bold = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 15);
	const FSlateFontInfo Large = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 22);
	const float Now = static_cast<float>(FMath::Fmod(FPlatformTime::Seconds(), 1000.0));
	// Fades everything that belongs to the player's own view while the camera is off with the round.
	const float Own = 1.0f - FMath::Clamp(V.Bars, 0.0f, 1.0f);

	const int32 L = LayerId + 1;

	const float Deep = Size.Y * FMath::Max(T::BulletCamBar * V.Bars, T::StandoffBar * V.StandoffBars);
	if (Deep > 0.5f)
	{
		// Under everything else this paints.
		Pen.Box(LayerId, FVector2f::ZeroVector, FVector2f(Size.X, Deep), FLinearColor::Black);
		Pen.Box(LayerId, FVector2f(0.0f, Size.Y - Deep), FVector2f(Size.X, Deep), FLinearColor::Black);
	}

	// --- Ka-Focus: the glints, the way of a prepared shot and what the aim holds ---
	const float Ka = V.Focus * Own;
	if (Ka > 0.01f)
	{
		for (const TArray<FVector2D>& Run : V.Arc)
		{
			TArray<FVector2f> Points;
			for (const FVector2D& Each : Run) Points.Add(Local(Each));
			if (Points.Num() < 2) continue;
			Pen.Path(L, Points, Faded(RoseGold, 0.28f * Ka), 7.0f);
			Pen.Path(L + 1, MoveTemp(Points), Faded(Silver, 0.9f * Ka), 2.0f);
		}
		for (const FLFShowdownMark& Glint : V.Glints)
		{
			// Four long points and four short, turning a little: light caught on metal.
			const FVector2f At = Local(Glint.Screen);
			const float Beat = 0.75f + 0.25f * FMath::Sin(Now * 5.0f + At.X * 0.02f);
			const float Long = (Glint.bLocked ? 34.0f : 23.0f) * Beat;
			for (int32 I = 0; I < 8; ++I)
			{
				const float Angle = UE_PI * 0.25f * I + 0.18f * FMath::Sin(Now * 0.9f);
				const FVector2f Way(FMath::Cos(Angle), FMath::Sin(Angle));
				const float Reach = I % 2 == 0 ? Long : Long * 0.38f;
				Pen.Line(L + 1, At, At + Way * Reach, Faded(RoseGold, 0.42f * Ka), I % 2 == 0 ? 5.0f : 3.0f);
				Pen.Line(L + 2, At, At + Way * Reach * 0.8f, Faded(RosePale, 0.95f * Ka), 1.6f);
			}
			Pen.Disc(L + 1, At, 22.0f, Faded(RoseGold, 0.22f * Ka));
			Pen.Disc(L + 3, At, 7.0f, Faded(RosePale, Ka));
			if (!Glint.bLocked) Pen.Words(L + 2, Glint.Text, Small, At + FVector2f(18.0f, 10.0f), Faded(RosePale, 0.8f * Ka));
		}

		const FVector2f At = V.Lock == ELFKaShot::None ? Centre : Local(V.LockScreen);
		FLinearColor Tint = Ink;
		switch (V.Lock)
		{
		case ELFKaShot::Disarm:
			// A tight white bracket.
			Tint = FLinearColor::White;
			for (const float Side : { -1.0f, 1.0f })
			{
				TArray<FVector2f> Bracket;
				Bracket.Add(At + FVector2f(9.0f * Side, -17.0f));
				Bracket.Add(At + FVector2f(17.0f * Side, -17.0f));
				Bracket.Add(At + FVector2f(17.0f * Side, 17.0f));
				Bracket.Add(At + FVector2f(9.0f * Side, 17.0f));
				Pen.Path(L + 2, MoveTemp(Bracket), Faded(Tint, Ka), 2.6f);
			}
			break;
		case ELFKaShot::Lethal:
		{
			// A wide crimson ring that never quite holds still.
			Tint = Crimson;
			const float Radius = 44.0f + 3.0f * FMath::Sin(Now * 23.0f);
			Pen.Ring(L + 1, At, Radius, Faded(Soot, 0.5f * Ka), 7.0f);
			Pen.Ring(L + 2, At, Radius, Faded(Tint, Ka), 3.4f);
			break;
		}
		case ELFKaShot::Trick:
			Tint = RosePale;
			Pen.Ring(L + 2, At, 25.0f, Faded(RoseGold, Ka), 2.4f);
			break;
		default:
			Pen.Ring(L + 2, Centre, 5.0f, Faded(Ink, 0.7f * Ka), 1.6f);
			break;
		}
		const FString Label = V.KaRounds <= 0 ? FString(TEXT("The Ka gun is empty"))
			: V.Lock == ELFKaShot::None ? FString(TEXT("Nothing held. The trigger will not spend a round.")) : V.LockLabel;
		Pen.Plate(L + 3, Label, V.Lock == ELFKaShot::None ? Small : Bold, FVector2f(Centre.X, Size.Y * 0.70f),
			Faded(V.Lock == ELFKaShot::Lethal ? FLinearColor(1.0f, 0.30f, 0.26f) : Tint, Ka));

		const float Wide = 220.0f * V.Breath01;
		Pen.Box(L + 1, FVector2f(Centre.X - 111.0f, Size.Y * 0.66f - 1.0f), FVector2f(222.0f, 5.0f), Faded(Soot, 0.5f * Ka));
		Pen.Box(L + 2, FVector2f(Centre.X - Wide * 0.5f, Size.Y * 0.66f), FVector2f(Wide, 3.0f), Faded(V.Breath01 < 0.25f ? Crimson : Silver, Ka));
	}

	// --- The scrap gun's aim ---
	const float Scrap = (1.0f - V.Focus) * Own;
	if (V.bCrosshair && Scrap > 0.01f)
	{
		for (int32 I = 0; I < 4; ++I)
		{
			const float Angle = UE_HALF_PI * I;
			const FVector2f Way(FMath::Cos(Angle), FMath::Sin(Angle));
			Pen.Line(L, Centre + Way * V.Spread, Centre + Way * (V.Spread + 11.0f), Faded(Soot, 0.5f * Scrap), 4.5f);
			Pen.Line(L + 1, Centre + Way * (V.Spread + 1.0f), Centre + Way * (V.Spread + 10.0f), Faded(Ink, Scrap), 2.0f);
		}
		Pen.Disc(L + 1, Centre, 3.0f, Faded(Ink, Scrap));
		if (V.HitFlash > 0.01f)
		{
			for (int32 I = 0; I < 4; ++I)
			{
				const float Angle = UE_HALF_PI * (I + 0.5f);
				const FVector2f Way(FMath::Cos(Angle), FMath::Sin(Angle));
				Pen.Line(L + 2, Centre + Way * 7.0f, Centre + Way * 17.0f, Faded(V.bHitKilled ? Crimson : FLinearColor::White, V.HitFlash * Scrap), 2.6f);
			}
		}
	}

	// --- The reload, close to where the eyes are ---
	if (Own > 0.01f && Scrap > 0.01f && (V.bReloading || V.QuickFlash > 0.01f))
	{
		const FVector2f Bar(260.0f, 9.0f);
		const FVector2f At(Centre.X - Bar.X * 0.5f, Size.Y * 0.60f);
		Pen.Box(L, At - FVector2f(2.0f, 2.0f), Bar + FVector2f(4.0f, 4.0f), Faded(Soot, 0.75f * Scrap));
		const float From = T::ReloadWindowOpens / T::ReloadSeconds;
		const float To = T::ReloadWindowCloses / T::ReloadSeconds;
		const bool bGood = V.bReloadQuick || V.QuickFlash > 0.01f;
		const FLinearColor Window = bGood ? RosePale : V.bReloadTried ? Faded(Iron, 0.9f) : Amber;
		Pen.Box(L + 1, At + FVector2f(Bar.X * From, 0.0f), FVector2f(Bar.X * (To - From), Bar.Y), Faded(Window, Scrap));
		if (V.bReloading)
		{
			Pen.Box(L + 1, At, FVector2f(Bar.X * V.Reload01, 2.0f), Faded(Ink, 0.7f * Scrap));
			Pen.Box(L + 2, At + FVector2f(Bar.X * V.Reload01 - 1.5f, -5.0f), FVector2f(3.0f, Bar.Y + 10.0f), Faded(FLinearColor::White, Scrap));
		}
		if (V.QuickFlash > 0.01f)
		{
			Pen.Box(L + 3, At, Bar, Faded(RosePale, 0.8f * V.QuickFlash * Scrap));
		}
		const FString Cue = bGood ? FString(TEXT("Quick hands")) : V.bReloadTried ? FString(TEXT("Fumbled")) : FString(TEXT("R"));
		const FVector2f CueSize = Pen.Measure(Cue, Bold);
		const float CueX = bGood || V.bReloadTried ? Centre.X : At.X + Bar.X * (From + To) * 0.5f;
		Pen.Words(L + 2, Cue, Bold, FVector2f(CueX - CueSize.X * 0.5f, At.Y + 15.0f), Faded(bGood ? RosePale : V.bReloadTried ? Iron * 2.0f : Ink, Scrap));
	}

	// --- Six dull shells in a row, and what is left in the pocket ---
	const float Row = V.ScrapShown * Scrap;
	if (Row > 0.01f)
	{
		const FString Reserve = FString::Printf(TEXT("%d"), V.Reserve);
		const FVector2f ReserveSize = Pen.Measure(Reserve, Large);
		const FVector2f End(Size.X - 46.0f, Size.Y - 48.0f);
		Pen.Words(L + 1, Reserve, Large, End - ReserveSize, Faded(Ink, Row));
		const float Left = End.X - 66.0f - 21.0f * T::ScrapChambers;
		Pen.Box(L, FVector2f(Left - 14.0f, End.Y - 46.0f), FVector2f(End.X - Left + 28.0f, 58.0f), Faded(Soot, 0.42f * Row));
		for (int32 I = 0; I < T::ScrapChambers; ++I)
		{
			const FVector2f At(Left + 21.0f * I, End.Y - 36.0f);
			const bool bLive = I < V.Loaded;
			Pen.Box(L + 1, At, FVector2f(13.0f, 32.0f), Faded(bLive ? IronEdge : Soot, (bLive ? 1.0f : 0.5f) * Row));
			if (bLive)
			{
				Pen.Box(L + 2, At + FVector2f(2.0f, 11.0f), FVector2f(9.0f, 19.0f), Faded(Iron, Row));
				Pen.Box(L + 2, At + FVector2f(3.0f, 2.0f), FVector2f(7.0f, 8.0f), Faded(Iron * 0.6f, Row));
			}
		}
	}

	// --- The Ka cylinder: five bright, and the sixth cracked and dark ---
	const float Drum = V.KaShown * Own;
	if (Drum > 0.01f)
	{
		const FVector2f Hub(Size.X - 128.0f, Size.Y - 128.0f);
		Pen.Disc(L, Hub, 172.0f, Faded(RoseGold * 0.35f, 0.55f * Drum));
		Pen.Disc(L + 1, Hub, 166.0f, Faded(FLinearColor(0.02f, 0.018f, 0.022f), 0.94f * Drum));
		Pen.Disc(L + 2, Hub, 14.0f, Faded(RoseGold * 0.5f, Drum));
		for (int32 I = 0; I < 6; ++I)
		{
			const float Angle = FMath::DegreesToRadians(-90.0f + 60.0f * I);
			const FVector2f At = Hub + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * 53.0f;
			if (I == 5)
			{
				Pen.Disc(L + 2, At, 42.0f, Faded(Soot, Drum));
				Pen.Ring(L + 3, At, 20.0f, Faded(Iron, 0.7f * Drum), 1.4f);
				TArray<FVector2f> Crack;
				Crack.Add(At + FVector2f(-15.0f, -11.0f));
				Crack.Add(At + FVector2f(-4.0f, -4.0f));
				Crack.Add(At + FVector2f(-7.0f, 4.0f));
				Crack.Add(At + FVector2f(6.0f, 6.0f));
				Crack.Add(At + FVector2f(14.0f, 15.0f));
				Pen.Path(L + 4, MoveTemp(Crack), Faded(IronEdge, 0.8f * Drum), 1.6f);
			}
			else if (I < T::KaRounds - V.KaRounds)
			{
				Pen.Disc(L + 2, At, 42.0f, Faded(Iron * 0.5f, Drum));
				Pen.Disc(L + 3, At, 34.0f, Faded(Soot, Drum));
			}
			else
			{
				Pen.Disc(L + 2, At, 42.0f, Faded(RoseGold * 0.6f, Drum));
				Pen.Disc(L + 3, At, 36.0f, Faded(RoseGold, Drum));
				Pen.Disc(L + 4, At, 14.0f, Faded(RosePale, Drum));
			}
		}
	}

	// --- Men who have lost their nerve ---
	for (const FLFShowdownMark& Man : V.Rattled)
	{
		if (Own < 0.01f) break;
		const FVector2f At = Local(Man.Screen);
		Pen.Plate(L + 2, Man.Text, Small, At, Faded(Man.bLocked ? FLinearColor::White : Amber * 1.4f, Own));
		Pen.Box(L + 3, At + FVector2f(-40.0f, 15.0f), FVector2f(80.0f * Man.Left01, 2.0f), Faded(FLinearColor::White, Own));
	}
	if (!V.SpeakTo.IsEmpty() && Own > 0.01f)
	{
		Pen.Plate(L + 4, FString::Printf(TEXT("E   Speak true to %s"), *V.SpeakTo), Bold, FVector2f(Centre.X, Size.Y * 0.78f), Faded(FLinearColor::White, Own));
	}

	// --- How much more he can take: only once he has been hit ---
	if (V.HitsLeft < T::PlayerHits)
	{
		for (int32 I = 0; I < T::PlayerHits; ++I)
		{
			const FVector2f At(56.0f + 24.0f * I, 96.0f);
			Pen.Disc(L, At, 17.0f, Faded(Soot, 0.6f));
			Pen.Disc(L + 1, At, 12.0f, I < V.HitsLeft ? Ink : Faded(Crimson, 0.9f));
		}
	}

	// The standoff is a picture: the keys come up once he has drawn.
	const float Legend = Own * (1.0f - V.StandoffBars);
	if (V.bLegend && Legend > 0.01f)
	{
		static const TCHAR* const Keys[] = {
			TEXT("Hold right mouse   aim the scrap gun"),
			TEXT("Left mouse   fire"),
			TEXT("R   reload, then R again in the amber window"),
			TEXT("Hold Q   Ka-Focus"),
			TEXT("E   speak true to a rattled man"),
			TEXT("Space   sidestep      C   crouch      Shift   run"),
			TEXT("Hold Tab   look at the Ka gun"),
			TEXT("T   start again      H   hide this")
		};
		float Y = Size.Y - 34.0f - 21.0f * UE_ARRAY_COUNT(Keys);
		for (const TCHAR* Key : Keys)
		{
			Pen.Words(L, Key, Small, FVector2f(34.0f, Y), Faded(Ink, 0.72f * Legend));
			Y += 21.0f;
		}
	}
	return L + 7;
}
