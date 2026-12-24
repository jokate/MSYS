// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/YSTargetCyclePreviewWidget.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Character/Components/YSCombatTargetComponent.h"
#include "Components/CanvasPanelSlot.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

void UYSTargetCyclePreviewWidget::NativeConstruct()
{
	Super::NativeConstruct();

	SetVisibility(ESlateVisibility::HitTestInvisible);
	PrevKey->SetVisibility(ESlateVisibility::Collapsed);
	NextKey->SetVisibility(ESlateVisibility::Collapsed);
}

void UYSTargetCyclePreviewWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const UYSCombatTargetComponent* CombatTarget = UYSCombatTargetComponent::Get(GetOwningPlayer());
	const AActor* PrevEnemy = nullptr;
	const AActor* NextEnemy = nullptr;

	if ( IsValid(CombatTarget) )
	{
		PrevEnemy = CombatTarget->FindCycleTarget(false);
		NextEnemy = CombatTarget->FindCycleTarget(true);
	}

	const FVector2D CanvasSize = MyGeometry.GetLocalSize();
	float OffsetX = 0.f;

	if ( PrevEnemy == NextEnemy )
	{
		OffsetX = SharedOffset;
	}

	PlaceKey(PrevKey, PrevEnemy, CanvasSize, -OffsetX);
	PlaceKey(NextKey, NextEnemy, CanvasSize, OffsetX);
}

void UYSTargetCyclePreviewWidget::PlaceKey(UWidget* Key, const AActor* Enemy, const FVector2D& CanvasSize, float OffsetX) const
{
	UCanvasPanelSlot* KeySlot = Cast<UCanvasPanelSlot>(Key->Slot);

	if ( IsValid(KeySlot) == false || IsValid(Enemy) == false )
	{
		Key->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	KeySlot->SetPosition(CalculateKeyPosition(Enemy, CanvasSize) + FVector2D(OffsetX, 0.f));
	Key->SetVisibility(ESlateVisibility::HitTestInvisible);
}

FVector2D UYSTargetCyclePreviewWidget::CalculateKeyPosition(const AActor* Enemy, const FVector2D& CanvasSize) const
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
