// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/YSSkillSlotWidget.h"

#include "CommonActionWidget.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"

void UYSSkillSlotWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	ShowName(SkillName);
}

void UYSSkillSlotWidget::SetInputAction(const UInputAction* InAction)
{
	if ( IsValid(KeyIcon) == false )
	{
		return;
	}

	KeyIcon->SetEnhancedInputAction(const_cast<UInputAction*>(InAction));
}

void UYSSkillSlotWidget::SetBoundSkill(TSubclassOf<UGameplayAbility> InAbility, const FText& InName)
{
	BoundAbility = InAbility;
	ShowName(InName.IsEmpty() ? SkillName : InName);
}

void UYSSkillSlotWidget::ShowName(const FText& InName)
{
	if ( IsValid(NameText) == false )
	{
		return;
	}

	NameText->SetText(InName);
	NameText->SetVisibility(InName.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UYSSkillSlotWidget::SetCharges(int32 Available, int32 MaxCharges)
{
	if ( IsValid(ChargeText) )
	{
		ChargeText->SetText(FText::FromString(FString::Printf(TEXT("%d/%d"), Available, MaxCharges)));
		ChargeText->SetVisibility(MaxCharges > 1 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	OnChargesChanged(Available, MaxCharges);
}

void UYSSkillSlotWidget::SetRecharge(float EndTime, float Duration)
{
	RechargeEndTime = EndTime;
	RechargeDuration = Duration;

	if ( IsValid(RechargeBar) == false )
	{
		return;
	}

	const bool bRecharging = RechargeEndTime > GetNow() && RechargeDuration > 0.f;
	RechargeBar->SetVisibility(bRecharging ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UYSSkillSlotWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if ( IsValid(RechargeBar) == false || RechargeDuration <= 0.f )
	{
		return;
	}

	const float Remaining = RechargeEndTime - GetNow();

	if ( Remaining <= 0.f )
	{
		RechargeBar->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	// 차오르는 막대다. 남은 시간이 줄수록 찬다.
	RechargeBar->SetPercent(FMath::Clamp(1.f - Remaining / RechargeDuration, 0.f, 1.f));
}

float UYSSkillSlotWidget::GetNow() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetTimeSeconds() : 0.f;
}
