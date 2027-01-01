// Fill out your copyright notice in the Description page of Project Settings.


#include "Input/StateMachine/YSInputStateMachineComponent.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "YSAbilitySystemComponent.h"
#include "Ability/YSActionJudge.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "YSDeveloperSettings.h"
#include "GameplayEffect.h"
#include "Ability/GameplayEffectComponents/YSInputStateGEComponent.h"
#include "General/YSGameplayTag.h"
#include "General/YSDefine.h"
#include "Input/Combo/YSComboData.h"
#include "Input/StateMachine/YSInputStates.h"


UYSInputStateMachineComponent* UYSInputStateMachineComponent::Get(AActor* Owner)
{
	if ( IsValid(Owner) == false )
	{
		return nullptr;
	}

	return Owner->FindComponentByClass<UYSInputStateMachineComponent>();
}

UYSInputStateMachineComponent::UYSInputStateMachineComponent()
{
	PrimaryComponentTick.bCanEverTick = true;

}


void UYSInputStateMachineComponent::BeginPlay()
{
	Super::BeginPlay();

	const UDataTable* StateTable = GetDefault<UYSDeveloperSettings>()->GetInputStateTable();

	if ( IsValid(StateTable) == false )
	{
		UE_LOG(LogTemp, Warning, TEXT("[InputState] 입력 상태 정의 표가 비었거나 행 구조가 다르다. YS Developer Settings 에서 채워야 한다."));
	}
	else
	{
		for ( const TPair<FName, uint8*>& Pair : StateTable->GetRowMap() )
		{
			const FYSInputStateDefinition& Definition = *reinterpret_cast<const FYSInputStateDefinition*>(Pair.Value);

			// 표가 고른 GE 가 다른 상태를 걸면 어빌리티는 맞게 골라도 엉뚱한 상태가 된다.
			const UGameplayEffect* StateEffect = Definition.StateEffect ? Definition.StateEffect->GetDefaultObject<UGameplayEffect>() : nullptr;
			const UYSInputStateGEComponent* StateComponent = StateEffect ? StateEffect->FindComponent<UYSInputStateGEComponent>() : nullptr;

			if ( StateEffect != nullptr && (StateComponent == nullptr || StateComponent->TargetToChange != Pair.Key) )
			{
				UE_LOG(LogTemp, Warning, TEXT("[InputState] 행 %s 의 GE %s 가 이 상태를 걸지 않는다 (GE 의 상태: %s)."),
					*Pair.Key.ToString(), *GetNameSafe(Definition.StateEffect), StateComponent ? *StateComponent->TargetToChange.ToString() : TEXT("컴포넌트 없음"));
			}

			UYSInputStates* State = NewObject<UYSInputStates>(this);
			State->InitState(GetOwner(), Pair.Key, Definition);
			InputStates.Emplace(Pair.Key, State);
		}
	}

	AddStateStack(BaseInputState);
	GetWorld()->GetTimerManager().SetTimer(InputTrimTimerHandle, this, &UYSInputStateMachineComponent::TrimInputHistory, InputExpirationTime, true);
	
	AbilitySystemComponent = UYSAbilitySystemComponent::Get(GetOwner());
	if (AbilitySystemComponent.IsValid() )
	{
		AbilitySystemComponent->OnGameplayTagStateChanged.AddUniqueDynamic(this, &UYSInputStateMachineComponent::OnTagUpdated);
	}
	
	AllCommandSequence = UYSDeveloperSettings::GetAllCommandSequences();
}

void UYSInputStateMachineComponent::TickComponent(float DeltaTime, enum ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	
	TrimCommandInput();
}

void UYSInputStateMachineComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorld()->GetTimerManager().ClearTimer(ComboTimerHandle);
	GetWorld()->GetTimerManager().ClearTimer(InputTrimTimerHandle);
	GetWorld()->GetTimerManager().ClearTimer(BufferFlushTimerHandle);
	
	Super::EndPlay(EndPlayReason);
}

void UYSInputStateMachineComponent::RecordInputHistory(const FGameplayTag& Tag, EYSInputPhase InputPhase)
{
	FYSInputHistory* InputHistory = InputHistories.FindByPredicate([&](const FYSInputHistory& History)
	{
		return History.InputTag == Tag && History.InputPhase == InputPhase;
	});
	
	if ( InputHistory == nullptr )
	{
		FYSInputHistory TmpInputHistory(Tag, InputPhase, GetWorld()->GetTimeSeconds());
		InputHistories.AddUnique(TmpInputHistory);
	}
	else
	{
		InputHistory->InputTime = GetWorld()->GetTimeSeconds();
	}
	
	UE_LOG(LogTemp, Log, TEXT("Recording Input : %s, Phase : %s"), *Tag.ToString(), *UEnum::GetValueAsString(InputPhase));
}

void UYSInputStateMachineComponent::TrimInputHistory()
{
	const float CurrentTime = GetWorld()->GetTimeSeconds();
	InputHistories.RemoveAll([&](const FYSInputHistory& History)
	{
		const bool bExpired = (CurrentTime - History.InputTime) > InputExpirationTime && IsHistoryKept(History) == false;
		if ( bExpired )
		{
			UE_LOG(LogYSMeasure, Verbose, TEXT("[Input] t=%.3f Expire Tag=%s Age=%.3f Expire=%.3f"), CurrentTime, *History.InputTag.ToString(), CurrentTime - History.InputTime, InputExpirationTime);
		}
		return bExpired;
	});
}

int32 UYSInputStateMachineComponent::FindLiveHistoryIndex(const FGameplayTag& Tag, EYSInputPhase InputPhase) const
{
	const UWorld* World = GetWorld();

	if ( IsValid(World) == false )
	{
		return INDEX_NONE;
	}

	const float CurrentTime = World->GetTimeSeconds();

	return InputHistories.IndexOfByPredicate([&](const FYSInputHistory& History)
	{
		return History.InputTag == Tag
			&& History.InputPhase == InputPhase
			&& ((CurrentTime - History.InputTime) <= InputExpirationTime || IsHistoryKept(History));
	});
}

bool UYSInputStateMachineComponent::IsHistoryKept(const FYSInputHistory& History) const
{
	return HistoryKeepers.ContainsByPredicate([&](const TPair<FYSInputHistory, TWeakObjectPtr<const UObject>>& Pair)
	{
		return Pair.Key == History && Pair.Value.IsValid();
	});
}

void UYSInputStateMachineComponent::KeepInputHistory(const FGameplayTag& Tag, EYSInputPhase InputPhase, const UObject* Keeper)
{
	if ( Tag.IsValid() == false || Keeper == nullptr )
		return;

	HistoryKeepers.AddUnique(TPair<FYSInputHistory, TWeakObjectPtr<const UObject>>(FYSInputHistory(Tag, InputPhase), Keeper));

	UE_LOG(LogYSMeasure, Verbose, TEXT("[Input] t=%.3f Keep Tag=%s Keeper=%s"), GetWorld()->GetTimeSeconds(), *Tag.ToString(), *GetNameSafe(Keeper));
}

void UYSInputStateMachineComponent::ReleaseInputHistory(const UObject* Keeper)
{
	const int32 Removed = HistoryKeepers.RemoveAll([Keeper](const TPair<FYSInputHistory, TWeakObjectPtr<const UObject>>& Pair)
	{
		return Pair.Value.IsValid() == false || Pair.Value.Get() == Keeper;
	});

	if ( Removed == 0 || IsValid(GetWorld()) == false )
		return;

	UE_LOG(LogYSMeasure, Verbose, TEXT("[Input] t=%.3f Release Keeper=%s Count=%d"), GetWorld()->GetTimeSeconds(), *GetNameSafe(Keeper), Removed);

	// 붙잡는 동안 수명이 지난 기록이 다음 어빌리티의 조건으로 새지 않게 바로 지운다.
	TrimInputHistory();
}

bool UYSInputStateMachineComponent::ContainsInputHistory(const FGameplayTag& Tag, EYSInputPhase InputPhase) const
{
	return FindLiveHistoryIndex(Tag, InputPhase) != INDEX_NONE;
}

void UYSInputStateMachineComponent::ConsumeInputHistory(const FGameplayTag& Tag, EYSInputPhase InputPhase)
{
	const int32 FoundIndex = FindLiveHistoryIndex(Tag, InputPhase);

	if ( FoundIndex != INDEX_NONE )
	{
		UE_LOG(LogYSMeasure, Verbose, TEXT("[Input] t=%.3f Consume Tag=%s Age=%.3f Expire=%.3f"),
			GetWorld()->GetTimeSeconds(), *Tag.ToString(), GetWorld()->GetTimeSeconds() - InputHistories[FoundIndex].InputTime, InputExpirationTime);
		InputHistories.RemoveAt(FoundIndex);
	}
}

void UYSInputStateMachineComponent::RecordCommandInput(const FGameplayTag& Tag)
{
	ComboInputTags.Add(FYSTagHistory(Tag, GetWorld()->GetTimeSeconds()));
}

FGameplayTag UYSInputStateMachineComponent::FindBestCombo(const FGameplayTag& Tag)
{
	// 기록의 끝이 이 누름일 때만 맞춘다. 늦게 다시 넣는 누름 뒤에 다른 누름이 쌓였으면 커맨드가 아니다.
	if ( ComboInputTags.Num() == 0 || ComboInputTags.Last().InputTag != Tag )
	{
		return Tag;
	}

	// 첫 일치가 아니라 가장 긴 일치를 고른다. 접미 매칭에서는 짧은 커맨드가 긴 커맨드의 꼬리에 항상 포함되므로 행 순서에 맡기면 긴 커맨드가 나오지 않는다.
	const FYSCommandSequence* BestSequence = nullptr;

	for ( const FYSCommandSequence* ComboSequence : AllCommandSequence )
	{
		if ( ComboSequence->IsSatisfiedCommand(ComboInputTags) == false )
		{
			continue;
		}

		if ( BestSequence == nullptr || ComboSequence->CommandSequence.Num() > BestSequence->CommandSequence.Num() )
		{
			BestSequence = ComboSequence;
		}
	}

	if ( BestSequence == nullptr )
	{
		return Tag;
	}

	ComboInputTags.Empty();
	return BestSequence->Command;
}

void UYSInputStateMachineComponent::OnTagUpdated(const FGameplayTag& Tag, bool bActive)
{
	const bool bBlockLifted = ( Tag == YSTags::BlockInput || Tag == YSTags::BlockInputAction ) && bActive == false;
	const bool bWindowOpened = Tag == YSTags::AcceptAbilityInput && bActive;

	if ( bBlockLifted || bWindowOpened )
	{
		ScheduleBufferFlush();
	}
}

bool UYSInputStateMachineComponent::IsInputBlocked(const FGameplayTag& RawInputTag) const
{
	const UYSAbilitySystemComponent* ASC = AbilitySystemComponent.Get();

	if ( IsValid(ASC) == false )
	{
		return false;
	}

	if ( ASC->GetExplicitTagCount(YSTags::BlockInput) > 0 )
	{
		return true;
	}

	return ASC->GetExplicitTagCount(YSTags::BlockInputAction) > 0
		&& GetDefault<UYSDeveloperSettings>()->ActionBlockPassInputs.HasTagExact(RawInputTag) == false;
}


void UYSInputStateMachineComponent::TrimCommandInput()
{
	// 커맨드는 입력이 들어온 경우에만 처리한다. 타이머 주기 검사는 인식이 더뎌 조작감이 나빴다.
	if ( ComboInputTags.Num() == 0 )
	{
		return;
	}

	for ( int32 Index = ComboInputTags.Num() - 1; Index >= 0; --Index )
	{
		const FYSTagHistory& History = ComboInputTags[Index];
		if ( (GetWorld()->GetTimeSeconds() - History.InputTime) > InputExpirationTime )
		{
			ComboInputTags.RemoveAt(Index);
		}
	}
}

void UYSInputStateMachineComponent::AcceptInput(const FGameplayTag& Tag, EYSInputPhase InputPhase)
{
	// 홀드 상태는 입력 차단 여부와 무관하게 항상 최신이어야 한다 (차단 중 뗌을 놓치면 영영 눌린 것으로 남는다). 뗌도 원본 태그로 들어오므로 커맨드 승격 이전의 원본 태그를 쓴다.
	switch ( InputPhase )
	{
	case EYSInputPhase::Pressed :
		HeldInputTags.Add(Tag);
		break;
	case EYSInputPhase::Released :
	case EYSInputPhase::Canceled :
		HeldInputTags.Remove(Tag);
		break;
	default :
		break;
	}

	// 커맨드 기록은 차단 · 히트스톱 보관보다 먼저 한다. 막는 것은 실행이지 기록이 아니다. 여기서 버리면 캔슬기 커맨드가 깨진다.
	if ( InputPhase == EYSInputPhase::Pressed && IsRawInputClaimed(Tag) == false )
	{
		RecordCommandInput(Tag);
	}

	if ( IsInputBlocked(Tag) )
	{
		if ( InputPhase == EYSInputPhase::Pressed )
		{
			BufferPress(Tag, false);
		}
		return;
	}

	if ( HoldInputIfRequested(Tag, InputPhase) )
		return;

	DispatchInput(Tag, InputPhase);
}

bool UYSInputStateMachineComponent::HoldInputIfRequested(const FGameplayTag& Tag, EYSInputPhase InputPhase)
{
	InputHoldRequesters.RemoveAll([](const TWeakObjectPtr<const UObject>& Requester) { return Requester.IsValid() == false; });

	if ( InputHoldRequesters.IsEmpty() )
	{
		FlushHeldPress();
		return false;
	}

	if ( InputPhase == EYSInputPhase::Pressed )
	{
		// 첫 누름 하나만 남긴다 (처음 입력 하나로 파생이 갈린다).
		if ( HeldPress.IsValid() == false )
		{
			HeldPress = Tag;
			bHeldPressReleased = false;
		}
		return true;
	}

	if ( HeldPress.IsValid() && Tag == HeldPress && (InputPhase == EYSInputPhase::Released || InputPhase == EYSInputPhase::Canceled) )
	{
		bHeldPressReleased = true;
		return true;
	}

	// 보관 전에 누른 키의 뗌은 그대로 흘린다. 막으면 그 입력이 영영 눌린 것으로 남는다.
	return false;
}

void UYSInputStateMachineComponent::PushInputHold(const UObject* Requester)
{
	if ( Requester == nullptr )
		return;

	InputHoldRequesters.AddUnique(Requester);
}

void UYSInputStateMachineComponent::PopInputHold(const UObject* Requester)
{
	InputHoldRequesters.Remove(Requester);
	InputHoldRequesters.RemoveAll([](const TWeakObjectPtr<const UObject>& Other) { return Other.IsValid() == false; });

	if ( InputHoldRequesters.IsEmpty() )
	{
		FlushHeldPress();
	}
}

void UYSInputStateMachineComponent::ClaimRawInput(const FGameplayTag& Tag, const UObject* Claimer)
{
	if ( Tag.IsValid() == false || Claimer == nullptr )
		return;

	RawInputClaims.AddUnique(Tag, Claimer);
}

void UYSInputStateMachineComponent::ReleaseRawInputs(const UObject* Claimer)
{
	for ( auto It = RawInputClaims.CreateIterator(); It; ++It )
	{
		if ( It.Value().IsValid() == false || It.Value().Get() == Claimer )
		{
			It.RemoveCurrent();
		}
	}
}

bool UYSInputStateMachineComponent::IsRawInputClaimed(const FGameplayTag& Tag) const
{
	for ( auto It = RawInputClaims.CreateConstKeyIterator(Tag); It; ++It )
	{
		if ( It.Value().IsValid() )
			return true;
	}

	return false;
}

void UYSInputStateMachineComponent::FlushHeldPress()
{
	if ( HeldPress.IsValid() == false )
		return;

	const FGameplayTag Press = HeldPress;
	const bool bReleased = bHeldPressReleased;
	HeldPress = FGameplayTag();
	bHeldPressReleased = false;

	if ( IsInputBlocked(Press) )
	{
		BufferPress(Press, false);
		return;
	}

	DispatchInput(Press, EYSInputPhase::Pressed);

	if ( bReleased )
	{
		DispatchInput(Press, EYSInputPhase::Released);
	}
}

bool UYSInputStateMachineComponent::DispatchInput(const FGameplayTag& Tag, EYSInputPhase InputPhase, bool bBuffered)
{
	OnRawInputAccepted.Broadcast(Tag, InputPhase);

	if ( IsRawInputClaimed(Tag) )
	{
		return true;
	}

	// 커맨드 버퍼에는 "누름"만 먹인다. 뗌까지 InputTags 에 쌓이면 FYSCommandSequence::IsSatisfiedCommand 의 순서 판정이 깨진다.
	if ( InputPhase != EYSInputPhase::Pressed )
	{
		return RouteIntent(Tag, InputPhase, bBuffered);
	}

	const FGameplayTag Command = FindBestCombo(Tag);

	if ( Command != Tag && RouteCommand(Command, bBuffered) )
	{
		return true;
	}

	return RouteIntent(Tag, InputPhase, bBuffered);
}

bool UYSInputStateMachineComponent::RouteCommand(const FGameplayTag& Command, bool bBuffered)
{
	if ( IsValid(CurrentInputState) == false )
	{
		return false;
	}

	// 판정이 상태를 바꿀 수 있어 기록 태그를 먼저 푼다.
	TArray<FGameplayTag> Intents;
	CurrentInputState->ResolveIntents(Command, Intents);

	if ( CurrentInputState->ProcessInput(Command, EYSInputPhase::Pressed, bBuffered) )
	{
		BufferedPress = FYSBufferedPress();
		return true;
	}

	// 못 받은 커맨드는 기록에서 지운다. 원래 누름이 연 다음 창의 경로가 이 기록을 보고 커맨드 기술로 가지 않게.
	if ( Intents.Num() > 0 )
	{
		ConsumeInputHistory(Intents[0], EYSInputPhase::Pressed);
	}

	return false;
}

bool UYSInputStateMachineComponent::RouteIntent(const FGameplayTag& Tag, EYSInputPhase InputPhase, bool bBuffered)
{
	const bool bHandled = IsValid(CurrentInputState) && CurrentInputState->ProcessInput(Tag, InputPhase, bBuffered);

	if ( InputPhase == EYSInputPhase::Pressed )
	{
		// 받은 누름이 생기면 들고 있던 것은 늦은 입력이 된다.
		if ( bHandled )
		{
			BufferedPress = FYSBufferedPress();
		}
		else
		{
			BufferPress(Tag, true);
		}
	}

	return bHandled;
}

void UYSInputStateMachineComponent::BufferPress(const FGameplayTag& Tag, bool bRouted)
{
	UYSAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	UYSActionJudge* Judge = IsValid(ASC) ? ASC->GetActionJudge() : nullptr;

	if ( IsValid(Judge) == false || GetDefault<UYSDeveloperSettings>()->InputBufferTime <= 0.f )
	{
		return;
	}

	const bool bCanBuffer = IsValid(CurrentInputState) ? CurrentInputState->CanBuffer(Tag, bRouted == false) : bRouted == false;

	if ( bCanBuffer == false )
	{
		return;
	}

	TArray<FGameplayTag> CurrentIntents;

	if ( IsValid(CurrentInputState) )
	{
		CurrentInputState->ResolveIntents(Tag, CurrentIntents);
	}

	// 방향처럼 어빌리티로 풀리지 않는 누름이 들고 있던 입력을 덮지 않게 한다. 콤보 이어가기 의도는 시작 태그가 아니고 막기 중 상태는 의도를 거의 풀지 않아 바닥 상태로도 본다.
	TArray<FGameplayTag> BaseIntents;

	if ( UYSInputStates* BaseState = FindState(BaseInputState) )
	{
		BaseState->ResolveIntents(Tag, BaseIntents);
	}

	if ( Judge->HasAbilityFor(CurrentIntents) == false && Judge->HasAbilityFor(BaseIntents) == false )
	{
		return;
	}

	BufferedPress.Tag = Tag;
	BufferedPress.Time = GetWorld()->GetTimeSeconds();
	BufferedPress.KeepTime = IsValid(CurrentInputState) ? CurrentInputState->GetBufferTime() : GetDefault<UYSDeveloperSettings>()->InputBufferTime;
	BufferedPress.bRouted = bRouted;

	UE_LOG(LogYSJudge, Log, TEXT("[선입력] t=%.3f 들고 있음 입력=%s"), BufferedPress.Time, *Tag.ToString());
}

void UYSInputStateMachineComponent::ScheduleBufferFlush()
{
	if ( BufferedPress.Tag.IsValid() == false || IsValid(GetWorld()) == false )
	{
		return;
	}

	// 태그는 어빌리티가 끝나는 도중 · 노티파이 안에서도 바뀐다. 그 자리에서 새 어빌리티를 켜지 않게 다음 틱으로 미룬다.
	FTimerManager& TimerManager = GetWorld()->GetTimerManager();

	if ( TimerManager.TimerExists(BufferFlushTimerHandle) == false )
	{
		BufferFlushTimerHandle = TimerManager.SetTimerForNextTick(this, &UYSInputStateMachineComponent::FlushBufferedPress);
	}
}

void UYSInputStateMachineComponent::FlushBufferedPress()
{
	BufferFlushTimerHandle.Invalidate();

	const FYSBufferedPress Press = BufferedPress;
	BufferedPress = FYSBufferedPress();

	if ( Press.Tag.IsValid() == false )
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();

	if ( Now - Press.Time > Press.KeepTime )
	{
		UE_LOG(LogYSJudge, Log, TEXT("[선입력] t=%.3f 만료 입력=%s 지난 시간=%.3f"), Now, *Press.Tag.ToString(), Now - Press.Time);
		return;
	}

	if ( IsInputBlocked(Press.Tag) )
	{
		BufferedPress = Press;
		return;
	}

	// 히트스톱 보관 중이면 그쪽이 첫 누름 하나를 맡아 풀릴 때 흘린다.
	if ( HoldInputIfRequested(Press.Tag, EYSInputPhase::Pressed) )
	{
		UE_LOG(LogYSJudge, Log, TEXT("[선입력] t=%.3f 히트스톱 보관으로 넘김 입력=%s"), Now, *Press.Tag.ToString());
		return;
	}

	UE_LOG(LogYSJudge, Log, TEXT("[선입력] t=%.3f 다시 넣음 입력=%s"), Now, *Press.Tag.ToString());

	const bool bHandled = Press.bRouted ? RouteIntent(Press.Tag, EYSInputPhase::Pressed, true) : DispatchInput(Press.Tag, EYSInputPhase::Pressed, true);

	// 다시 넣어도 못 받았으면 처음 누른 시각을 지킨다. 들고 있는 시간이 늘어나지 않게.
	if ( bHandled == false && BufferedPress.Tag == Press.Tag )
	{
		BufferedPress.Time = Press.Time;
		BufferedPress.KeepTime = Press.KeepTime;
	}
}

bool UYSInputStateMachineComponent::IsCurrentState(FName State) const
{
	return IsValid(CurrentInputState) && CurrentInputState->GetStateName() == State;
}

UYSInputStates* UYSInputStateMachineComponent::FindState(FName State) const
{
	const TObjectPtr<UYSInputStates>* Found = InputStates.Find(State);
	return Found != nullptr ? Found->Get() : nullptr;
}

FActiveGameplayEffectHandle UYSInputStateMachineComponent::ApplyStateEffect(FName State, const UObject* SourceObject) const
{
	if ( State.IsNone() )
	{
		return FActiveGameplayEffectHandle();
	}

	const FYSInputStateDefinition* Definition = GetDefault<UYSDeveloperSettings>()->FindInputStateDefinition(State);

	if ( Definition == nullptr || Definition->StateEffect == nullptr )
	{
		UE_LOG(LogTemp, Warning, TEXT("[InputState] 상태 %s 의 GE 가 정의 표에 없다."), *State.ToString());
		return FActiveGameplayEffectHandle();
	}

	// BeginPlay 전에도 불린다(스폰 직후 낙하). 캐시가 아니라 주인에게서 찾는다.
	UYSAbilitySystemComponent* ASC = UYSAbilitySystemComponent::Get(GetOwner());

	if ( IsValid(ASC) == false )
	{
		return FActiveGameplayEffectHandle();
	}

	FGameplayEffectContextHandle Context = ASC->MakeEffectContext();
	Context.AddSourceObject(SourceObject);

	const FGameplayEffectSpecHandle Spec = ASC->MakeOutgoingSpec(Definition->StateEffect, 1.f, Context);
	return Spec.IsValid() ? ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get()) : FActiveGameplayEffectHandle();
}

void UYSInputStateMachineComponent::TransitionState(FName NewInputState)
{
	UYSInputStates* NextState = FindState(NewInputState);

	if ( NextState == nullptr )
	{
		UE_LOG(LogYSJudge, Warning, TEXT("[입력 상태] 표에 없는 상태 %s 로 바꾸려 했다."), *NewInputState.ToString());
		return;
	}

	const bool bChanged = NextState != CurrentInputState;
	const bool bWindowOpened = bChanged && NextState->IsWindow();

	if ( bChanged )
	{
		UE_LOG(LogYSJudge, Log, TEXT("[입력 상태] t=%.3f %s → %s"), GetWorld()->GetTimeSeconds(), IsValid(CurrentInputState) ? *CurrentInputState->GetStateName().ToString() : TEXT("없음"), *NewInputState.ToString());
	}

	CurrentInputState = NextState;

	if ( bChanged )
	{
		OnInputStateChanged.Broadcast();
	}

	// 창이 열리기 전에 누른 것(저스트 왜곡 중 공격 등)도 창이 받게 한다.
	if ( bWindowOpened )
	{
		ScheduleBufferFlush();
	}
}

void UYSInputStateMachineComponent::AddStateStack(FName State)
{
	// None 은 "바꾸지 않음" 이다. 맨 위에 쌓이면 전이에 실패해 이전 상태 객체가 그대로 남는다.
	if ( State.IsNone() )
	{
		return;
	}

	if ( InputStateRequests.Contains(State))
	{
		InputStateRequests.Remove(State);
	}

	// 창끼리 겹치면 우선순위가 높은 창 아래에 끼운다. 높은 창이 닫히면 그때 드러난다.
	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();
	const FYSInputWindowRule* NewRule = Settings->FindInputWindowRule(State);
	int32 InsertIndex = InputStateRequests.Num();

	if ( NewRule != nullptr )
	{
		for ( int32 Index = 0; Index < InputStateRequests.Num(); ++Index )
		{
			const FYSInputWindowRule* OtherRule = Settings->FindInputWindowRule(InputStateRequests[Index]);

			if ( OtherRule != nullptr && OtherRule->Priority > NewRule->Priority )
			{
				InsertIndex = Index;
				break;
			}
		}
	}

	InputStateRequests.Insert(State, InsertIndex);

	TransitionState(InputStateRequests.Last());
}

void UYSInputStateMachineComponent::RemoveStateStack(FName State)
{
	// 바닥 상태는 빠지지 않는다.
	if ( State != BaseInputState )
	{
		InputStateRequests.Remove(State);
	}
	
	if ( InputStateRequests.IsEmpty() )
		return;
	
	TransitionState(InputStateRequests.Last());
}

#if !UE_BUILD_SHIPPING
namespace YSInputScript
{
	// 시험용 누름 길이. 같은 틱에 떼면 '지금 눌림' 조건이 한 번도 참이 되지 않는다.
	constexpr float TapSeconds = 0.05f;

	UYSInputStateMachineComponent* FindLocalInputStateMachine(UWorld* World)
	{
		const APlayerController* PC = IsValid(World) ? World->GetFirstPlayerController() : nullptr;
		return IsValid(PC) ? UYSInputStateMachineComponent::Get(PC->GetPawn()) : nullptr;
	}

	UWorld* FindGameWorld(UWorld* World)
	{
		if ( IsValid(World) && World->IsGameWorld() )
		{
			return World;
		}

		// 에디터 콘솔에서 치면 에디터 월드가 온다. 도는 PIE 월드로 보낸다.
		for ( const FWorldContext& Context : GEngine->GetWorldContexts() )
		{
			if ( (Context.WorldType == EWorldType::PIE || Context.WorldType == EWorldType::Game) && IsValid(Context.World()) )
			{
				return Context.World();
			}
		}

		return nullptr;
	}

	void SendInput(TWeakObjectPtr<UWorld> WeakWorld, FGameplayTag Tag, EYSInputPhase InputPhase)
	{
		UWorld* World = WeakWorld.Get();
		UYSInputStateMachineComponent* InputStateMachine = FindLocalInputStateMachine(World);

		if ( IsValid(InputStateMachine) == false )
		{
			UE_LOG(LogYSJudge, Warning, TEXT("[입력 시간표] 입력 상태 머신을 가진 플레이어 폰이 없다."));
			return;
		}

		UE_LOG(LogYSJudge, Log, TEXT("[입력 시간표] t=%.3f %s %s"), World->GetTimeSeconds(), *Tag.ToString(), *UEnum::GetDisplayValueAsText(InputPhase).ToString());
		InputStateMachine->AcceptInput(Tag, InputPhase);
	}

	void Run(const TArray<FString>& Args, UWorld* InWorld)
	{
		UWorld* World = FindGameWorld(InWorld);

		if ( IsValid(World) == false )
		{
			UE_LOG(LogYSJudge, Warning, TEXT("[입력 시간표] 도는 게임 월드가 없다. PIE 에서 친다."));
			return;
		}

		FTimerManager& TimerManager = World->GetTimerManager();
		const TWeakObjectPtr<UWorld> WeakWorld = World;
		float At = 0.f;

		for ( const FString& Arg : Args )
		{
			if ( Arg.IsNumeric() )
			{
				At += FMath::Max(0.f, FCString::Atof(*Arg));
				continue;
			}

			// 'Attack:hold=0.6' 은 0.6초 쥐고 있다 뗀다. 쥐는 시간은 다음 입력까지의 대기에 더하지 않는다.
			FString Name = Arg;
			FString HoldText;
			float PressSeconds = TapSeconds;

			if ( Arg.Split(TEXT(":hold="), &Name, &HoldText) )
			{
				PressSeconds = FMath::Max(TapSeconds, FCString::Atof(*HoldText));
			}

			const FString TagName = Name.StartsWith(TEXT("Input.")) ? Name : FString::Printf(TEXT("Input.%s"), *Name);
			const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(*TagName), false);

			if ( Tag.IsValid() == false )
			{
				UE_LOG(LogYSJudge, Warning, TEXT("[입력 시간표] 모르는 입력 '%s' (%s). 시간표를 멈춘다."), *Arg, *TagName);
				return;
			}

			FTimerHandle PressHandle;
			FTimerHandle ReleaseHandle;
			TimerManager.SetTimer(PressHandle, FTimerDelegate::CreateStatic(&SendInput, WeakWorld, Tag, EYSInputPhase::Pressed), FMath::Max(At, KINDA_SMALL_NUMBER), false);
			TimerManager.SetTimer(ReleaseHandle, FTimerDelegate::CreateStatic(&SendInput, WeakWorld, Tag, EYSInputPhase::Released), At + PressSeconds, false);
		}

		UE_LOG(LogYSJudge, Log, TEXT("[입력 시간표] t=%.3f 시작: %s"), World->GetTimeSeconds(), *FString::Join(Args, TEXT(" ")));
	}

	FAutoConsoleCommandWithWorldAndArgs Command(
		TEXT("YS.Input.Script"),
		TEXT("시간표대로 원본 입력을 넣는다. 입력 이름과 그 앞 대기 초를 번갈아 쓴다. 이름:hold=초 는 그만큼 쥐고 있다 뗀다. 예: YS.Input.Script Attack 0.30 Attack:hold=0.6 0.35 Dodge"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Run));
}
#endif
