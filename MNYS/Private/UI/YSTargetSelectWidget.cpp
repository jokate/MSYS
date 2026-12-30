// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/YSTargetSelectWidget.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Character/Components/YSCombatTargetComponent.h"
#include "Components/CanvasPanelSlot.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

void UYSTargetSelectWidget::NativeConstruct()
{
	Super::NativeConstruct();

	SetVisibility(ESlateVisibility::HitTestInvisible);
	Marker->SetVisibility(ESlateVisibility::Collapsed);
}

void UYSTargetSelectWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const UYSCombatTargetComponent* CombatTarget = UYSCombatTargetComponent::Get(GetOwningPlayer());
	const AActor* Enemy = IsValid(CombatTarget) ? CombatTarget->GetSelectingTarget() : nullptr;
	UCanvasPanelSlot* MarkerSlot = Cast<UCanvasPanelSlot>(Marker->Slot);

	if ( IsValid(Enemy) == false || IsValid(MarkerSlot) == false )
	{
		Marker->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	MarkerSlot->SetPosition(CalculateKeyPosition(Enemy, MyGeometry.GetLocalSize()));
	Marker->SetVisibility(ESlateVisibility::HitTestInvisible);
}

FVector2D UYSTargetSelectWidget::CalculateKeyPosition(const AActor* Enemy, const FVector2D& CanvasSize) const
{
	APlayerController* PC = GetOwningPlayer();
	const FVector2D Center = CanvasSize * 0.5f;

	if ( IsValid(PC) == false || IsValid(PC->GetPawn()) == false )
	{
		return Center;
	}

	const FVector2D HalfSize = FVector2D::Max(Center - FVector2D(EdgeMargin), FVector2D::ZeroVector);

	FVector Origin;
	FVector Extent;
	Enemy->GetActorBounds(true, Origin, Extent);

	FVector2D HeadPosition;

	if ( UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, Origin + FVector::UpVector * Extent.Z, HeadPosition, false) )
	{
		HeadPosition.Y -= HeadGap;
		return FVector2D::Clamp(HeadPosition, Center - HalfSize, Center + HalfSize);
	}

	// 카메라 뒤의 적은 투영되지 않는다. 레이더처럼 위가 카메라 정면인 방향으로 가장자리까지 민다.
	const FVector ToEnemy = Enemy->GetActorLocation() - PC->GetPawn()->GetActorLocation();
	const float Radians = FMath::Atan2(ToEnemy.Y, ToEnemy.X) - FMath::DegreesToRadians(PC->GetControlRotation().Yaw);
	const FVector2D Direction(FMath::Sin(Radians), -FMath::Cos(Radians));
	const float ScaleX = HalfSize.X / FMath::Max(FMath::Abs(Direction.X), KINDA_SMALL_NUMBER);
	const float ScaleY = HalfSize.Y / FMath::Max(FMath::Abs(Direction.Y), KINDA_SMALL_NUMBER);

	return Center + Direction * FMath::Min(ScaleX, ScaleY);
}
