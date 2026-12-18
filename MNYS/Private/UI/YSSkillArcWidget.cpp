// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/YSSkillArcWidget.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "UI/YSSkillSlotWidget.h"

namespace
{
	/** 각도는 도. 0 이 오른쪽, 90 이 아래다. */
	FVector2D MakeArcPoint(const FVector2D& Center, float Radius, float Angle)
	{
		const float Radian = FMath::DegreesToRadians(Angle);
		return Center + FVector2D(FMath::Cos(Radian), FMath::Sin(Radian)) * Radius;
	}

	TArray<FVector2f> MakeArcPath(const FVector2D& Center, float Radius, float StartAngle, float EndAngle)
	{
		const int32 Segments = FMath::Max(FMath::CeilToInt32(FMath::Abs(EndAngle - StartAngle) / 6.f), 1);

		TArray<FVector2f> Points;
		Points.Reserve(Segments + 1);

		for ( int32 Index = 0; Index <= Segments; ++Index )
		{
			const float Alpha = static_cast<float>(Index) / Segments;
			Points.Add(FVector2f(MakeArcPoint(Center, Radius, FMath::Lerp(StartAngle, EndAngle, Alpha))));
		}

		return Points;
	}
}

void UYSSkillArcWidget::ApplyInputState(FName InputState, float EndTime, float Duration)
{
	Super::ApplyInputState(InputState, EndTime, Duration);

	WindowEndTime = EndTime;
	WindowDuration = Duration;

	// 접혀 있던 동안은 틱이 돌지 않았다. 보이는 첫 프레임에 옛 자리에 뜨지 않게 한다.
	if ( IsVisible() )
	{
		FollowPawn();
	}
}

void UYSSkillArcWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	PlaceSlots();
}

void UYSSkillArcWidget::PlaceSlots()
{
	const TArray<UYSSkillSlotWidget*> SkillSlots = GetSkillSlots();

	for ( int32 Index = 0; Index < SkillSlots.Num(); ++Index )
	{
		UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(SkillSlots[Index]->Slot);

		if ( IsValid(CanvasSlot) == false )
		{
			continue;
		}

		float Alpha = 0.5f;

		if ( SkillSlots.Num() > 1 )
		{
			Alpha = static_cast<float>(Index) / (SkillSlots.Num() - 1);
		}

		CanvasSlot->SetAutoSize(true);
		CanvasSlot->SetAlignment(FVector2D(0.f, 0.5f));
		CanvasSlot->SetPosition(MakeArcPoint(ArcCenter, ArcRadius, FMath::Lerp(-ArcHalfAngle, ArcHalfAngle, Alpha)) + FVector2D(SlotGap, 0.f));
	}

	if ( IsValid(TimeText) == false )
	{
		return;
	}

	if ( UCanvasPanelSlot* TimeSlot = Cast<UCanvasPanelSlot>(TimeText->Slot) )
	{
		TimeSlot->SetAutoSize(true);
		TimeSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		TimeSlot->SetPosition(GetTimerCenter());
	}
}

void UYSSkillArcWidget::FollowPawn()
{
	const APlayerController* PC = GetOwningPlayer();
	const APawn* Pawn = GetOwningPlayerPawn();
	const FVector2D ViewportSize = UWidgetLayoutLibrary::GetViewportSize(this) / FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), UE_KINDA_SMALL_NUMBER);

	// 캐릭터가 화면 밖이어도 묶음은 보여야 한다. 하단 칸이 숨은 동안에는 고를 것이 여기에만 있다.
	FVector2D Center = ViewportSize * FallbackPosition;
	FVector2D PawnPosition;

	if ( IsValid(PC) && IsValid(Pawn) && UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, Pawn->GetActorLocation(), PawnPosition, false) )
	{
		Center = PawnPosition + FollowOffset;
	}

	const FVector2D Position = Center - ArcCenter;
	const FVector2D MaxPosition = FVector2D::Max(ViewportSize - FVector2D(GetCachedGeometry().GetLocalSize()), FVector2D::ZeroVector);

	SetRenderTranslation(FVector2D(FMath::Clamp(Position.X, 0.f, MaxPosition.X), FMath::Clamp(Position.Y, 0.f, MaxPosition.Y)));
}

void UYSSkillArcWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	FollowPawn();
	Invalidate(EInvalidateWidgetReason::Paint);

	if ( IsValid(TimeText) == false )
	{
		return;
	}

	const float Remaining = GetRemaining();

	TimeText->SetText(FText::FromString(FString::Printf(TEXT("%.1f"), Remaining)));
	TimeText->SetVisibility(Remaining > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

int32 UYSSkillArcWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 LineLayer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled) + 1;
	const FLinearColor Tint = InWidgetStyle.GetColorAndOpacityTint();

	FSlateDrawElement::MakeLines(OutDrawElements, LineLayer, AllottedGeometry.ToPaintGeometry(), MakeArcPath(ArcCenter, ArcRadius, -ArcHalfAngle, ArcHalfAngle), ESlateDrawEffect::None, ArcColor * Tint, true, LineThickness);

	const float Remaining = GetRemaining();

	if ( Remaining <= 0.f )
	{
		return LineLayer;
	}

	// 위에서 시계 방향으로 돌고, 남은 시간이 줄수록 짧아진다.
	const float Sweep = 360.f * FMath::Min(Remaining / WindowDuration, 1.f);
	FSlateDrawElement::MakeLines(OutDrawElements, LineLayer, AllottedGeometry.ToPaintGeometry(), MakeArcPath(GetTimerCenter(), TimerRadius, -90.f, -90.f + Sweep), ESlateDrawEffect::None, TimerColor * Tint, true, LineThickness * 1.5f);

	return LineLayer;
}

FVector2D UYSSkillArcWidget::GetTimerCenter() const
{
	return ArcCenter + FVector2D(ArcRadius * TimerRatio, 0.f);
}

float UYSSkillArcWidget::GetRemaining() const
{
	const UWorld* World = GetWorld();

	if ( World == nullptr || WindowDuration <= 0.f )
	{
		return 0.f;
	}

	return FMath::Max(WindowEndTime - World->GetTimeSeconds(), 0.f);
}
