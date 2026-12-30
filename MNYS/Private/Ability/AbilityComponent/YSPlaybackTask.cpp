// Fill out your copyright notice in the Description page of Project Settings.


#include "Ability/AbilityComponent/YSPlaybackTask.h"

#include "Abilities/Tasks/AbilityTask.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Ability/YSGameplayAbility.h"
#include "Ability/YSActionJudge.h"
#include "Ability/AbilityComponent/YSAbilityPlayback.h"
#include "Ability/MontageSelector/YSMontageSelector.h"
#include "Ability/Task/YSAT_PlaySequence.h"
#include "YSAbilitySystemComponent.h"
#include "YSDeveloperSettings.h"
#include "Character/YSAnimInstance.h"
#include "Character/Components/YSCharacterMovementComponent.h"
#include "Character/Components/YSCombatTargetComponent.h"
#include "Data/YSAbilityDataAsset.h"
#include "Combat/YSSwitchEntryForm.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "GenericTeamAgentInterface.h"
#include "MotionWarpingComponent.h"
#include "TimerManager.h"
#include "YSBattleActor.h"
#include "Framework/YSGameModeBase.h"
#include "General/YSGameplayTag.h"
#include "Input/StateMachine/YSInputStateMachineComponent.h"
#include "Library/YSBlueprintFunctionLibrary.h"

#define LOCTEXT_NAMESPACE "YSPlaybackTask"

void UYSPlaybackTask::Start(UYSAbilityPlaybackBase* InOwnerNode)
{
	OwnerNode = InOwnerNode;
	RunningTasks.Reset();
	bRunning = true;
	bStartedWork = true;
	OnStart();
}

void UYSPlaybackTask::Stop()
{
	if ( bRunning == false )
	{
		return;
	}

	// 먼저 내려야 EndTask 도중 되돌아오는 콜백이 전환을 다시 요청하지 못한다.
	bRunning = false;

	for ( UAbilityTask* Task : RunningTasks )
	{
		// 스스로 끝난 Task 는 이미 가비지 표시라 IsValid 에서 걸러진다.
		if ( IsValid(Task) )
		{
			Task->EndTask();
		}
	}

	RunningTasks.Reset();
	OnStop();
}

bool UYSPlaybackTask::TryResolve(int32 OutputIndex)
{
	if ( bRunning == false || IsValid(OwnerNode) == false )
	{
		return false;
	}

	static const TArray<FYSPlaybackRoute> NoRoutes;
	const TArray<FYSPlaybackRoute>& Routes = OutputRoutes.IsValidIndex(OutputIndex) ? OutputRoutes[OutputIndex].Routes : NoRoutes;

	return OwnerNode->TryResolveRoutes(Routes);
}

void UYSPlaybackTask::Resolve(int32 OutputIndex)
{
	if ( bRunning == false || IsValid(OwnerNode) == false )
	{
		return;
	}

	// 경로가 전부 실패하면 체인을 끝낸다. 예전 HandleUnmatchedEvent 와 같은 결과다.
	if ( TryResolve(OutputIndex) == false )
	{
		OwnerNode->RequestTransition(INDEX_NONE);
	}
}

FText UYSPlaybackTask::GetOutputDisplayName(int32 OutputIndex) const
{
	return LOCTEXT("OutputCompleted", "완료");
}

void UYSPlaybackTask::ResetRoutes()
{
	OutputRoutes.Reset();
	OutputRoutes.SetNum(GetOutputCount());
}

void UYSPlaybackTask::AddRoute(int32 OutputIndex, const FYSPlaybackRoute& Route)
{
	if ( OutputIndex < 0 )
	{
		return;
	}

	if ( OutputRoutes.Num() <= OutputIndex )
	{
		OutputRoutes.SetNum(OutputIndex + 1);
	}

	OutputRoutes[OutputIndex].Routes.Add(Route);
}

UYSGameplayAbility* UYSPlaybackTask::GetOwningAbility() const
{
	return IsValid(OwnerNode) ? OwnerNode->GetCurrentPlaybackOwningAbility() : nullptr;
}

TSharedPtr<FYSPlaybackContext> UYSPlaybackTask::GetContext() const
{
	return IsValid(OwnerNode) ? OwnerNode->GetContext() : nullptr;
}

void UYSPlaybackTask_PlayMontage::ReleaseMotionWarp()
{
	const FYSMontageSelector* Selector = MontageSelector.GetPtr<FYSMontageSelector>();
	UYSGameplayAbility* Ability = GetOwningAbility();

	if ( Selector == nullptr || IsValid(Ability) == false )
	{
		return;
	}

	Selector->SetMotionWarp(Ability, false);
}

void UYSPlaybackTask_PlayMontage::OnStart()
{
	const FYSMontageSelector* Selector = MontageSelector.GetPtr<FYSMontageSelector>();
	UYSGameplayAbility* Ability = GetOwningAbility();

	UAnimMontage* Montage = ( Selector != nullptr && IsValid(Ability) ) ? Selector->SelectMontage(Ability) : nullptr;
	Montage = UYSTaggedMontageAsset::ReplaceMontage(IsValid(Ability) ? Ability->GetOwningActorFromActorInfo() : nullptr, Montage);
	bool bPlaying = false;

	if ( IsValid(Montage) )
	{
		// 끊긴 몽타주를 곧바로 다시 틀면 엔진이 구간 노티파이를 이미 켜진 것으로 보고 시작을 부르지 않는다 (연달아 맞을 때 막기 태그와 회피 창이 빠진다).
		if ( UYSAnimInstance* AnimInstance = UYSAnimInstance::GetAnimInstance(Ability->GetAvatarActorFromActorInfo()) )
		{
			AnimInstance->NotifyMontageRestart(Montage);
		}

		UAbilityTask_PlayMontageAndWait* Task = Track(UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(Ability, TEXT("PlayMontage"), Montage));

		if ( IsValid(Task) )
		{
			Task->OnCompleted.AddDynamic(this, &ThisClass::OnMontageFinished);
			Task->OnBlendOut.AddDynamic(this, &ThisClass::OnMontageFinished);
			Task->OnInterrupted.AddDynamic(this, &ThisClass::OnMontageInterrupted);
			Task->OnCancelled.AddDynamic(this, &ThisClass::OnMontageInterrupted);
			Task->ReadyForActivation();

			// 재생 실패는 Activate 안에서 동기로 OnCancelled 가 나가 노드가 이미 끝난다. 성공한 재생은 여기서 끝나지 않는다.
			bPlaying = IsRunning();
			if ( bPlaying )
			{
				UE_LOG(LogYSJudge, Log, TEXT("[몽타주] t=%.3f 시작 어빌리티=%s 몽타주=%s"), Ability->GetWorld()->GetTimeSeconds(), *GetNameSafe(Ability->GetClass()), *Montage->GetName());
			}
		}
	}

	if ( bPlaying == false )
	{
		MarkWorkNotStarted();

		// 몽타주가 없으면 완료 · 중단이 오지 않아, 같은 노드의 입력 대기가 창 없이 영원히 기다린다. 재생 실패와 같게 '중단'으로 넘긴다.
		if ( IsRunning() )
		{
			UE_LOG(LogTemp, Warning, TEXT("[Playback] %s: 노드 %d 의 몽타주를 재생하지 못했다(%s). '중단'으로 넘긴다."),
				*GetNameSafe(Ability), IsValid(Ability) ? Ability->GetCurrentPlaybackIndex() : INDEX_NONE,
				IsValid(Montage) ? *Montage->GetName() : TEXT("몽타주 없음"));
			Resolve(Output_Interrupted);
		}

		return;
	}

	// 재생 시작 중 동기로 취소돼 노드가 이미 멈췄으면 워프를 걸지 않는다. 푸는 쪽(OnStop)이 이미 지나갔다.
	if ( IsRunning() == false )
	{
		return;
	}

	FaceTargetForAttack(Ability);
	Selector->SetMotionWarp(Ability, true);
}

void UYSPlaybackTask_PlayMontage::FaceTargetForAttack(const UYSGameplayAbility* Ability) const
{
	AActor* Avatar = Ability->GetAvatarActorFromActorInfo();
	FRotator ToTarget;

	if ( IsValid(Avatar) == false || UYSBlueprintFunctionLibrary::GetAttackFacingRotation(Ability, ToTarget) == false )
	{
		return;
	}

	// 이동 컴포넌트가 없는 액터(분신)는 한 번에 돈다.
	UYSCharacterMovementComponent* Movement = UYSCharacterMovementComponent::Get(Avatar);

	if ( IsValid(Movement) == false )
	{
		Avatar->SetActorRotation(FRotator(0.f, ToTarget.Yaw, 0.f));
		return;
	}

	// 첫 판정이 열리기 전에 다 돌게 마감을 넘긴다. GetAttackFacingRotation 이 판정 있는 몽타주만 통과시킨다.
	const UAnimMontage* Montage = Ability->GetCurrentMontage();
	float FirstHitTime = 0.f;
	UYSBlueprintFunctionLibrary::FindFirstHitTime(Montage, FirstHitTime);

	const float FinishWithin = FirstHitTime / FMath::Max(Montage->RateScale, UE_KINDA_SMALL_NUMBER);
	Movement->RequestFaceYaw(ToTarget.Yaw, EYSFaceYawSource::AttackStart, FinishWithin);
}

void UYSPlaybackTask_PlayMontage::OnStop()
{
	ReleaseMotionWarp();

	const UYSGameplayAbility* Ability = GetOwningAbility();

	if ( UYSCharacterMovementComponent* Movement = UYSCharacterMovementComponent::Get(IsValid(Ability) ? Ability->GetAvatarActorFromActorInfo() : nullptr) )
	{
		Movement->StopAttackTurn();
	}
}

FText UYSPlaybackTask_PlayMontage::GetOutputDisplayName(int32 OutputIndex) const
{
	return ( OutputIndex == Output_Interrupted )
		? LOCTEXT("OutputInterrupted", "중단")
		: LOCTEXT("OutputCompleted", "완료");
}

void UYSPlaybackTask_PlayMontage::OnMontageFinished()
{
	LogMontageEnd(TEXT("끝"));
	Resolve(Output_Completed);
}

void UYSPlaybackTask_PlayMontage::OnMontageInterrupted()
{
	LogMontageEnd(TEXT("중단"));
	Resolve(Output_Interrupted);
}

void UYSPlaybackTask_PlayMontage::LogMontageEnd(const TCHAR* Kind) const
{
	const UYSGameplayAbility* Ability = GetOwningAbility();

	if ( IsValid(Ability) == false || IsRunning() == false )
	{
		return;
	}

	UE_LOG(LogYSJudge, Log, TEXT("[몽타주] t=%.3f %s 어빌리티=%s 노드=%d"), Ability->GetWorld()->GetTimeSeconds(), Kind, *GetNameSafe(Ability->GetClass()), Ability->GetCurrentPlaybackIndex());
}

void UYSPlaybackTask_PlaySequence::OnStart()
{
	UYSGameplayAbility* Ability = GetOwningAbility();
	const TSharedPtr<FYSPlaybackContext> Context = GetContext();

	if ( IsValid(Ability) == false || Context.IsValid() == false )
	{
		return;
	}

	UYSAT_PlaySequence* Task = Track(UYSAT_PlaySequence::CreatePlaySequenceTask(Ability, SequenceSettings, Context->Instigator, Context->Target));

	if ( IsValid(Task) == false )
	{
		return;
	}

	Task->OnSequenceFinishedDelegate.AddDynamic(this, &ThisClass::OnSequenceFinished);
	Task->OnSequenceInterruptedDelegate.AddDynamic(this, &ThisClass::OnSequenceInterrupted);
	Task->ReadyForActivation();

	// 시작 실패는 Activate 안에서 동기로 '중단'이 나가 노드가 이미 끝난다. 아무것도 안 한 어빌리티에 쿨다운이 걸리지 않게 한다.
	if ( IsRunning() == false )
	{
		MarkWorkNotStarted();
	}
}

FText UYSPlaybackTask_PlaySequence::GetOutputDisplayName(int32 OutputIndex) const
{
	return ( OutputIndex == Output_Interrupted )
		? LOCTEXT("OutputInterrupted", "중단")
		: LOCTEXT("OutputCompleted", "완료");
}

void UYSPlaybackTask_PlaySequence::OnSequenceFinished()
{
	Resolve(Output_Completed);
}

void UYSPlaybackTask_PlaySequence::OnSequenceInterrupted()
{
	Resolve(Output_Interrupted);
}

void UYSPlaybackTask_WaitInput::OnStart()
{
	bInputReceived = false;
	LateInputEndTime = -1.f;
}

void UYSPlaybackTask_WaitEvent::OnStart()
{
	UAbilityTask_WaitGameplayEvent* Task = Track(UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(GetOwningAbility(), EventTag, nullptr, false));
	
	if ( IsValid(Task) )
	{
		Task->EventReceived.AddDynamic(this, &ThisClass::OnEventReceived);
		Task->ReadyForActivation();
	}
}

FText UYSPlaybackTask_WaitEvent::GetOutputDisplayName(int32 OutputIndex) const
{
	return LOCTEXT("OutputEvent", "이벤트");
}

void UYSPlaybackTask_WaitEvent::OnEventReceived(FGameplayEventData Payload)
{
	Resolve();
}

FText UYSPlaybackTask_WaitInput::GetOutputDisplayName(int32 OutputIndex) const
{
	return LOCTEXT("OutputInput", "입력");
}

bool UYSPlaybackTask_WaitInput::AcceptsInput(const FGameplayTag& InInputTag, EYSInputPhase InInputPhase) const
{
	return InputTag.IsValid() && InInputTag == InputTag && InInputPhase == InputPhase;
}

bool UYSPlaybackTask_WaitInput::HandleInput(const FGameplayTag& InInputTag, EYSInputPhase InInputPhase)
{
	if ( AcceptsInput(InInputTag, InInputPhase) == false )
	{
		return false;
	}

	// 경로가 전부 실패하면 false — 노드가 다음 Task 에 기회를 준다.
	if ( bWaitInputWindowClose == false )
	{
		return TryResolve();
	}

	if ( IsInLateInput() )
	{
		return ResolveLateInput();
	}

	// 한 창에서는 한 번만 받는다. 뒤 누름은 선입력으로 남아 다음 노드의 창이 쓴다.
	if ( bInputReceived )
	{
		return false;
	}

	bInputReceived = true;

	// 이 창은 입력을 받았다. 앞 닫힘의 늦은 구간이 이 창이 닫힌 뒤까지 남지 않게 한다.
	LateInputEndTime = -1.f;

	// 경로 조건은 창이 닫힐 때 기록을 본다. 창 앞쪽에 받은 입력이 그 전에 만료되지 않게 붙잡는다.
	const TSharedPtr<FYSPlaybackContext> Context = GetContext();
	UYSInputStateMachineComponent* InputStateMachine = Context.IsValid() ? UYSInputStateMachineComponent::Get(Context->Instigator) : nullptr;

	if ( IsValid(InputStateMachine) )
	{
		InputStateMachine->KeepInputHistory(InputTag, InputPhase, this);
		KeptInputOwner = InputStateMachine;
	}

	return true;
}

bool UYSPlaybackTask_WaitInput::IsInLateInput() const
{
	if ( LateInputEndTime < 0.f || IsInputWindowOpen() )
	{
		return false;
	}

	return GetWorldTime() <= LateInputEndTime;
}

void UYSPlaybackTask_WaitInput::StartLateInput()
{
	if ( LateInputTime <= 0.f )
	{
		return;
	}

	LateInputEndTime = GetWorldTime() + LateInputTime;
	UE_LOG(LogYSJudge, Log, TEXT("[입력 창] t=%.3f 닫힘 입력 없음 늦은 입력 %.2f초까지"), GetWorldTime(), LateInputTime);
}

bool UYSPlaybackTask_WaitInput::ResolveLateInput()
{
	// 경로가 체인을 끝내면 어빌리티가 컨텍스트를 놓는다. 되돌릴 때까지 붙잡아 둔다.
	const TSharedPtr<FYSPlaybackContext> Context = GetContext();

	if ( Context.IsValid() == false )
	{
		return false;
	}

	// 누르는 순간 경로를 보므로 쥠 조건이 늘 참이 된다. 창이 닫힐 때 보는 평소 흐름과 맞추려고 짧게 누름으로 본다.
	TGuardValue<bool> TapOnlyGuard(Context->bTapOnly, true);

	const bool bResolved = TryResolve();
	UE_LOG(LogYSJudge, Log, TEXT("[입력 창] t=%.3f 늦은 입력 경로=%s"), GetWorldTime(), bResolved ? TEXT("탐") : TEXT("못 탐"));
	return bResolved;
}

bool UYSPlaybackTask_WaitInput::IsInputWindowOpen() const
{
	const TSharedPtr<FYSPlaybackContext> Context = GetContext();
	const UYSAbilitySystemComponent* ASC = Context.IsValid() ? UYSAbilitySystemComponent::Get(Context->Instigator) : nullptr;

	if ( IsValid(ASC) == false )
	{
		return false;
	}

	return ASC->GetExplicitTagCount(YSTags::AcceptAbilityInput) > 0;
}

float UYSPlaybackTask_WaitInput::GetWorldTime() const
{
	const UYSGameplayAbility* Ability = GetOwningAbility();
	const UWorld* World = IsValid(Ability) ? Ability->GetWorld() : nullptr;

	return IsValid(World) ? World->GetTimeSeconds() : 0.f;
}

bool UYSPlaybackTask_WaitInput::HandleInputWindowClosed()
{
	if ( bWaitInputWindowClose == false )
	{
		return false;
	}

	if ( InputTag.IsValid() && bInputReceived == false )
	{
		StartLateInput();
		return false;
	}

	// 유지 경로로 끝나면 이 Task 는 계속 대기한다. 다음 창은 새 입력을 받아야 한다.
	bInputReceived = false;

	const bool bResolved = TryResolve();
	UE_LOG(LogYSJudge, Log, TEXT("[입력 창] 닫힘 입력 대기 경로=%s"), bResolved ? TEXT("탐") : TEXT("못 탐"));
	ReleaseKeptInput();
	return bResolved;
}

void UYSPlaybackTask_WaitInput::OnStop()
{
	ReleaseKeptInput();
	LateInputEndTime = -1.f;
}

void UYSPlaybackTask_WaitInput::ReleaseKeptInput()
{
	if ( UYSInputStateMachineComponent* InputStateMachine = KeptInputOwner.Get() )
	{
		InputStateMachine->ReleaseInputHistory(this);
	}

	KeptInputOwner.Reset();
}

void UYSPlaybackTask_WaitDelay::OnStart()
{
	UYSGameplayAbility* Ability = GetOwningAbility();

	if ( IsValid(Ability) == false )
	{
		return;
	}

	UAbilityTask_WaitDelay* Task = Track(UAbilityTask_WaitDelay::WaitDelay(Ability, DelayTime));

	if ( IsValid(Task) )
	{
		Task->OnFinish.AddDynamic(this, &ThisClass::OnDelayFinished);
		Task->ReadyForActivation();
	}
}

void UYSPlaybackTask_WaitDelay::OnDelayFinished()
{
	Resolve();
}

FText UYSPlaybackTask_Branch::GetOutputDisplayName(int32 OutputIndex) const
{
	return LOCTEXT("OutputBranch", "분기");
}

void UYSPlaybackTask_Branch::OnStart()
{
	// 고르기만 한다. 실제 일은 고른 노드가 한다.
	MarkWorkNotStarted();
	Resolve();
}

void UYSPlaybackTask_SwitchEntry::OnStart()
{
	SelectedForm = NAME_None;
	bSelected = false;
	bWarpSet = false;

	UAbilityTask_WaitDelay* Task = Track(UAbilityTask_WaitDelay::WaitDelay(GetOwningAbility(), GetDefault<UYSDeveloperSettings>()->SwitchEntryInputWindowLimit));

	if ( IsValid(Task) )
	{
		Task->OnFinish.AddDynamic(this, &ThisClass::OnWindowTimedOut);
		Task->ReadyForActivation();
	}
}

void UYSPlaybackTask_SwitchEntry::OnStop()
{
	ReleaseMotionWarp();
}

FText UYSPlaybackTask_SwitchEntry::GetOutputDisplayName(int32 OutputIndex) const
{
	return LOCTEXT("OutputSwitchEntryHit", "판정");
}

bool UYSPlaybackTask_SwitchEntry::HandleInput(const FGameplayTag& InInputTag, EYSInputPhase InInputPhase)
{
	if ( bSelected || InInputPhase != EYSInputPhase::Pressed )
	{
		return false;
	}

	const FName RowName = GetDefault<UYSDeveloperSettings>()->FindSwitchEntryFormName(InInputTag);

	if ( RowName.IsNone() )
	{
		return false;
	}

	SelectForm(RowName);
	return true;
}

bool UYSPlaybackTask_SwitchEntry::HandleInputWindowClosed()
{
	if ( bSelected )
	{
		return false;
	}

	SelectForm(GetDefault<UYSDeveloperSettings>()->FindSwitchEntryFormName(FGameplayTag()));
	return true;
}

void UYSPlaybackTask_SwitchEntry::OnWindowTimedOut()
{
	HandleInputWindowClosed();
}

void UYSPlaybackTask_SwitchEntry::SelectForm(FName RowName)
{
	bSelected = true;

	const TSharedPtr<FYSPlaybackContext> Context = GetContext();
	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();

	if ( Context.IsValid() == false )
	{
		return;
	}

	AActor* Instigator = Context->Instigator;
	AActor* Target = FindCombatTarget(Instigator);

	// 조건을 못 채우면 대체 형으로. 표가 서로를 가리켜도 돌지 않게 횟수를 막는다.
	const FYSSwitchEntryForm* Form = Settings->FindSwitchEntryForm(RowName);

	for ( int32 Depth = 0; Form != nullptr && Form->CanUse(Instigator, Target) == false; ++Depth )
	{
		RowName = Depth < 4 ? Form->FallbackForm : NAME_None;
		Form = Settings->FindSwitchEntryForm(RowName);
	}

	if ( Form == nullptr )
	{
		UE_LOG(LogTemp, Warning, TEXT("[SwitchEntry] 쓸 수 있는 진입기 형이 없다 (%s)."), *RowName.ToString());
		return;
	}

	SelectedForm = RowName;
	Context->Target = Target;

	Form->SetWarp(Instigator, Target);
	bWarpSet = true;

	if ( Form->HitDelay <= 0.f )
	{
		ExecuteHit();
		return;
	}

	UAbilityTask_WaitDelay* Task = Track(UAbilityTask_WaitDelay::WaitDelay(GetOwningAbility(), Form->HitDelay));

	if ( IsValid(Task) )
	{
		Task->OnFinish.AddDynamic(this, &ThisClass::OnHitDelayFinished);
		Task->ReadyForActivation();
	}
}

void UYSPlaybackTask_SwitchEntry::OnHitDelayFinished()
{
	ExecuteHit();
}

void UYSPlaybackTask_SwitchEntry::ExecuteHit()
{
	const FYSSwitchEntryForm* Form = GetDefault<UYSDeveloperSettings>()->FindSwitchEntryForm(SelectedForm);
	const TSharedPtr<FYSPlaybackContext> Context = GetContext();

	if ( Form == nullptr || Context.IsValid() == false )
	{
		return;
	}

	TArray<AActor*> Targets;
	Form->CollectTargets(Context->Instigator, Context->Target, Targets);
	Form->ApplyToTargets(Context->Instigator, Targets);

	// 경로가 없으면 전환하지 않는다. 노드는 몽타주가 끝낸다.
	TryResolve();
}

void UYSPlaybackTask_SwitchEntry::ReleaseMotionWarp()
{
	if ( bWarpSet == false )
	{
		return;
	}

	bWarpSet = false;

	const TSharedPtr<FYSPlaybackContext> Context = GetContext();

	if ( const FYSSwitchEntryForm* Form = GetDefault<UYSDeveloperSettings>()->FindSwitchEntryForm(SelectedForm) )
	{
		Form->ReleaseWarp(Context.IsValid() ? Context->Instigator.Get() : nullptr);
	}
}

AActor* UYSPlaybackTask_SwitchEntry::FindCombatTarget(const AActor* Instigator) const
{
	const UYSCombatTargetComponent* CombatTarget = UYSCombatTargetComponent::Get(Instigator);

	return IsValid(CombatTarget) ? CombatTarget->GetCurrentTarget() : nullptr;
}

#undef LOCTEXT_NAMESPACE
