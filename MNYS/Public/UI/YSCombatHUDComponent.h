// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "ActiveGameplayEffectHandle.h"
#include "Components/ActorComponent.h"
#include "General/YSEnum.h"
#include "Subsystem/YSSquadSubsystem.h"
#include "YSCombatHUDComponent.generated.h"

class UYSAmmoQueueComponent;
class UAbilitySystemComponent;
class UCommonActivatableWidget;
class UGameplayAbility;
class UYSAbilityPlaybackBase;
class UYSAbilitySystemComponent;
class UYSCombatHUDWidget;
class UYSInputStateMachineComponent;
class UYSInputStates;
class UInputAction;
class UYSPopupWidget;
class UYSSkillSlotWidget;
struct FActiveGameplayEffect;
struct FGameplayEffectSpec;
struct FGameplayEventData;
struct FOnAttributeChangeData;

/** 체력 게이지 한 칸이 구독 중인 대원 ASC. */
struct FYSHpGaugeBinding
{
	TWeakObjectPtr<UAbilitySystemComponent> ASC;
	FDelegateHandle HpChangedHandle;
	FDelegateHandle MaxHpChangedHandle;
};

/** 전투 HUD. 이벤트 구독을 전부 여기 한 곳에 둔다. 컨트롤러에 두는 것은 타겟 컴포넌트와 같은 이유로, 폰이 바뀌어도 HUD 가 이어져야 해서다. 폰 교대 · 타겟 변경 때 구독할 ASC 를 갈아끼우고 받은 값을 위젯에 내리기만 하며 폴링하지 않는다 (우클릭 기술 칸만 예외). */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class MNYS_API UYSCombatHUDComponent : public UActorComponent
{
	GENERATED_BODY()

public :
	UYSCombatHUDComponent();

	UFUNCTION(BlueprintPure, Category = "YS | HUD")
	UYSCombatHUDWidget* GetHUDWidget() const { return HUDWidget; }

	/** 팝업 스택에 팝업을 연다. 맨 위가 이미 같은 팝업이면 그것을 돌려준다. 스택이 없으면 nullptr. */
	UYSPopupWidget* PushPopup(TSubclassOf<UYSPopupWidget> PopupClass, const UInputAction* OpenAction);

protected :
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private :
	UFUNCTION()
	void HandlePossessedPawnChanged(APawn* OldPawn, APawn* NewPawn);

	UFUNCTION()
	void HandleTargetChanged(AActor* OldTarget, AActor* NewTarget, EYSTargetChangeReason Reason);

	UFUNCTION()
	void HandleNearbyEnemiesChanged(const TArray<AActor*>& NearbyEnemies);

	UFUNCTION()
	void HandleSwitchWindowOpened(EYSSwitchTrigger Trigger, AActor* Target, float AbuseCooldown);

	UFUNCTION()
	void HandleSwitchAttackFired(const FYSSwitchAttackReport& Report);

	// 플레이어 쪽: 시간창 GE
	void BindPawnASC(APawn* Pawn);
	void UnbindPawnASC();
	void HandleEffectAdded(UAbilitySystemComponent* ASC, const FGameplayEffectSpec& Spec, FActiveGameplayEffectHandle Handle);
	void HandleEffectRemoved(const FActiveGameplayEffect& Effect);

	// 플레이어 쪽: 스킬 칸 충전 · 쿨다운
	void HandleCooldownChanged(TSubclassOf<UGameplayAbility> Ability);
	void RefreshSkillSlots(TSubclassOf<UGameplayAbility> Ability = nullptr);

	// 플레이어 쪽: 입력을 적은 스킬 칸. 입력 상태가 바뀌면 그 입력에 묶인 스킬로 바꾸고, 칸 묶음에 그 상태를 알린다.
	void RefreshSlotKeys(const APawn* Pawn);
	void RefreshBoundSkills();
	void RefreshBoundSkill(UYSSkillSlotWidget& SkillSlot, UYSAbilitySystemComponent& ASC, UYSInputStates& InputState) const;

	// 플레이어 쪽: 장전된 탄
	void RefreshAmmoQueue();

	// 스쿼드 체력: 폰 교대 때 대원마다 다시 구독한다. 칸 순서가 슬롯 순서다.
	void BindSquadHp();
	void UnbindSquadHp();
	void HandleMemberHpChanged(const FOnAttributeChangeData& Data, int32 GaugeIndex);
	void RefreshHpGauge(int32 GaugeIndex);

	// 타겟 쪽: 그로기 게이지
	void BindTargetASC(AActor* Target);
	void UnbindTargetASC();
	void HandleGroggyChanged(const FOnAttributeChangeData& Data);
	void HandleGroggyBroken(const FGameplayEventData* Payload);
	void RefreshGauge();

	// 우클릭 기술 칸: 행동 판정의 미리 보기를 받아 보인다.
	void UpdateSpecialPreviewTimer(bool bHasTarget);
	void RefreshSpecialPreview();
	const UYSAbilityPlaybackBase* FindSpecialPreview() const;

	// 팝업: 맨 위 팝업의 값으로 멈추고, 스택이 비면 게임 입력으로 돌린다.
	void HandleDisplayedPopupChanged(UCommonActivatableWidget* Shown);
	void ApplyGameInput() const;

private :
	UPROPERTY(EditDefaultsOnly, Category = "YS | HUD", meta = (DisplayName = "전투 HUD 위젯"))
	TSubclassOf<UYSCombatHUDWidget> HUDWidgetClass;

	UPROPERTY(EditDefaultsOnly, Category = "YS | HUD", meta = (DisplayName = "우클릭 기술 갱신 주기", ToolTip = "초.", ClampMin = "0.02"))
	float SpecialPreviewInterval = 0.1f;

	FTimerHandle SpecialPreviewTimer;
	FName ShownSpecialNode;
	FText ShownSpecialName;
	bool bSpecialShown = false;

	UPROPERTY(Transient)
	TObjectPtr<UYSCombatHUDWidget> HUDWidget;

	TWeakObjectPtr<UAbilitySystemComponent> PawnASC;
	FDelegateHandle EffectAddedHandle;
	FDelegateHandle EffectRemovedHandle;
	FDelegateHandle CooldownChangedHandle;
	FDelegateHandle AbilityOverridesChangedHandle;

	TWeakObjectPtr<UYSInputStateMachineComponent> PawnInputStateMachine;
	FDelegateHandle InputStateChangedHandle;

	TWeakObjectPtr<UYSAmmoQueueComponent> PawnAmmoQueue;
	FDelegateHandle AmmoQueueChangedHandle;

	TWeakObjectPtr<UAbilitySystemComponent> TargetASC;
	FDelegateHandle GroggyChangedHandle;
	FDelegateHandle MaxGroggyChangedHandle;
	FDelegateHandle GroggyBrokenHandle;

	TArray<FYSHpGaugeBinding> HpGaugeBindings;

	FDelegateHandle DisplayedPopupHandle;

	// Broken 이벤트로 들어가고, 그로기 게이지가 0 위로 돌아오면 나온다.
	bool bTargetBroken = false;
};
