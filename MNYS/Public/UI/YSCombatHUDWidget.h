// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YSCombatHUDWidget.generated.h"

class UYSAmmoQueueComponent;
class UYSTargetMarkerWidget;
class UYSHUDWindowRowWidget;
class UYSGroggyGaugeWidget;
class UYSSwitchAttackToastWidget;
class UYSNearbyRadarWidget;
class UYSSkillSlotWidget;
class UYSSkillSlotGroupWidget;
class UTextBlock;
class UPanelWidget;
class UYSHpGaugeWidget;
class UCommonActivatableWidgetStack;

/** 전투 HUD 루트. 요소 위젯을 묶기만 한다. 무엇을 언제 보일지는 UYSCombatHUDComponent 가 이벤트를 받아 각 요소에 내린다. */
UCLASS(Abstract)
class MNYS_API UYSCombatHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public :
	UYSTargetMarkerWidget* GetTargetMarker() const { return TargetMarker; }
	UYSHUDWindowRowWidget* GetWindowRow() const { return WindowRow; }
	UYSGroggyGaugeWidget* GetGroggyGauge() const { return GroggyGauge; }
	UYSSwitchAttackToastWidget* GetSwitchAttackToast() const { return SwitchAttackToast; }
	UYSNearbyRadarWidget* GetNearbyRadar() const { return NearbyRadar; }

	/** HUD 에 놓인 스킬 칸 전부. 묶음 안의 칸도 센다. */
	TArray<UYSSkillSlotWidget*> GetSkillSlots() const;

	TArray<UYSSkillSlotGroupWidget*> GetSkillSlotGroups() const;

	/** 스쿼드 체력 게이지. SquadHpList 의 자식 순서가 슬롯 순서다. */
	TArray<UYSHpGaugeWidget*> GetSquadHpGauges() const;

	/** 파츠 화면 같은 팝업을 쌓는 층. 맨 위 하나만 보인다. 없으면 nullptr. */
	UCommonActivatableWidgetStack* GetPopupStack() const { return PopupStack; }

	/** 상호작용 안내 한 줄. 안내가 비면 줄을 숨긴다. */
	void SetInteractPrompt(const FText& Key, const FText& Prompt);

	/** 우클릭 기술 한 칸. 나갈 기술이 없으면 칸을 흐리게 한다. */
	void SetSpecialSkill(const FText& SkillName, bool bAvailable);

	/** 탄 컴포넌트가 없는 캐릭터면 줄을 접는다. */
	void SetAmmoQueue(const UYSAmmoQueueComponent* AmmoQueue);

	/** 입력 상태가 바뀔 때마다 불린다. */
	void ApplyInputState(FName InputState);

protected :
	UPROPERTY(BlueprintReadOnly, Category = "YS | HUD", meta = (BindWidgetOptional))
	TObjectPtr<UYSTargetMarkerWidget> TargetMarker;

	UPROPERTY(BlueprintReadOnly, Category = "YS | HUD", meta = (BindWidgetOptional))
	TObjectPtr<UYSHUDWindowRowWidget> WindowRow;

	UPROPERTY(BlueprintReadOnly, Category = "YS | HUD", meta = (BindWidgetOptional))
	TObjectPtr<UYSGroggyGaugeWidget> GroggyGauge;

	UPROPERTY(BlueprintReadOnly, Category = "YS | HUD", meta = (BindWidgetOptional))
	TObjectPtr<UYSSwitchAttackToastWidget> SwitchAttackToast;

	UPROPERTY(BlueprintReadOnly, Category = "YS | HUD", meta = (BindWidgetOptional))
	TObjectPtr<UYSNearbyRadarWidget> NearbyRadar;

	// 체력 게이지 칸(UYSHpGaugeWidget)을 슬롯 순서대로 담는 판. 칸 수보다 대원이 적으면 남는 칸을 숨긴다.
	UPROPERTY(BlueprintReadOnly, Category = "YS | HUD", meta = (BindWidgetOptional))
	TObjectPtr<UPanelWidget> SquadHpList;

	// 키 글자와 안내 글을 담은 줄. 이 줄을 통째로 보이고 숨긴다.
	UPROPERTY(BlueprintReadOnly, Category = "YS | HUD", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> InteractPrompt;

	UPROPERTY(BlueprintReadOnly, Category = "YS | HUD", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> InteractKeyText;

	UPROPERTY(BlueprintReadOnly, Category = "YS | HUD", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> InteractPromptText;

	// 키 글자와 기술 이름을 담은 칸. 이 칸의 불투명도로 흐림을 보인다.
	UPROPERTY(BlueprintReadOnly, Category = "YS | HUD", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> SpecialSkill;

	UPROPERTY(BlueprintReadOnly, Category = "YS | HUD", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SpecialSkillNameText;

	// UYSAmmoSlotWidget 을 나갈 순서대로 담는 판. 첫 칸이 다음 한 발이다.
	UPROPERTY(BlueprintReadOnly, Category = "YS | HUD", meta = (BindWidgetOptional))
	TObjectPtr<UPanelWidget> AmmoList;

	// 집중해야 하는 입력 상태 동안 통째로 안 보이는 판. 숨길 요소를 이 안에 넣는다.
	UPROPERTY(BlueprintReadOnly, Category = "YS | HUD", meta = (BindWidgetOptional))
	TObjectPtr<UPanelWidget> FocusHiddenPanel;

	UPROPERTY(EditDefaultsOnly, Category = "YS | HUD", meta = (DisplayName = "판을 숨길 입력 상태", GetOptions = "MNYS.YSDeveloperSettings.GetInputStateOptions"))
	TArray<FName> FocusInputStates;

	// HUD 요소 위에 둔다. 맨 위 화면만 입력을 받는다.
	UPROPERTY(BlueprintReadOnly, Category = "YS | HUD", meta = (BindWidgetOptional))
	TObjectPtr<UCommonActivatableWidgetStack> PopupStack;

	UPROPERTY(EditDefaultsOnly, Category = "YS | HUD", meta = (DisplayName = "우클릭 기술 흐릴 때 불투명도", ClampMin = "0", ClampMax = "1"))
	float SpecialSkillDimOpacity = 0.35f;
};
