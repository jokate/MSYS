// Fill out your copyright notice in the Description page of Project Settings.


#include "UI/YSCombatHUDComponent.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "TimerManager.h"
#include "YSAbilitySystemComponent.h"
#include "Ability/YSActionJudge.h"
#include "Ability/YSGameplayAbility.h"
#include "Ability/AbilityComponent/YSAbilityPlayback.h"
#include "Ability/GameplayEffectComponents/YSInputStateGEComponent.h"
#include "Character/YSCharacterPlayer.h"
#include "Character/AttributeSet/YSCharacterAttributeSetBase.h"
#include "Character/AttributeSet/YSGroggyAttributeSet.h"
#include "Character/Components/YSCombatTargetComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "General/YSGameplayTag.h"
#include "General/YSInputGameplayTags.h"
#include "Input/YSInputConfig.h"
#include "Input/StateMachine/YSInputStateMachineComponent.h"
#include "Input/StateMachine/YSInputStates.h"
#include "Input/CommonUIActionRouterBase.h"
#include "Kismet/GameplayStatics.h"
#include "GenericTeamAgentInterface.h"
#include "Subsystem/YSCombatEventSubsystem.h"
#include "Subsystem/YSSquadSubsystem.h"
#include "UI/YSGroggyGaugeWidget.h"
#include "UI/YSAttackDirectionIndicatorWidget.h"
#include "UI/YSCombatHUDWidget.h"
#include "UI/YSHpGaugeWidget.h"
#include "UI/YSHUDWindowRowWidget.h"
#include "UI/YSNearbyRadarWidget.h"
#include "UI/YSPopupWidget.h"
#include "UI/YSSkillSlotGroupWidget.h"
#include "UI/YSSkillSlotWidget.h"
#include "UI/YSSwitchAttackToastWidget.h"
#include "UI/YSTargetMarkerWidget.h"
#include "Widgets/CommonActivatableWidgetContainer.h"

namespace
{
	UYSSquadSubsystem* GetSquad(const UWorld* World)
	{
		const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
		return GameInstance ? GameInstance->GetSubsystem<UYSSquadSubsystem>() : nullptr;
	}

	FText GetSpecialSkillName(const UYSAbilityPlaybackBase* Node)
	{
		if ( IsValid(Node) == false || Node->StateName.IsNone() )
		{
			return NSLOCTEXT("YSCombatHUD", "SpecialNone", "—");
		}

		if ( Node->DisplayName.IsEmpty() == false )
		{
			return Node->DisplayName;
		}

		// 경로 이름은 묶음/잎(예: 상황/NB3_Issen)이다. 표시 이름이 비면 묶음을 떼고 잎만 보인다.
		const FString PathName = Node->StateName.ToString();
		FString LeafName = PathName;
		PathName.Split(TEXT("/"), nullptr, &LeafName, ESearchCase::CaseSensitive, ESearchDir::FromEnd);
		return FText::FromString(LeafName);
	}
}

UYSCombatHUDComponent::UYSCombatHUDComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UYSCombatHUDComponent::BeginPlay()
{
	Super::BeginPlay();

	APlayerController* PC = Cast<APlayerController>(GetOwner());

	if ( IsValid(PC) == false || PC->IsLocalController() == false )
	{
		return;
	}

	if ( HUDWidgetClass == nullptr )
	{
		UE_LOG(LogTemp, Warning, TEXT("[CombatHUD] 전투 HUD 위젯 클래스가 비어 있어 HUD 를 띄우지 않았다. 컨트롤러 BP 에서 채워야 한다."));
		return;
	}

	HUDWidget = CreateWidget<UYSCombatHUDWidget>(PC, HUDWidgetClass);

	if ( IsValid(HUDWidget) == false )
	{
		return;
	}

	HUDWidget->AddToViewport();

	if ( UCommonActivatableWidgetStack* Stack = HUDWidget->GetPopupStack() )
	{
		DisplayedPopupHandle = Stack->OnDisplayedWidgetChanged().AddUObject(this, &UYSCombatHUDComponent::HandleDisplayedPopupChanged);
	}

	PC->OnPossessedPawnChanged.AddDynamic(this, &UYSCombatHUDComponent::HandlePossessedPawnChanged);
	BindPawnASC(PC->GetPawn());
	BindSquadHp();

	if ( UYSCombatTargetComponent* CombatTarget = UYSCombatTargetComponent::Get(PC) )
	{
		CombatTarget->OnTargetChanged.AddDynamic(this, &UYSCombatHUDComponent::HandleTargetChanged);
		HandleTargetChanged(nullptr, CombatTarget->GetCurrentTarget(), EYSTargetChangeReason::Auto);

		CombatTarget->OnNearbyEnemiesChanged.AddDynamic(this, &UYSCombatHUDComponent::HandleNearbyEnemiesChanged);
		HandleNearbyEnemiesChanged(CombatTarget->GetNearbyEnemies());
	}

	if ( UYSSquadSubsystem* Squad = GetSquad(GetWorld()) )
	{
		Squad->OnSwitchWindowOpened.AddDynamic(this, &UYSCombatHUDComponent::HandleSwitchWindowOpened);
		Squad->OnSwitchAttackFired.AddDynamic(this, &UYSCombatHUDComponent::HandleSwitchAttackFired);
	}

	if ( UYSCombatEventSubsystem* CombatEvents = UYSCombatEventSubsystem::Get(this) )
	{
		TelegraphBeganHandle = CombatEvents->OnAttackTelegraphBegan.AddUObject(this, &UYSCombatHUDComponent::HandleAttackTelegraphBegan);
		TelegraphEndedHandle = CombatEvents->OnAttackTelegraphEnded.AddUObject(this, &UYSCombatHUDComponent::HandleAttackTelegraphEnded);
	}
}

void UYSCombatHUDComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if ( UCommonActivatableWidgetStack* Stack = IsValid(HUDWidget) ? HUDWidget->GetPopupStack() : nullptr )
	{
		Stack->OnDisplayedWidgetChanged().Remove(DisplayedPopupHandle);
	}

	UnbindPawnASC();
	UnbindTargetASC();
	UnbindSquadHp();

	if ( UWorld* World = GetWorld() )
	{
		World->GetTimerManager().ClearTimer(SpecialPreviewTimer);
	}

	if ( APlayerController* PC = Cast<APlayerController>(GetOwner()) )
	{
		PC->OnPossessedPawnChanged.RemoveDynamic(this, &UYSCombatHUDComponent::HandlePossessedPawnChanged);

		if ( UYSCombatTargetComponent* CombatTarget = UYSCombatTargetComponent::Get(PC) )
		{
			CombatTarget->OnTargetChanged.RemoveDynamic(this, &UYSCombatHUDComponent::HandleTargetChanged);
			CombatTarget->OnNearbyEnemiesChanged.RemoveDynamic(this, &UYSCombatHUDComponent::HandleNearbyEnemiesChanged);
		}
	}

	// 스쿼드는 게임 인스턴스 수명이라 컨트롤러보다 오래 산다. 레벨이 바뀌어도 죽은 구독이 남지 않게 끊는다.
	if ( UYSSquadSubsystem* Squad = GetSquad(GetWorld()) )
	{
		Squad->OnSwitchWindowOpened.RemoveDynamic(this, &UYSCombatHUDComponent::HandleSwitchWindowOpened);
		Squad->OnSwitchAttackFired.RemoveDynamic(this, &UYSCombatHUDComponent::HandleSwitchAttackFired);
	}

	if ( UYSCombatEventSubsystem* CombatEvents = UYSCombatEventSubsystem::Get(this) )
	{
		CombatEvents->OnAttackTelegraphBegan.Remove(TelegraphBeganHandle);
		CombatEvents->OnAttackTelegraphEnded.Remove(TelegraphEndedHandle);
	}

	if ( IsValid(HUDWidget) )
	{
		HUDWidget->RemoveFromParent();
		HUDWidget = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

void UYSCombatHUDComponent::HandlePossessedPawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	UnbindPawnASC();
	BindPawnASC(NewPawn);
	UnbindSquadHp();
	BindSquadHp();
	RefreshSpecialPreview();
}

void UYSCombatHUDComponent::HandleTargetChanged(AActor* OldTarget, AActor* NewTarget, EYSTargetChangeReason Reason)
{
	if ( IsValid(HUDWidget) == false )
	{
		return;
	}

	if ( UYSTargetMarkerWidget* Marker = HUDWidget->GetTargetMarker() )
	{
		Marker->SetTarget(NewTarget);
	}

	if ( UYSNearbyRadarWidget* Radar = HUDWidget->GetNearbyRadar() )
	{
		Radar->SetCurrentTarget(NewTarget);
	}

	UnbindTargetASC();
	BindTargetASC(NewTarget);
	RefreshGauge();

	// 남용 쿨이 대상별인 정책이면 막대가 지금 타겟의 남은 시간을 따라가야 한다. 0 이면 숨는다.
	if ( UYSHUDWindowRowWidget* Row = HUDWidget->GetWindowRow() )
	{
		const UYSSquadSubsystem* Squad = GetSquad(GetWorld());
		Row->StartAbuseCooldown(Squad ? Squad->GetSwitchAbuseCooldownRemaining(NewTarget) : 0.f);
	}

	UpdateSpecialPreviewTimer(IsValid(NewTarget));
}

void UYSCombatHUDComponent::HandleNearbyEnemiesChanged(const TArray<AActor*>& NearbyEnemies)
{
	if ( IsValid(HUDWidget) == false )
	{
		return;
	}

	if ( UYSNearbyRadarWidget* Radar = HUDWidget->GetNearbyRadar() )
	{
		Radar->SetEnemies(NearbyEnemies);
	}
}

void UYSCombatHUDComponent::HandleSwitchWindowOpened(EYSSwitchTrigger Trigger, AActor* Target, float AbuseCooldown)
{
	if ( IsValid(HUDWidget) == false )
	{
		return;
	}

	if ( UYSHUDWindowRowWidget* Row = HUDWidget->GetWindowRow() )
	{
		Row->StartAbuseCooldown(AbuseCooldown);
	}
}

void UYSCombatHUDComponent::HandleSwitchAttackFired(const FYSSwitchAttackReport& Report)
{
	if ( IsValid(HUDWidget) == false )
	{
		return;
	}

	if ( UYSSwitchAttackToastWidget* Toast = HUDWidget->GetSwitchAttackToast() )
	{
		Toast->ShowReport(Report);
	}
}

void UYSCombatHUDComponent::HandleAttackTelegraphBegan(AActor* Attacker, bool bUnjustable)
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	UYSAttackDirectionIndicatorWidget* Indicator = IsValid(HUDWidget) ? HUDWidget->GetAttackDirectionIndicator() : nullptr;

	if ( IsValid(PC) == false || IsValid(Indicator) == false || IsValid(Attacker) == false )
	{
		return;
	}

	if ( FGenericTeamId::GetAttitude(PC->GetPawn(), Attacker) != ETeamAttitude::Hostile )
	{
		return;
	}

	Indicator->AddAttacker(Attacker, bUnjustable);
}

void UYSCombatHUDComponent::HandleAttackTelegraphEnded(AActor* Attacker)
{
	UYSAttackDirectionIndicatorWidget* Indicator = IsValid(HUDWidget) ? HUDWidget->GetAttackDirectionIndicator() : nullptr;

	if ( IsValid(Indicator) == false )
	{
		return;
	}

	Indicator->RemoveAttacker(Attacker);
}

void UYSCombatHUDComponent::BindPawnASC(APawn* Pawn)
{
	UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Pawn);

	if ( IsValid(ASC) == false )
	{
		return;
	}

	PawnASC = ASC;
	EffectAddedHandle = ASC->OnActiveGameplayEffectAddedDelegateToSelf.AddUObject(this, &UYSCombatHUDComponent::HandleEffectAdded);
	EffectRemovedHandle = ASC->OnAnyGameplayEffectRemovedDelegate().AddUObject(this, &UYSCombatHUDComponent::HandleEffectRemoved);

	if ( UYSAbilitySystemComponent* YSASC = Cast<UYSAbilitySystemComponent>(ASC) )
	{
		CooldownChangedHandle = YSASC->OnCooldownChanged.AddUObject(this, &UYSCombatHUDComponent::HandleCooldownChanged);
	}

	if ( UYSInputStateMachineComponent* InputStateMachine = UYSInputStateMachineComponent::Get(Pawn) )
	{
		PawnInputStateMachine = InputStateMachine;
		InputStateChangedHandle = InputStateMachine->OnInputStateChanged.AddUObject(this, &UYSCombatHUDComponent::RefreshBoundSkills);
	}

	RefreshSlotKeys(Pawn);
	RefreshBoundSkills();
	RefreshSkillSlots();
}

void UYSCombatHUDComponent::UnbindPawnASC()
{
	if ( UAbilitySystemComponent* ASC = PawnASC.Get() )
	{
		ASC->OnActiveGameplayEffectAddedDelegateToSelf.Remove(EffectAddedHandle);
		ASC->OnAnyGameplayEffectRemovedDelegate().Remove(EffectRemovedHandle);

		if ( UYSAbilitySystemComponent* YSASC = Cast<UYSAbilitySystemComponent>(ASC) )
		{
			YSASC->OnCooldownChanged.Remove(CooldownChangedHandle);
		}
	}

	if ( UYSInputStateMachineComponent* InputStateMachine = PawnInputStateMachine.Get() )
	{
		InputStateMachine->OnInputStateChanged.Remove(InputStateChangedHandle);
	}

	PawnInputStateMachine.Reset();
	InputStateChangedHandle.Reset();
	PawnASC.Reset();
	EffectAddedHandle.Reset();
	EffectRemovedHandle.Reset();
	CooldownChangedHandle.Reset();

	if ( IsValid(HUDWidget) )
	{
		if ( UYSHUDWindowRowWidget* Row = HUDWidget->GetWindowRow() )
		{
			Row->ClearWindows();
		}

		// 폰이 없는 동안은 입력 상태 알림이 오지 않는다. 숨긴 묶음이 숨은 채 남지 않게 한다.
		for ( UYSSkillSlotGroupWidget* Group : HUDWidget->GetSkillSlotGroups() )
		{
			Group->ApplyInputState(NAME_None, 0.f, 0.f);
		}
	}
}

void UYSCombatHUDComponent::HandleCooldownChanged(TSubclassOf<UGameplayAbility> Ability)
{
	RefreshSkillSlots(Ability);
}

void UYSCombatHUDComponent::RefreshSkillSlots(TSubclassOf<UGameplayAbility> Ability)
{
	const UYSAbilitySystemComponent* YSASC = Cast<UYSAbilitySystemComponent>(PawnASC.Get());

	if ( IsValid(HUDWidget) == false || IsValid(YSASC) == false )
	{
		return;
	}

	// Ability 가 비면 모든 칸을 다시 그린다 (폰 교대).
	for ( UYSSkillSlotWidget* SkillSlot : HUDWidget->GetSkillSlots() )
	{
		const TSubclassOf<UGameplayAbility> SlotAbility = SkillSlot->GetAbility();

		if ( SlotAbility == nullptr || (Ability != nullptr && YSASC->SharesCooldown(SlotAbility, Ability) == false) )
		{
			continue;
		}

		const UYSGameplayAbility* AbilityCDO = Cast<UYSGameplayAbility>(SlotAbility->GetDefaultObject());
		const int32 MaxCharges = IsValid(AbilityCDO) ? AbilityCDO->GetMaxCharges() : 1;
		const int32 Available = FMath::Max(MaxCharges - YSASC->GetRechargingCount(SlotAbility), 0);

		SkillSlot->SetCharges(Available, MaxCharges);
		SkillSlot->SetRecharge(YSASC->GetNextRechargeEndTime(SlotAbility), YSASC->GetRechargeDuration(SlotAbility));
	}
}

void UYSCombatHUDComponent::RefreshSlotKeys(const APawn* Pawn)
{
	const AYSCharacterPlayer* Player = Cast<AYSCharacterPlayer>(Pawn);

	if ( IsValid(HUDWidget) == false || IsValid(Player) == false || IsValid(Player->GetInputConfig()) == false )
	{
		return;
	}

	for ( UYSSkillSlotWidget* SkillSlot : HUDWidget->GetSkillSlots() )
	{
		SkillSlot->SetInputAction(Player->GetInputConfig()->FindInputActionForTag(SkillSlot->GetInputTag()));
	}
}

void UYSCombatHUDComponent::RefreshBoundSkills()
{
	UYSAbilitySystemComponent* ASC = Cast<UYSAbilitySystemComponent>(PawnASC.Get());
	const UYSInputStateMachineComponent* InputStateMachine = PawnInputStateMachine.Get();

	if ( IsValid(HUDWidget) == false || IsValid(ASC) == false )
	{
		return;
	}

	if ( IsValid(InputStateMachine) == false || IsValid(InputStateMachine->CurrentInputState) == false )
	{
		return;
	}

	for ( UYSSkillSlotWidget* SkillSlot : HUDWidget->GetSkillSlots() )
	{
		if ( SkillSlot->GetInputTag().IsValid() )
		{
			RefreshBoundSkill(*SkillSlot, *ASC, *InputStateMachine->CurrentInputState);
		}
	}

	const FName StateName = InputStateMachine->CurrentInputState->GetStateName();
	float EndTime = 0.f;
	float Duration = 0.f;
	UYSInputStateGEComponent::FindStateTime(ASC, StateName, EndTime, Duration);

	for ( UYSSkillSlotGroupWidget* Group : HUDWidget->GetSkillSlotGroups() )
	{
		Group->ApplyInputState(StateName, EndTime, Duration);

		UE_LOG(LogYSJudge, Verbose, TEXT("[스킬 칸 묶음] t=%.3f 상태=%s 묶음=%s 보임=%d 창=%.2f"), GetWorld()->GetTimeSeconds(), *StateName.ToString(), *Group->GetName(), Group->IsVisible() ? 1 : 0, Duration);
	}

	RefreshSkillSlots();
}

void UYSCombatHUDComponent::RefreshBoundSkill(UYSSkillSlotWidget& SkillSlot, UYSAbilitySystemComponent& ASC, UYSInputStates& InputState) const
{
	TArray<FGameplayTag> Intents;
	InputState.ResolveIntents(SkillSlot.GetInputTag(), Intents);

	FGameplayTag BoundIntent;
	const UYSGameplayAbility* Ability = ASC.GetActionJudge()->FindBoundAbility(Intents, BoundIntent);
	const UYSAbilityPlaybackBase* Node = IsValid(Ability) ? Ability->PreviewStart(BoundIntent, ASC.GetOwner()) : nullptr;
	const FText SkillName = IsValid(Node) ? Node->DisplayName : FText::GetEmpty();

	SkillSlot.SetBoundSkill(IsValid(Ability) ? Ability->GetClass() : nullptr, SkillName);

	UE_LOG(LogYSJudge, Verbose, TEXT("[스킬 칸] t=%.3f 상태=%s 입력=%s 스킬=%s 이름=%s"), GetWorld()->GetTimeSeconds(), *InputState.GetStateName().ToString(), *SkillSlot.GetInputTag().ToString(), *GetNameSafe(Ability), *SkillName.ToString());
}

void UYSCombatHUDComponent::HandleEffectAdded(UAbilitySystemComponent* ASC, const FGameplayEffectSpec& Spec, FActiveGameplayEffectHandle Handle)
{
	if ( IsValid(HUDWidget) == false )
	{
		return;
	}

	if ( UYSHUDWindowRowWidget* Row = HUDWidget->GetWindowRow() )
	{
		Row->HandleEffectAdded(Spec, Handle);
	}

	// 열린 창에 같은 창이 다시 걸리면 입력 상태는 그대로라 상태 변경 알림이 오지 않는다.
	if ( Spec.Def != nullptr && Spec.Def->FindComponent<UYSInputStateGEComponent>() != nullptr )
	{
		RefreshBoundSkills();
	}
}

void UYSCombatHUDComponent::HandleEffectRemoved(const FActiveGameplayEffect& Effect)
{
	if ( IsValid(HUDWidget) == false )
	{
		return;
	}

	if ( UYSHUDWindowRowWidget* Row = HUDWidget->GetWindowRow() )
	{
		Row->HandleEffectRemoved(Effect.Handle);
	}
}

void UYSCombatHUDComponent::BindTargetASC(AActor* Target)
{
	UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target);

	// 그로기 셋은 경직 등급 2 적에게만 붙는다(AYSMonster). 셋이 없으면 게이지를 보이지 않는다.
	if ( IsValid(ASC) == false || ASC->HasAttributeSetForAttribute(UYSGroggyAttributeSet::GetGroggyAttribute()) == false )
	{
		return;
	}

	TargetASC = ASC;
	GroggyChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(UYSGroggyAttributeSet::GetGroggyAttribute()).AddUObject(this, &UYSCombatHUDComponent::HandleGroggyChanged);
	MaxGroggyChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(UYSGroggyAttributeSet::GetMaxGroggyAttribute()).AddUObject(this, &UYSCombatHUDComponent::HandleGroggyChanged);
	GroggyBrokenHandle = ASC->GenericGameplayEventCallbacks.FindOrAdd(YSTags::Event_GroggyBroken).AddUObject(this, &UYSCombatHUDComponent::HandleGroggyBroken);

	// 구독 전에 이미 0 이었으면 Broken 은 다시 오지 않으므로 지금 값으로 정한다.
	bTargetBroken = ASC->GetNumericAttribute(UYSGroggyAttributeSet::GetGroggyAttribute()) <= 0.f;
}

void UYSCombatHUDComponent::BindSquadHp()
{
	if ( IsValid(HUDWidget) == false )
	{
		return;
	}

	const TArray<UYSHpGaugeWidget*> Gauges = HUDWidget->GetSquadHpGauges();
	const UYSSquadSubsystem* Squad = GetSquad(GetWorld());
	const bool bHasSquad = Squad && Squad->GetSlotCount() > 0;
	HpGaugeBindings.SetNum(Gauges.Num());

	for ( int32 Index = 0; Index < Gauges.Num(); ++Index )
	{
		FYSCharacterInfo Definition;
		UYSAbilitySystemComponent* MemberASC = nullptr;
		UAbilitySystemComponent* ASC = nullptr;
		bool bShown = false;
		bool bActive = false;

		if ( bHasSquad )
		{
			bShown = Squad->GetSlotInfo(Index, Definition, MemberASC);
			bActive = Squad->GetActiveSlot() == Index;
			ASC = MemberASC;
		}
		else if ( Index == 0 )
		{
			// 스쿼드가 없는 시험 맵은 조종 중인 폰을 첫 칸에 보인다.
			ASC = PawnASC.Get();
			bShown = IsValid(ASC);
			bActive = true;
		}

		Gauges[Index]->SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		Gauges[Index]->SetLabel(Definition.DisplayName);
		Gauges[Index]->SetHighlighted(bActive);

		if ( IsValid(ASC) )
		{
			FYSHpGaugeBinding& Binding = HpGaugeBindings[Index];
			Binding.ASC = ASC;
			Binding.HpChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(UYSCharacterAttributeSetBase::GetHpAttribute()).AddUObject(this, &UYSCombatHUDComponent::HandleMemberHpChanged, Index);
			Binding.MaxHpChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(UYSCharacterAttributeSetBase::GetMaxHpAttribute()).AddUObject(this, &UYSCombatHUDComponent::HandleMemberHpChanged, Index);
		}

		RefreshHpGauge(Index);
	}
}

void UYSCombatHUDComponent::UnbindSquadHp()
{
	for ( const FYSHpGaugeBinding& Binding : HpGaugeBindings )
	{
		if ( UAbilitySystemComponent* ASC = Binding.ASC.Get() )
		{
			ASC->GetGameplayAttributeValueChangeDelegate(UYSCharacterAttributeSetBase::GetHpAttribute()).Remove(Binding.HpChangedHandle);
			ASC->GetGameplayAttributeValueChangeDelegate(UYSCharacterAttributeSetBase::GetMaxHpAttribute()).Remove(Binding.MaxHpChangedHandle);
		}
	}

	HpGaugeBindings.Reset();
}

void UYSCombatHUDComponent::HandleMemberHpChanged(const FOnAttributeChangeData& Data, int32 GaugeIndex)
{
	RefreshHpGauge(GaugeIndex);
}

void UYSCombatHUDComponent::RefreshHpGauge(int32 GaugeIndex)
{
	if ( IsValid(HUDWidget) == false || HpGaugeBindings.IsValidIndex(GaugeIndex) == false )
	{
		return;
	}

	const TArray<UYSHpGaugeWidget*> Gauges = HUDWidget->GetSquadHpGauges();

	if ( Gauges.IsValidIndex(GaugeIndex) == false )
	{
		return;
	}

	// 쓰러져 폰이 없어진 대원은 ASC 도 없다. 0 으로 보인다.
	const UAbilitySystemComponent* ASC = HpGaugeBindings[GaugeIndex].ASC.Get();
	const float Hp = IsValid(ASC) ? ASC->GetNumericAttribute(UYSCharacterAttributeSetBase::GetHpAttribute()) : 0.f;
	const float MaxHp = IsValid(ASC) ? ASC->GetNumericAttribute(UYSCharacterAttributeSetBase::GetMaxHpAttribute()) : 0.f;
	Gauges[GaugeIndex]->SetHp(Hp, MaxHp);
}

void UYSCombatHUDComponent::UnbindTargetASC()
{
	if ( UAbilitySystemComponent* ASC = TargetASC.Get() )
	{
		ASC->GetGameplayAttributeValueChangeDelegate(UYSGroggyAttributeSet::GetGroggyAttribute()).Remove(GroggyChangedHandle);
		ASC->GetGameplayAttributeValueChangeDelegate(UYSGroggyAttributeSet::GetMaxGroggyAttribute()).Remove(MaxGroggyChangedHandle);

		if ( FGameplayEventMulticastDelegate* Broken = ASC->GenericGameplayEventCallbacks.Find(YSTags::Event_GroggyBroken) )
		{
			Broken->Remove(GroggyBrokenHandle);
		}
	}

	TargetASC.Reset();
	GroggyChangedHandle.Reset();
	MaxGroggyChangedHandle.Reset();
	GroggyBrokenHandle.Reset();
	bTargetBroken = false;
}

void UYSCombatHUDComponent::HandleGroggyChanged(const FOnAttributeChangeData& Data)
{
	const UAbilitySystemComponent* ASC = TargetASC.Get();

	if ( bTargetBroken && IsValid(ASC) && ASC->GetNumericAttribute(UYSGroggyAttributeSet::GetGroggyAttribute()) > 0.f )
	{
		bTargetBroken = false;
	}

	RefreshGauge();
}

void UYSCombatHUDComponent::HandleGroggyBroken(const FGameplayEventData* Payload)
{
	bTargetBroken = true;
	RefreshGauge();
}

void UYSCombatHUDComponent::RefreshGauge()
{
	if ( IsValid(HUDWidget) == false )
	{
		return;
	}

	UYSGroggyGaugeWidget* Gauge = HUDWidget->GetGroggyGauge();

	if ( IsValid(Gauge) == false )
	{
		return;
	}

	const UAbilitySystemComponent* ASC = TargetASC.Get();

	if ( IsValid(ASC) == false )
	{
		Gauge->SetGaugeState(EYSGroggyGaugeState::Hidden);
		return;
	}

	Gauge->SetGroggy(ASC->GetNumericAttribute(UYSGroggyAttributeSet::GetGroggyAttribute()), ASC->GetNumericAttribute(UYSGroggyAttributeSet::GetMaxGroggyAttribute()));
	Gauge->SetGaugeState(bTargetBroken ? EYSGroggyGaugeState::Broken : EYSGroggyGaugeState::Gauge);
}

void UYSCombatHUDComponent::UpdateSpecialPreviewTimer(bool bHasTarget)
{
	UWorld* World = GetWorld();

	if ( IsValid(World) == false )
	{
		return;
	}

	// 거리 · 방향 · 높이는 계속 변하는데 알림이 없어 주기로 본다. 우클릭 경로 조건은 모두 타겟을 보므로 타겟이 없으면 멈춘다.
	if ( bHasTarget == false )
	{
		World->GetTimerManager().ClearTimer(SpecialPreviewTimer);
		RefreshSpecialPreview();
		return;
	}

	if ( World->GetTimerManager().IsTimerActive(SpecialPreviewTimer) == false )
	{
		World->GetTimerManager().SetTimer(SpecialPreviewTimer, this, &UYSCombatHUDComponent::RefreshSpecialPreview, SpecialPreviewInterval, true);
	}

	RefreshSpecialPreview();
}

void UYSCombatHUDComponent::RefreshSpecialPreview()
{
	if ( IsValid(HUDWidget) == false )
	{
		return;
	}

	const UYSAbilityPlaybackBase* Node = FindSpecialPreview();
	const FName NodeName = IsValid(Node) ? Node->StateName : NAME_None;

	const FText SkillName = GetSpecialSkillName(Node);

	// 표시 이름은 노드마다 달라, 경로 이름이 같아도 글자가 다르면 다시 보인다.
	if ( bSpecialShown && NodeName == ShownSpecialNode && SkillName.EqualTo(ShownSpecialName) )
	{
		return;
	}

	bSpecialShown = true;
	ShownSpecialNode = NodeName;
	ShownSpecialName = SkillName;

	UE_LOG(LogTemp, Log, TEXT("[우클릭 미리 보기] 노드=%s 이름=%s"), *NodeName.ToString(), *SkillName.ToString());
	HUDWidget->SetSpecialSkill(SkillName, NodeName.IsNone() == false);
}

const UYSAbilityPlaybackBase* UYSCombatHUDComponent::FindSpecialPreview() const
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	UYSAbilitySystemComponent* ASC = Cast<UYSAbilitySystemComponent>(PawnASC.Get());
	UYSInputStateMachineComponent* InputStateMachine = PC != nullptr ? UYSInputStateMachineComponent::Get(PC->GetPawn()) : nullptr;

	if ( IsValid(ASC) == false || IsValid(InputStateMachine) == false || IsValid(InputStateMachine->CurrentInputState) == false )
	{
		return nullptr;
	}

	TArray<FGameplayTag> Intents;
	InputStateMachine->CurrentInputState->ResolveIntents(YSInputTags::InputSpecial, Intents);

	return ASC->GetActionJudge()->Preview(Intents);
}

UYSPopupWidget* UYSCombatHUDComponent::PushPopup(TSubclassOf<UYSPopupWidget> PopupClass, const UInputAction* OpenAction)
{
	UCommonActivatableWidgetStack* Stack = IsValid(HUDWidget) ? HUDWidget->GetPopupStack() : nullptr;

	if ( Stack == nullptr || PopupClass == nullptr )
	{
		UE_LOG(LogTemp, Warning, TEXT("[CombatHUD] 팝업 스택이 없거나 팝업 클래스가 비어 %s 을 열지 않았다."), *GetNameSafe(PopupClass));
		return nullptr;
	}

	// 같은 키를 두 번 눌러도 같은 팝업이 둘 쌓이지 않는다.
	if ( UYSPopupWidget* Shown = Cast<UYSPopupWidget>(Stack->GetActiveWidget()); Shown && Shown->GetClass() == PopupClass )
	{
		return Shown;
	}

	return Stack->AddWidget<UYSPopupWidget>(PopupClass, [OpenAction](UYSPopupWidget& Popup)
	{
		Popup.PrepareToOpen(OpenAction);
	});
}

void UYSCombatHUDComponent::HandleDisplayedPopupChanged(UCommonActivatableWidget* Shown)
{
	// 팝업마다 멈추고 풀면, 둘이 겹쳤다 위 팝업이 닫힐 때 아래 팝업이 열린 채 풀린다. 맨 위 팝업 한 곳에서 정한다.
	const UYSPopupWidget* Popup = Cast<UYSPopupWidget>(Shown);
	UGameplayStatics::SetGamePaused(this, Popup != nullptr && Popup->PausesGame());

	// 스택이 비면 CommonUI 는 입력 설정을 되돌리지 않는다. 게임 입력으로 돌린다.
	if ( Shown == nullptr && IsValid(HUDWidget) )
	{
		if ( UCommonUIActionRouterBase* Router = UCommonUIActionRouterBase::Get(*HUDWidget) )
		{
			Router->SetActiveUIInputConfig(FUIInputConfig(ECommonInputMode::Game, EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown));
		}
	}
}
