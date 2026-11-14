// Fill out your copyright notice in the Description page of Project Settings.


#include "Ability/YSActionJudge.h"

#include "TimerManager.h"
#include "YSAbilitySystemComponent.h"
#include "YSDeveloperSettings.h"
#include "Ability/YSGameplayAbility.h"
#include "Ability/AbilityComponent/YSAbilityPlayback.h"
#include "Character/Components/YSCharacterMovementComponent.h"
#include "General/YSGameplayTag.h"
#include "Input/StateMachine/YSInputStateMachineComponent.h"
#include "Input/StateMachine/YSInputStates.h"

DEFINE_LOG_CATEGORY(LogYSJudge);

UYSAbilitySystemComponent* UYSActionJudge::GetOwnerASC() const
{
	return GetTypedOuter<UYSAbilitySystemComponent>();
}

bool UYSActionJudge::Judge(const FGameplayTag& InputTag, const TArray<FGameplayTag>& Intents, EYSInputPhase InputPhase, bool bBuffered)
{
	if ( Intents.Num() == 0 || IsValid(GetOwnerASC()) == false )
	{
		return false;
	}

	// 켜진 어빌리티는 태그가 아니라 자기 플레이백 그래프로 판정하므로 세부 의도 한 번이면 된다.
	if ( UYSGameplayAbility* Active = JudgeActive(Intents[0], InputPhase) )
	{
		LogJudge(Intents[0], InputPhase, TEXT("①"), Active, bBuffered);
		return true;
	}

	// 새 어빌리티는 누름으로만 켠다. 뗌 · 취소로 켜면 누른 키를 떼는 순간 다른 기술이 나간다.
	if ( InputPhase != EYSInputPhase::Pressed )
	{
		LogJudge(Intents[0], InputPhase, TEXT("③"), nullptr, bBuffered);
		return false;
	}

	if ( UGameplayAbility* Started = JudgeStart(InputTag, Intents) )
	{
		LogJudge(Intents[0], InputPhase, TEXT("②"), Started, bBuffered);
		return true;
	}

	LogJudge(Intents[0], InputPhase, TEXT("③"), nullptr, bBuffered);
	return false;
}

UYSGameplayAbility* UYSActionJudge::JudgeActive(const FGameplayTag& Intent, EYSInputPhase InputPhase) const
{
	UYSAbilitySystemComponent* ASC = GetOwnerASC();
	const bool bWindowOpen = ASC->GetExplicitTagCount(YSTags::AcceptAbilityInput) > 0;

	for ( const FGameplayAbilitySpecHandle& AbilitySpecHandle : ASC->AbilitySpecHandles )
	{
		const FGameplayAbilitySpec* AbilitySpec = ASC->FindAbilitySpecFromHandle(AbilitySpecHandle);

		if ( AbilitySpec == nullptr || AbilitySpec->IsActive() == false )
		{
			continue;
		}

		UYSGameplayAbility* Ability = Cast<UYSGameplayAbility>(AbilitySpec->GetPrimaryInstance());

		if ( IsValid(Ability) == false || Ability->IsActive() == false )
		{
			continue;
		}

		// 창이 닫혀 있으면 늦은 입력 구간인 노드만 묻는다.
		const UYSAbilityPlaybackBase* Playback = Ability->GetCurrentPlayback();

		if ( bWindowOpen == false && ( IsValid(Playback) == false || Playback->IsInLateInput() == false ) )
		{
			continue;
		}

		if ( Ability->TryTransition(Intent, InputPhase) )
		{
			return Ability;
		}
	}

	return nullptr;
}

UGameplayAbility* UYSActionJudge::JudgeStart(const FGameplayTag& InputTag, const TArray<FGameplayTag>& Intents)
{
	UYSAbilitySystemComponent* ASC = GetOwnerASC();

	const UYSCharacterMovementComponent* Movement = UYSCharacterMovementComponent::Get(ASC->GetOwner());
	const bool bAirborne = IsValid(Movement) && Movement->IsFalling();

	// 세부 → 대분류 순. 먼저 맞는 하나만 켠다.
	for ( const FGameplayTag& Intent : Intents )
	{
		for ( const FGameplayAbilitySpecHandle& AbilitySpecHandle : ASC->AbilitySpecHandles )
		{
			FGameplayAbilitySpec* AbilitySpec = ASC->FindAbilitySpecFromHandle(AbilitySpecHandle);

			if ( AbilitySpec == nullptr || AbilitySpec->Ability == nullptr || AbilitySpec->IsActive() )
				continue;

			if ( AbilitySpec->GetDynamicSpecSourceTags().HasTagExact(Intent) == false )
				continue;

			if ( bAirborne && ASC->AirUsedHandles.Contains(AbilitySpecHandle) )
				continue;

			// 이전 어빌리티가 켜진 채로 시작 조건을 본다. 끊은 뒤에 보면 이전 어빌리티가 막던 발동이 새어 나간다.
			const UGameplayAbility* Source = AbilitySpec->GetPrimaryInstance() ? AbilitySpec->GetPrimaryInstance() : AbilitySpec->Ability.Get();

			// 어빌리티의 쿨 검사가 '기록으로 켬'을 묻기 때문에 시작 조건보다 먼저 표시한다.
			PendingResumeHandle = FindResume(AbilitySpecHandle) ? AbilitySpecHandle : FGameplayAbilitySpecHandle();
			PendingInputTag = InputTag;
			PendingInputPhase = EYSInputPhase::Pressed;

			if ( Source->CanActivateAbility(AbilitySpecHandle, ASC->AbilityActorInfo.Get()) == false )
			{
				PendingResumeHandle = FGameplayAbilitySpecHandle();
				continue;
			}

			CutAnimatingAbility();

			// 켜는 도중에 끝나도 남김이 키를 읽도록 켜기 전에 적는다.
			StartInputs.Add(AbilitySpecHandle, InputTag);

			const bool bActivated = ASC->TryActivateAbility(AbilitySpecHandle);

			PendingResumeHandle = FGameplayAbilitySpecHandle();

			if ( bActivated )
			{
				return AbilitySpec->GetPrimaryInstance() ? AbilitySpec->GetPrimaryInstance() : AbilitySpec->Ability.Get();
			}

			StartInputs.Remove(AbilitySpecHandle);

			UE_LOG(LogYSJudge, Warning, TEXT("[판정] %s 시작 조건은 맞았는데 발동하지 못했다."), *GetNameSafe(AbilitySpec->Ability));
		}
	}

	return nullptr;
}

bool UYSActionJudge::CanHandOff(const UYSGameplayAbility* From, TSubclassOf<UYSGameplayAbility> To, AActor* Target) const
{
	UYSAbilitySystemComponent* ASC = GetOwnerASC();

	if ( IsValid(ASC) == false || IsValid(From) == false || To == nullptr )
	{
		return false;
	}

	// 넘기기는 켜진 어빌리티의 경로에서만 일어난다. 이미 끝난 어빌리티에서 넘기면 끊을 것 없이 새로 켜는 것이 된다.
	if ( From->IsActive() == false )
	{
		return false;
	}

	const FGameplayAbilitySpec* AbilitySpec = ASC->FindAbilitySpecFromClass(To);

	if ( AbilitySpec == nullptr || AbilitySpec->IsActive() )
	{
		return false;
	}

	// ② 의 공중 사용 제한과 같은 기준이다. 빠지면 공중에서 이미 쓴 어빌리티가 넘기기로 다시 켜진다.
	const UYSCharacterMovementComponent* Movement = UYSCharacterMovementComponent::Get(ASC->GetOwner());
	const bool bAirborne = IsValid(Movement) && Movement->IsFalling();

	if ( bAirborne && ASC->AirUsedHandles.Contains(AbilitySpec->Handle) )
	{
		return false;
	}

	UYSGameplayAbility* Instance = Cast<UYSGameplayAbility>(AbilitySpec->GetPrimaryInstance());
	const UYSGameplayAbility* Source = IsValid(Instance) ? Instance : Cast<UYSGameplayAbility>(AbilitySpec->Ability.Get());

	if ( IsValid(Source) == false || Source->CanActivateAbility(AbilitySpec->Handle, ASC->AbilityActorInfo.Get()) == false )
	{
		return false;
	}

	// 첫 노드 조건이 어빌리티의 ASC 를 읽을 수 있게 인스턴스가 있으면 주인으로 넣는다.
	const TSharedPtr<FYSPlaybackContext> Context = MakeShared<FYSPlaybackContext>();
	Context->OwnerAbility = Instance;
	Context->Instigator = ASC->GetAvatarActor();
	Context->Target = Target;

	return Source->CanStartPlayback(Context);
}

bool UYSActionJudge::HandOff(UYSGameplayAbility* From, TSubclassOf<UYSGameplayAbility> To)
{
	UYSAbilitySystemComponent* ASC = GetOwnerASC();

	if ( IsValid(ASC) == false || IsValid(From) == false || To == nullptr )
	{
		return false;
	}

	const FGameplayAbilitySpec* AbilitySpec = ASC->FindAbilitySpecFromClass(To);

	if ( AbilitySpec == nullptr )
	{
		return false;
	}

	// 끊으면 스펙 목록이 바뀔 수 있어 핸들만 들고 간다.
	const FGameplayAbilitySpecHandle Handle = AbilitySpec->Handle;

	UE_LOG(LogYSJudge, Log, TEXT("[판정] t=%.3f 넘김 어빌리티=%s 노드=%d → %s"), GetNow(), *GetNameSafe(From->GetClass()), From->GetCurrentPlaybackIndex(), *GetNameSafe(To.Get()));

	// ② 의 끊기와 같은 길이라 이어하기 기록도 같게 남는다. 남기지 않으려면 이 줄을 체인 끝으로 바꾼다.
	CutAbility(From);

	if ( ASC->TryActivateAbility(Handle) )
	{
		return true;
	}

	UE_LOG(LogYSJudge, Warning, TEXT("[판정] %s 로 넘기려고 끊었는데 발동하지 못했다."), *GetNameSafe(To.Get()));
	return false;
}

void UYSActionJudge::CutAnimatingAbility()
{
	CutAbility(GetOwnerASC()->GetAnimatingAbility());
}

void UYSActionJudge::CutAbility(UGameplayAbility* Previous)
{
	UYSAbilitySystemComponent* ASC = GetOwnerASC();

	if ( IsValid(Previous) == false || Previous->IsActive() == false )
	{
		return;
	}

	LastCutAbility = Previous;

	UE_LOG(LogYSJudge, Log, TEXT("[판정] t=%.3f 끊음 어빌리티=%s"), ASC->GetWorld()->GetTimeSeconds(), *GetNameSafe(Previous->GetClass()));

	CutHandles.Add(Previous->GetCurrentAbilitySpecHandle());

	const UYSGameplayAbility* CutAbility = Cast<UYSGameplayAbility>(Previous);

	if ( IsValid(CutAbility) && CutAbility->IsBeforeHitEnd() )
	{
		CutBeforeHitHandles.Add(Previous->GetCurrentAbilitySpecHandle());
	}

	// 몽타주에 밀려 끝나던 것과 같게 '체인 끝'으로 닫는다. 취소로 닫으면 남은 공격 액터까지 거둔다.
	if ( UYSGameplayAbility* YSAbility = Cast<UYSGameplayAbility>(Previous) )
	{
		YSAbility->NotifyPlaybackChainFinished();
		return;
	}

	ASC->CancelAbility(Previous);
}

void UYSActionJudge::HandleInputWindowClosed()
{
	UYSAbilitySystemComponent* ASC = GetOwnerASC();

	if ( IsValid(ASC) == false )
	{
		return;
	}

	// 알림을 받은 노드가 체인을 끝내면 스펙 목록이 바뀐다. 먼저 모아 두고 돈다.
	TArray<TWeakObjectPtr<UYSGameplayAbility>> ActiveAbilities;

	for ( const FGameplayAbilitySpecHandle& AbilitySpecHandle : ASC->AbilitySpecHandles )
	{
		const FGameplayAbilitySpec* AbilitySpec = ASC->FindAbilitySpecFromHandle(AbilitySpecHandle);
		UYSGameplayAbility* Ability = AbilitySpec ? Cast<UYSGameplayAbility>(AbilitySpec->GetPrimaryInstance()) : nullptr;

		if ( IsValid(Ability) && Ability->IsActive() )
		{
			ActiveAbilities.Add(Ability);
		}
	}

	for ( const TWeakObjectPtr<UYSGameplayAbility>& WeakAbility : ActiveAbilities )
	{
		UYSGameplayAbility* Ability = WeakAbility.Get();
		UYSAbilityPlaybackBase* Playback = IsValid(Ability) && Ability->IsActive() ? Ability->GetCurrentPlayback() : nullptr;

		if ( IsValid(Playback) )
		{
			Playback->HandleInputWindowClosed();
		}
	}
}

void UYSActionJudge::HandleInputWindowOpened(UGameplayAbility* Ability)
{
	const UYSGameplayAbility* YSAbility = Cast<UYSGameplayAbility>(Ability);

	if ( IsValid(YSAbility) == false || YSAbility->IsActive() == false )
	{
		return;
	}

	const FGameplayAbilitySpecHandle Handle = YSAbility->GetCurrentAbilitySpecHandle();
	const int32 NodeIndex = YSAbility->GetCurrentPlaybackIndex();
	const int32* OldNode = WindowNodes.Find(Handle);

	// 같은 노드에서 창이 다시 열리면 앞 노드를 그대로 둔다.
	if ( OldNode != nullptr && *OldNode != NodeIndex )
	{
		PrevWindowNodes.Add(Handle, *OldNode);
	}

	WindowNodes.Add(Handle, NodeIndex);
}

void UYSActionJudge::HandleAbilityActivated(const FGameplayAbilitySpecHandle& Handle, UGameplayAbility* Ability)
{
	StopGraceClocks();
	WindowNodes.Remove(Handle);
	PrevWindowNodes.Remove(Handle);

	const UYSGameplayAbility* YSAbility = Cast<UYSGameplayAbility>(Ability);

	if ( IsValid(YSAbility) && YSAbility->bClearResumes )
	{
		ClearResumes(*FString::Printf(TEXT("발동 %s"), *GetNameSafe(YSAbility->GetClass())));
	}
}

void UYSActionJudge::HandleAbilityEnded(const FGameplayAbilitySpecHandle& Handle, UGameplayAbility* Ability, bool bWasCancelled)
{
	// 자리는 창 노드에서 읽으므로 창 노드를 지우기 전에 남긴다.
	LeaveResume(Handle, Ability, bWasCancelled);
	WindowNodes.Remove(Handle);
	PrevWindowNodes.Remove(Handle);
	StartInputs.Remove(Handle);

	// 끼어든 어빌리티가 모두 끝난 뒤부터 센다. 그 사이에 다른 어빌리티가 켜지면 멈췄다가 다시 처음부터 센다.
	if ( HasActiveAbility() == false )
	{
		StartGraceClocks();
	}
}

bool UYSActionJudge::TryResume(UYSGameplayAbility* Ability)
{
	UYSAbilitySystemComponent* ASC = GetOwnerASC();

	if ( IsValid(Ability) == false || IsValid(ASC) == false || PendingResumeHandle.IsValid() == false || Ability->GetCurrentAbilitySpecHandle() != PendingResumeHandle )
	{
		return false;
	}

	const FGameplayAbilitySpecHandle Handle = PendingResumeHandle;
	const FResumePoint* Point = FindResume(Handle);

	// ② 가 표시한 뒤 이 발동의 알림이 기록을 지웠다. 쿨을 건너뛰고 켰으니 갈 경로 없음과 같다.
	if ( Point == nullptr )
	{
		return FailResume(Ability, Handle, PendingInputTag, FGameplayTag());
	}

	const int32 NodeIndex = Point->NodeIndex;
	const TCHAR* Cause = Point->Cause;

	FGameplayTag Intent;

	if ( ResolveResumeIntent(Ability, PendingInputTag, Intent) == false )
	{
		return FailResume(Ability, Handle, PendingInputTag, Intent);
	}

	UYSInputStateMachineComponent* InputStateMachine = UYSInputStateMachineComponent::Get(ASC->GetOwner());

	if ( IsValid(InputStateMachine) == false )
	{
		return FailResume(Ability, Handle, PendingInputTag, Intent);
	}

	InputStateMachine->RecordInputHistory(Intent, PendingInputPhase);

	// 이어 쓴 노드를 창이 열렸던 노드로 친다. 다음 노드의 창이 열리기 전에 또 끊기면 이 노드부터 다시 간다.
	WindowNodes.Add(Handle, NodeIndex);

	if ( Ability->ResumePlayback(NodeIndex, Intent, PendingInputPhase) == false )
	{
		WindowNodes.Remove(Handle);
		InputStateMachine->ConsumeInputHistory(Intent, PendingInputPhase);
		return FailResume(Ability, Handle, PendingInputTag, Intent);
	}

	UE_LOG(LogYSJudge, Log, TEXT("[이어하기] t=%.3f 씀 어빌리티=%s 노드=%d → 노드=%d 쿨 남음=%.2f 까닭=%s"),
		GetNow(), *GetNameSafe(Ability->GetClass()), NodeIndex, Ability->IsActive() ? Ability->GetCurrentPlaybackIndex() : INDEX_NONE, ASC->GetRemaining(Ability->GetClass()), Cause);

	RemoveResume(Handle, nullptr);
	return true;
}

bool UYSActionJudge::ResolveResumeIntent(const UYSGameplayAbility* Ability, const FGameplayTag& InputTag, FGameplayTag& OutIntent) const
{
	const UYSAbilitySystemComponent* ASC = GetOwnerASC();

	if ( IsValid(Ability) == false || IsValid(ASC) == false )
	{
		return false;
	}

	UYSInputStateMachineComponent* InputStateMachine = UYSInputStateMachineComponent::Get(ASC->GetOwner());

	if ( IsValid(InputStateMachine) == false )
	{
		return false;
	}

	// 경로 조건은 이 어빌리티의 입력 상태 의도로 기록을 본다. ② 의 의도는 바닥 상태로 푼 것이라 다시 푼다.
	UYSInputStates* State = InputStateMachine->CurrentInputState.Get();

	if ( Ability->InputState.IsNone() == false )
	{
		State = InputStateMachine->FindState(Ability->InputState);
	}

	if ( IsValid(State) == false )
	{
		return false;
	}

	TArray<FGameplayTag> Intents;
	State->ResolveIntents(InputTag, Intents);

	if ( Intents.Num() == 0 )
	{
		return false;
	}

	OutIntent = Intents[0];
	return true;
}

FString UYSActionJudge::DescribeResumeInput(UYSGameplayAbility* Ability, int32 NodeIndex, const FGameplayTag& InputTag, const FGameplayTag& Intent) const
{
	const UYSAbilityPlaybackBase* Playback = nullptr;

	if ( IsValid(Ability) )
	{
		Playback = Ability->GetPlaybackNode(NodeIndex);
	}

	FGameplayTagContainer WaitedInputs;

	if ( IsValid(Playback) )
	{
		Playback->HasResumeRoute(Intent, EYSInputPhase::Pressed, &WaitedInputs);
	}

	FString Received = FString::Printf(TEXT("없음(입력 태그=%s)"), *InputTag.ToString());

	if ( Intent.IsValid() )
	{
		Received = Intent.ToString();
	}

	FString Waited = TEXT("없음");

	if ( WaitedInputs.IsEmpty() == false )
	{
		Waited = WaitedInputs.ToStringSimple();
	}

	return FString::Printf(TEXT("받은 태그=%s 기다린 태그=%s"), *Received, *Waited);
}

bool UYSActionJudge::FailResume(UYSGameplayAbility* Ability, const FGameplayAbilitySpecHandle& Handle, const FGameplayTag& InputTag, const FGameplayTag& Intent)
{
	const FResumePoint* Point = Resumes.Find(Handle);

	if ( Point != nullptr )
	{
		RemoveResume(Handle, *FString::Printf(TEXT("갈 경로 없음 %s"), *DescribeResumeInput(Ability, Point->NodeIndex, InputTag, Intent)));
	}

	const UYSAbilitySystemComponent* ASC = GetOwnerASC();

	if ( ASC->IsOnCooldown(Ability->GetClass()) == false )
	{
		return false;
	}

	// 쿨을 건너뛰고 켠 발동이다. 처음부터 틀면 쿨 중 공짜 발동이 된다.
	UE_LOG(LogYSJudge, Log, TEXT("[이어하기] t=%.3f 끝냄 어빌리티=%s 쿨 남음=%.2f 이유=쿨 중 갈 경로 없음"), GetNow(), *GetNameSafe(Ability->GetClass()), ASC->GetRemaining(Ability->GetClass()));
	Ability->NotifyPlaybackChainFinished();
	return true;
}

void UYSActionJudge::LeaveResume(const FGameplayAbilitySpecHandle& Handle, UGameplayAbility* Ability, bool bWasCancelled)
{
	const bool bCut = CutHandles.Remove(Handle) > 0;
	const bool bBeforeHit = CutBeforeHitHandles.Remove(Handle) > 0;
	UYSGameplayAbility* YSAbility = Cast<UYSGameplayAbility>(Ability);
	const int32* WindowNode = WindowNodes.Find(Handle);

	// 취소(피격 등)로 꺼졌거나 이번 발동에서 창이 한 번도 안 열렸으면 돌아올 자리가 없다.
	if ( bWasCancelled || IsValid(YSAbility) == false || YSAbility->ResumeRule.bResume == false || WindowNode == nullptr )
	{
		return;
	}

	FResumePoint NewPoint;
	NewPoint.Ability = Ability;
	NewPoint.NodeIndex = *WindowNode;
	NewPoint.bCommitted = YSAbility->HasCommitted();

	if ( bCut )
	{
		NewPoint.Expiry = EResumeExpiry::IdleTime;
		NewPoint.GraceTime = YSAbility->ResumeRule.GraceTime > 0.f ? YSAbility->ResumeRule.GraceTime : GetDefault<UYSDeveloperSettings>()->ResumeGraceTime;
		NewPoint.Cause = TEXT("중단");
	}
	// 창 노드를 지나 다음 단까지 끝낸 발동은 돌아갈 자리가 없다. 남기면 쿨 중에 지난 단을 거듭 쓴다.
	else if ( GetOwnerASC()->IsOnCooldown(YSAbility->GetClass()) && *WindowNode == YSAbility->GetCurrentPlaybackIndex() )
	{
		NewPoint.Expiry = EResumeExpiry::CooldownEnd;
		NewPoint.Cause = TEXT("스킬 대기");
	}
	else
	{
		return;
	}

	// 타격 전에 끊긴 타는 다시 낸다. 앞에 창이 열린 노드에 남기면 이어 쓸 때 경로가 이 타를 다시 고른다.
	const bool bCutBeforeHit = bCut && bBeforeHit && *WindowNode == YSAbility->GetCurrentPlaybackIndex();
	const int32* PrevNode = PrevWindowNodes.Find(Handle);

	if ( bCutBeforeHit && PrevNode == nullptr )
	{
		UE_LOG(LogYSJudge, Log, TEXT("[이어하기] t=%.3f 남기지 않음 어빌리티=%s 노드=%d 이유=첫 타 타격 전"), GetNow(), *GetNameSafe(Ability->GetClass()), NewPoint.NodeIndex);
		return;
	}

	if ( bCutBeforeHit )
	{
		UE_LOG(LogYSJudge, Log, TEXT("[이어하기] t=%.3f 타격 전 끊김 어빌리티=%s 노드=%d → 앞 노드=%d 에 남긴다"), GetNow(), *GetNameSafe(Ability->GetClass()), NewPoint.NodeIndex, *PrevNode);
		NewPoint.NodeIndex = *PrevNode;
	}

	// 같은 키가 이 자리에서 갈 곳이 없으면 이어 쓸 때 지금 동작만 끊고 끝난다.
	const FGameplayTag* StartInput = StartInputs.Find(Handle);

	if ( StartInput == nullptr )
	{
		UE_LOG(LogYSJudge, Log, TEXT("[이어하기] t=%.3f 남기지 않음 어빌리티=%s 노드=%d 이유=켠 키 모름"), GetNow(), *GetNameSafe(Ability->GetClass()), NewPoint.NodeIndex);
		return;
	}

	FGameplayTag Intent;
	const UYSAbilityPlaybackBase* Playback = YSAbility->GetPlaybackNode(NewPoint.NodeIndex);
	const bool bHasRoute = ResolveResumeIntent(YSAbility, *StartInput, Intent) && IsValid(Playback) && Playback->HasResumeRoute(Intent, EYSInputPhase::Pressed);

	if ( bHasRoute == false )
	{
		UE_LOG(LogYSJudge, Log, TEXT("[이어하기] t=%.3f 남기지 않음 어빌리티=%s 노드=%d 이유=같은 키 경로 없음 %s"), GetNow(), *GetNameSafe(Ability->GetClass()), NewPoint.NodeIndex,
			*DescribeResumeInput(YSAbility, NewPoint.NodeIndex, *StartInput, Intent));
		return;
	}

	// 같은 어빌리티면 덮어쓴다.
	FResumePoint& Point = Resumes.FindOrAdd(Handle);
	GetOwnerASC()->GetWorld()->GetTimerManager().ClearTimer(Point.GraceTimer);
	Point = NewPoint;

	UE_LOG(LogYSJudge, Log, TEXT("[이어하기] t=%.3f 남김 어빌리티=%s 노드=%d 유예=%s 까닭=%s 커밋=%s"), GetNow(), *GetNameSafe(Ability->GetClass()), Point.NodeIndex,
		Point.Expiry == EResumeExpiry::IdleTime ? *FString::Printf(TEXT("%.2f"), Point.GraceTime) : TEXT("쿨 끝"), Point.Cause, Point.bCommitted ? TEXT("함") : TEXT("안 함"));
}

const UYSActionJudge::FResumePoint* UYSActionJudge::FindResume(const FGameplayAbilitySpecHandle& Handle)
{
	const FResumePoint* Point = Resumes.Find(Handle);

	// 쿨 끝 시각은 기록에 박지 않고 지금 쿨 표에서 읽는다. 기록 뒤에 쿨이 줄거나 늘어도 맞는다.
	if ( Point != nullptr && Point->Expiry == EResumeExpiry::CooldownEnd
		&& ( Point->Ability.IsValid() == false || GetOwnerASC()->IsOnCooldown(Point->Ability->GetClass()) == false ) )
	{
		RemoveResume(Handle, TEXT("쿨 끝"));
		return nullptr;
	}

	return Point;
}

void UYSActionJudge::RemoveResume(const FGameplayAbilitySpecHandle& Handle, const TCHAR* Reason)
{
	FResumePoint Point;

	if ( Resumes.RemoveAndCopyValue(Handle, Point) == false )
	{
		return;
	}

	if ( const UYSAbilitySystemComponent* ASC = GetOwnerASC() )
	{
		ASC->GetWorld()->GetTimerManager().ClearTimer(Point.GraceTimer);
	}

	if ( Reason != nullptr )
	{
		UE_LOG(LogYSJudge, Log, TEXT("[이어하기] t=%.3f 지움 어빌리티=%s 노드=%d 이유=%s 까닭=%s"), GetNow(), *GetNameSafe(Point.Ability.IsValid() ? Point.Ability->GetClass() : nullptr), Point.NodeIndex, Reason, Point.Cause);
	}
}

void UYSActionJudge::ExpireResume(FGameplayAbilitySpecHandle Handle)
{
	RemoveResume(Handle, TEXT("유예 지남"));
}

void UYSActionJudge::ClearResumes(const TCHAR* Reason)
{
	TArray<FGameplayAbilitySpecHandle> Handles;
	Resumes.GetKeys(Handles);

	for ( const FGameplayAbilitySpecHandle& Handle : Handles )
	{
		RemoveResume(Handle, Reason);
	}

	// 지금 켜져 있는 어빌리티가 지운 뒤에 끝나도 기록을 남기지 않게 씨앗도 지운다. 피격은 취소가 아니라 몽타주 중단으로 끝을 낸다.
	WindowNodes.Reset();
	PrevWindowNodes.Reset();
	CutHandles.Reset();
	CutBeforeHitHandles.Reset();
}

bool UYSActionJudge::HasActiveAbility() const
{
	const UYSAbilitySystemComponent* ASC = GetOwnerASC();

	if ( IsValid(ASC) == false )
	{
		return false;
	}

	for ( const FGameplayAbilitySpecHandle& AbilitySpecHandle : ASC->AbilitySpecHandles )
	{
		const FGameplayAbilitySpec* AbilitySpec = ASC->FindAbilitySpecFromHandle(AbilitySpecHandle);

		if ( AbilitySpec != nullptr && AbilitySpec->IsActive() )
		{
			return true;
		}
	}

	return false;
}

void UYSActionJudge::StartGraceClocks()
{
	UYSAbilitySystemComponent* ASC = GetOwnerASC();

	if ( IsValid(ASC) == false || Resumes.Num() == 0 )
	{
		return;
	}

	FTimerManager& TimerManager = ASC->GetWorld()->GetTimerManager();
	TArray<FGameplayAbilitySpecHandle> Expired;

	for ( TPair<FGameplayAbilitySpecHandle, FResumePoint>& Pair : Resumes )
	{
		if ( Pair.Value.Expiry != EResumeExpiry::IdleTime )
		{
			continue;
		}

		// 0 초로 걸면 타이머가 걸리지 않아 영영 남는다.
		if ( Pair.Value.GraceTime <= 0.f )
		{
			Expired.Add(Pair.Key);
			continue;
		}

		TimerManager.SetTimer(Pair.Value.GraceTimer, FTimerDelegate::CreateUObject(this, &UYSActionJudge::ExpireResume, Pair.Key), Pair.Value.GraceTime, false);
	}

	for ( const FGameplayAbilitySpecHandle& Handle : Expired )
	{
		ExpireResume(Handle);
	}
}

void UYSActionJudge::StopGraceClocks()
{
	UYSAbilitySystemComponent* ASC = GetOwnerASC();

	if ( IsValid(ASC) == false )
	{
		return;
	}

	for ( TPair<FGameplayAbilitySpecHandle, FResumePoint>& Pair : Resumes )
	{
		ASC->GetWorld()->GetTimerManager().ClearTimer(Pair.Value.GraceTimer);
	}
}

float UYSActionJudge::GetNow() const
{
	const UYSAbilitySystemComponent* ASC = GetOwnerASC();
	const UWorld* World = IsValid(ASC) ? ASC->GetWorld() : nullptr;

	return IsValid(World) ? World->GetTimeSeconds() : 0.f;
}

bool UYSActionJudge::HasAbilityFor(const TArray<FGameplayTag>& Intents) const
{
	const UYSAbilitySystemComponent* ASC = GetOwnerASC();

	if ( IsValid(ASC) == false || Intents.Num() == 0 )
	{
		return false;
	}

	for ( const FGameplayAbilitySpecHandle& AbilitySpecHandle : ASC->AbilitySpecHandles )
	{
		const FGameplayAbilitySpec* AbilitySpec = ASC->FindAbilitySpecFromHandle(AbilitySpecHandle);

		if ( AbilitySpec == nullptr )
			continue;

		for ( const FGameplayTag& Intent : Intents )
		{
			if ( AbilitySpec->GetDynamicSpecSourceTags().HasTagExact(Intent) )
				return true;
		}
	}

	return false;
}

void UYSActionJudge::LogJudge(const FGameplayTag& Intent, EYSInputPhase InputPhase, const TCHAR* Step, const UGameplayAbility* Ability, bool bBuffered) const
{
	const UYSGameplayAbility* YSAbility = Cast<UYSGameplayAbility>(Ability);
	const UYSAbilitySystemComponent* ASC = GetOwnerASC();
	const UWorld* World = IsValid(ASC) ? ASC->GetWorld() : nullptr;

	UE_LOG(LogYSJudge, Log, TEXT("[판정] t=%.3f 의도=%s(%s) 단계=%s 어빌리티=%s 노드=%d%s"),
		IsValid(World) ? World->GetTimeSeconds() : 0.f,
		*Intent.ToString(),
		*UEnum::GetDisplayValueAsText(InputPhase).ToString(),
		Step,
		Ability ? *GetNameSafe(Ability->GetClass()) : TEXT("없음"),
		IsValid(YSAbility) ? YSAbility->GetCurrentPlaybackIndex() : INDEX_NONE,
		bBuffered ? TEXT(" 선입력") : TEXT(""));
}
