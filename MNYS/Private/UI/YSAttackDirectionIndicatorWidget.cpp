// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/YSAttackDirectionIndicatorWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

UYSAttackDirectionIndicatorWidget::UYSAttackDirectionIndicatorWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// 임시 모양. 그림이 없으면 색 사각형으로 그린다.
	ArrowBrush.ImageSize = FVector2D(14.f, 30.f);
	ArrowBrush.TintColor = FSlateColor(FLinearColor(1.f, 0.85f, 0.1f));

	UnjustableArrowBrush.ImageSize = FVector2D(14.f, 30.f);
	UnjustableArrowBrush.TintColor = FSlateColor(FLinearColor(1.f, 0.05f, 0.05f));
}

void UYSAttackDirectionIndicatorWidget::NativeConstruct()
{
	Super::NativeConstruct();

	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UYSAttackDirectionIndicatorWidget::AddAttacker(AActor* Attacker, bool bUnjustable)
{
	if ( IsValid(Attacker) == false )
	{
		return;
	}

	FYSIndicatedAttacker* Found = Attackers.FindByPredicate([Attacker](const FYSIndicatedAttacker& Entry) { return Entry.Attacker == Attacker; });
	if ( Found != nullptr )
	{
		Found->bUnjustable = bUnjustable;
		return;
	}

	Attackers.Add({ Attacker, bUnjustable });
	GetOrCreateArrow(Attackers.Num() - 1);
}

void UYSAttackDirectionIndicatorWidget::RemoveAttacker(AActor* Attacker)
{
	Attackers.RemoveAll([Attacker](const FYSIndicatedAttacker& Entry) { return Entry.Attacker.IsValid() == false || Entry.Attacker == Attacker; });
}

UImage* UYSAttackDirectionIndicatorWidget::GetOrCreateArrow(int32 Index)
{
	if ( Arrows.IsValidIndex(Index) )
	{
		return Arrows[Index];
	}

	UImage* Arrow = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());

	if ( UCanvasPanelSlot* ArrowSlot = ArrowCanvas->AddChildToCanvas(Arrow) )
	{
		ArrowSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		ArrowSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		ArrowSlot->SetAutoSize(true);
	}

	Arrow->SetVisibility(ESlateVisibility::Collapsed);
	Arrows.Add(Arrow);
	return Arrow;
}

bool UYSAttackDirectionIndicatorWidget::IsOnScreen(const APlayerController* PC, const AActor* Attacker)
{
	FVector2D ScreenPosition;

	if ( PC->ProjectWorldLocationToScreen(Attacker->GetActorLocation(), ScreenPosition) == false )
	{
		return false;
	}

	int32 SizeX = 0;
	int32 SizeY = 0;
	PC->GetViewportSize(SizeX, SizeY);

	return ScreenPosition.X >= 0.f && ScreenPosition.Y >= 0.f && ScreenPosition.X <= SizeX && ScreenPosition.Y <= SizeY;
}

void UYSAttackDirectionIndicatorWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const APlayerController* PC = GetOwningPlayer();
	const APawn* Pawn = IsValid(PC) ? PC->GetPawn() : nullptr;
	const float ViewYaw = IsValid(PC) ? PC->GetControlRotation().Yaw : 0.f;

	for ( int32 Index = 0; Index < Arrows.Num(); ++Index )
	{
		UImage* Arrow = Arrows[Index];
		const AActor* Attacker = Attackers.IsValidIndex(Index) ? Attackers[Index].Attacker.Get() : nullptr;

		if ( IsValid(Pawn) == false || IsValid(Attacker) == false || IsOnScreen(PC, Attacker) )
		{
			Arrow->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}

		const FVector ToAttacker = Attacker->GetActorLocation() - Pawn->GetActorLocation();
		const float Angle = FRotator::NormalizeAxis(FMath::RadiansToDegrees(FMath::Atan2(ToAttacker.Y, ToAttacker.X)) - ViewYaw);
		const float Radians = FMath::DegreesToRadians(Angle);

		// 0도가 위(정면), 시계 방향이 오른쪽이다. 화면 Y 는 아래로 증가한다.
		if ( UCanvasPanelSlot* ArrowSlot = Cast<UCanvasPanelSlot>(Arrow->Slot) )
		{
			ArrowSlot->SetPosition(FVector2D(FMath::Sin(Radians), -FMath::Cos(Radians)) * IndicatorRadius);
		}

		Arrow->SetBrush(Attackers[Index].bUnjustable ? UnjustableArrowBrush : ArrowBrush);
		Arrow->SetRenderTransformAngle(Angle);
		Arrow->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}
