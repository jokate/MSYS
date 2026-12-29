#include "UI/YSStatRadarWidget.h"

#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace YSStatRadar
{
	// FYSStatBlock 의 ClampMax 와 같다.
	constexpr float MaxStat = 10.f;

	struct FAxis
	{
		const TCHAR* Label;
		int32 FYSStatBlock::* Value;
	};

	const FAxis Axes[] =
	{
		{ TEXT("HP"), &FYSStatBlock::HP },
		{ TEXT("MEL"), &FYSStatBlock::MEL },
		{ TEXT("RNG"), &FYSStatBlock::RNG },
		{ TEXT("AGI"), &FYSStatBlock::AGI },
		{ TEXT("SYN"), &FYSStatBlock::SYN },
		{ TEXT("SCL"), &FYSStatBlock::SCL },
	};

	constexpr int32 AxisCount = UE_ARRAY_COUNT(Axes);

	/** 첫 축이 위, 나머지는 시계 방향. */
	FVector2f GetPoint(const FVector2f& Center, int32 Axis, float Distance)
	{
		const float Radian = UE_TWO_PI * Axis / AxisCount - UE_HALF_PI;
		return Center + FVector2f(FMath::Cos(Radian), FMath::Sin(Radian)) * Distance;
	}
}

void UYSStatRadarWidget::SetStats(const FYSStatBlock& InStats)
{
	Stats = InStats;
	Invalidate(EInvalidateWidgetReason::Paint);
}

int32 UYSStatRadarWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	using namespace YSStatRadar;

	const int32 GridLayer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled) + 1;
	const int32 FillLayer = GridLayer + 1;
	const int32 LineLayer = GridLayer + 2;
	const FLinearColor Tint = InWidgetStyle.GetColorAndOpacityTint();
	const FVector2f Center = FVector2f(AllottedGeometry.GetLocalSize()) * 0.5f;
	const FPaintGeometry PaintGeometry = AllottedGeometry.ToPaintGeometry();

	// 눈금은 최대값의 절반과 전부.
	for ( const float Ratio : { 0.5f, 1.f } )
	{
		TArray<FVector2f> Ring;

		for ( int32 Axis = 0; Axis <= AxisCount; ++Axis )
		{
			Ring.Add(GetPoint(Center, Axis % AxisCount, Radius * Ratio));
		}

		FSlateDrawElement::MakeLines(OutDrawElements, GridLayer, PaintGeometry, MoveTemp(Ring), ESlateDrawEffect::None, GridColor * Tint, true, 1.f);
	}

	const FSlateRenderTransform& Transform = AllottedGeometry.GetAccumulatedRenderTransform();
	const FColor FillVertexColor = (FillColor * Tint).ToFColor(true);
	const TSharedRef<FSlateFontMeasure> FontMeasure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();

	TArray<FSlateVertex> Vertices;
	TArray<SlateIndex> Indices;
	TArray<FVector2f> Outline;
	Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Center, FVector2f::ZeroVector, FillVertexColor));

	for ( int32 Axis = 0; Axis < AxisCount; ++Axis )
	{
		const int32 Value = Stats.*Axes[Axis].Value;
		const FVector2f Point = GetPoint(Center, Axis, Radius * FMath::Clamp(Value / MaxStat, 0.f, 1.f));

		Outline.Add(Point);
		Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Point, FVector2f::ZeroVector, FillVertexColor));
		Indices.Append({ 0, static_cast<SlateIndex>(Axis + 1), static_cast<SlateIndex>((Axis + 1) % AxisCount + 1) });

		FSlateDrawElement::MakeLines(OutDrawElements, GridLayer, PaintGeometry, TArray<FVector2f>{ Center, GetPoint(Center, Axis, Radius) }, ESlateDrawEffect::None, GridColor * Tint, true, 1.f);

		const FString Label = FString::Printf(TEXT("%s %d"), Axes[Axis].Label, Value);
		const FVector2f LabelSize = FVector2f(FontMeasure->Measure(Label, LabelFont));
		const FVector2f LabelPosition = GetPoint(Center, Axis, Radius + LabelGap) - LabelSize * 0.5f;
		FSlateDrawElement::MakeText(OutDrawElements, LineLayer, AllottedGeometry.ToPaintGeometry(LabelSize, FSlateLayoutTransform(LabelPosition)), Label, LabelFont, ESlateDrawEffect::None, LabelColor * Tint);
	}

	Outline.Add(FVector2f(Outline[0]));

	const FSlateResourceHandle White = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*FCoreStyle::Get().GetBrush("GenericWhiteBox"));
	FSlateDrawElement::MakeCustomVerts(OutDrawElements, FillLayer, White, Vertices, Indices, nullptr, 0, 0);
	FSlateDrawElement::MakeLines(OutDrawElements, LineLayer, PaintGeometry, MoveTemp(Outline), ESlateDrawEffect::None, LineColor * Tint, true, 2.f);

	return LineLayer;
}
