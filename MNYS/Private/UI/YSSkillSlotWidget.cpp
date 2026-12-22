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
	bHasCharge = Available > 0;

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
	RefreshRecharge();
}

void UYSSkillSlotWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if ( RechargeDuration <= 0.f )
	{
		return;
	}

	RefreshRecharge();
}

void UYSSkillSlotWidget::RefreshRecharge()
{
	const float Remaining = RechargeDuration > 0.f ? FMath::Max(RechargeEndTime - GetNow(), 0.f) : 0.f;
	const bool bRecharging = Remaining > 0.f;
	const bool bUsable = bHasCharge || bRecharging == false;

	if ( bRecharging == false )
	{
		RechargeDuration = 0.f;
	}

	if ( IsValid(RechargeBar) )
	{
		// 차오르는 막대다. 남은 시간이 줄수록 찬다.
		RechargeBar->SetPercent(bRecharging ? FMath::Clamp(1.f - Remaining / RechargeDuration, 0.f, 1.f) : 0.f);
		RechargeBar->SetVisibility(bRecharging ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	if ( IsValid(RechargeText) )
	{
		RechargeText->SetText(FText::FromString(FString::Printf(TEXT("%.1f"), Remaining)));
		RechargeText->SetVisibility(bUsable ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}

	const float ContentOpacity = bUsable ? 1.f : UnusableOpacity;

	if ( IsValid(KeyIcon) )
	{
		KeyIcon->SetRenderOpacity(ContentOpacity);
	}

	if ( IsValid(NameText) )
	{
		NameText->SetRenderOpacity(ContentOpacity);
	}
}

float UYSSkillSlotWidget::GetNow() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetTimeSeconds() : 0.f;
}
