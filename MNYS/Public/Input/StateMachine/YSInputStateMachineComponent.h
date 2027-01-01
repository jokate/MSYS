// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "ActiveGameplayEffectHandle.h"
#include "GameplayTagContainer.h"
#include "Components/ActorComponent.h"
#include "General/YSEnum.h"
#include "General/YSStruct.h"
#include "YSInputStateMachineComponent.generated.h"


class UYSAbilitySystemComponent;
struct FYSCommandSequence;
class UYSInputStates;


DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnRawInputAccepted, const FGameplayTag&, InputTag, EYSInputPhase, InputPhase);
DECLARE_MULTICAST_DELEGATE(FOnInputStateChanged);

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class MNYS_API UYSInputStateMachineComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	static UYSInputStateMachineComponent* Get(AActor* Owner);
	UYSInputStateMachineComponent();
	virtual void AcceptInput(const FGameplayTag& Tag, EYSInputPhase InputPhase);

	/** 상태 해석 · 어빌리티 라우팅 없이 원본 태그 그대로 나가는 통로. 혼의 세이브처럼 몽타주 · 쿨다운 · 상태 전환이 없는 조작용이다. 어빌리티 경로로 보내면 행동 판정이 다른 어빌리티를 켜며 지금 콤보를 끊을 수 있다. 입력 차단은 존중한다(경직 중엔 막힌다). */
	UPROPERTY(BlueprintAssignable, Category = "YS | Input", meta = (DisplayName = "원본 입력 수신"))
	FOnRawInputAccepted OnRawInputAccepted;

	/** 지금 입력 상태가 바뀐 뒤. CurrentInputState 는 이미 새 상태다. */
	FOnInputStateChanged OnInputStateChanged;

	/** 원본 통로 구독자가 이 태그를 소비한다고 등록한다. 등록된 태그는 원본 방송까지만 가고 커맨드 버퍼 · 상태 해석 · 어빌리티로 흐르지 않는다 (활성 콤보가 받으면 체인이 끊긴다). 등록자가 사라지면 무효. */
	void ClaimRawInput(const FGameplayTag& Tag, const UObject* Claimer);
	void ReleaseRawInputs(const UObject* Claimer);
	bool IsRawInputClaimed(const FGameplayTag& Tag) const;

	/** 정의 표에서 이 상태의 GE 를 찾아 주인에게 건다. 건 쪽이 받은 핸들로 뗀다. 상태가 비었거나 표에 GE 가 없으면 빈 핸들. */
	FActiveGameplayEffectHandle ApplyStateEffect(FName State, const UObject* SourceObject = nullptr) const;

	/** 이 상태 요청이 스택에 있는가. 맨 위가 아니어도 참이다. */
	bool IsStateRequested(FName State) const { return InputStateRequests.Contains(State); }

	/** 이 상태가 지금 입력을 해석하는가. */
	bool IsCurrentState(FName State) const;

	UYSInputStates* FindState(FName State) const;

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	
#pragma region History Recording
	void RecordInputHistory(const FGameplayTag& Tag, EYSInputPhase InputPhase);
	void TrimInputHistory();
	bool ContainsInputHistory(const FGameplayTag& Tag, EYSInputPhase InputPhase) const;

	void ConsumeInputHistory(const FGameplayTag& Tag, EYSInputPhase InputPhase);

	/** 맡긴 쪽이 놓을 때까지 이 기록은 만료되지 않는다. 창이 닫힐 때 경로를 고르는 입력 대기용. 놓을 때 이미 수명이 지난 기록은 바로 지운다. */
	void KeepInputHistory(const FGameplayTag& Tag, EYSInputPhase InputPhase, const UObject* Keeper);
	void ReleaseInputHistory(const UObject* Keeper);

protected :
	int32 FindLiveHistoryIndex(const FGameplayTag& Tag, EYSInputPhase InputPhase) const;
	bool IsHistoryKept(const FYSInputHistory& History) const;

	TArray<TPair<FYSInputHistory, TWeakObjectPtr<const UObject>>> HistoryKeepers;

public :
#pragma endregion

	/** 해당 입력이 지금 물리적으로 눌려 있는가. 소비되지 않는 상태 질의라 연사 루프를 입력 없이 표현할 수 있다. 상태 접두 없는 원본 태그(Input.Aim)로 묻는다. */
	bool IsInputHeld(const FGameplayTag& RawInputTag) const { return HeldInputTags.Contains(RawInputTag); }

	// 뗌을 흘리지 않고 홀드 목록에서만 뺀다. 축에서 합성해 뗌이 없는 방향 태그용.
	void ClearInputHeld(const FGameplayTag& RawInputTag) { HeldInputTags.Remove(RawInputTag); }

	/** 요청자가 있는 동안 누름을 처리하지 않고 첫 누름 하나만 보관했다가, 마지막 요청자가 빠질 때 다시 흘린다 (그 사이 뗐으면 뗌까지). 히트스톱 선입력용. */
	void PushInputHold(const UObject* Requester);
	void PopInputHold(const UObject* Requester);

	/** Block.Input 은 전부, Block.Input.Action 은 특수기(YS Developer Settings)만 빼고 막는다. 원본 태그로 묻는다. */
	bool IsInputBlocked(const FGameplayTag& RawInputTag) const;

protected:
	bool HoldInputIfRequested(const FGameplayTag& Tag, EYSInputPhase InputPhase);
	void FlushHeldPress();

	/** @return 원본 통로가 소비했거나 행동 판정이 받았으면 true */
	bool DispatchInput(const FGameplayTag& Tag, EYSInputPhase InputPhase, bool bBuffered = false);
	bool RouteIntent(const FGameplayTag& Tag, EYSInputPhase InputPhase, bool bBuffered);

	/** 커맨드를 지금 상태에 판정한다. 받는 곳이 없으면 선입력에 담지 않고 거짓. 그때 부른 쪽이 원래 누름으로 다시 판정한다. */
	bool RouteCommand(const FGameplayTag& Command, bool bBuffered);

	/** 한 칸 선입력. 막혀 버렸거나 판정이 무시한 누름 중 마지막 하나를 들고 있다가 막기가 풀리거나 입력 창이 열리면 다시 넣는다. */
	void BufferPress(const FGameplayTag& Tag, bool bRouted);
	void ScheduleBufferFlush();
	void FlushBufferedPress();

	struct FYSBufferedPress
	{
		FGameplayTag Tag;
		float Time = 0.f;
		// 누른 때의 상태가 정한다.
		float KeepTime = 0.f;
		// 판정까지 갔던 누름은 원본 방송 · 커맨드 버퍼를 다시 거치지 않는다.
		bool bRouted = false;
	};

	FYSBufferedPress BufferedPress;
	FTimerHandle BufferFlushTimerHandle;

	TArray<TWeakObjectPtr<const UObject>> InputHoldRequesters;
	TMultiMap<FGameplayTag, TWeakObjectPtr<const UObject>> RawInputClaims;
	FGameplayTag HeldPress;
	bool bHeldPressReleased = false;

protected:
	void ResetInputTags()
	{
		ComboInputTags.Empty();
	}
	
	void TransitionState(FName NewInputState);

	void RecordCommandInput(const FGameplayTag& Tag);

	/** 기록에 이미 들어간 이 누름으로 끝나는 가장 긴 커맨드. 없으면 Tag 그대로. */
	FGameplayTag FindBestCombo(const FGameplayTag& Tag);

	UFUNCTION()
	void OnTagUpdated(const FGameplayTag& Tag, bool bActive);
	
	void TrimCommandInput();


private :
	// 상태 스택은 GE(UYSInputStateGEComponent)로만 바뀐다. 요청자 세기와 '건 쪽이 뗀다'를 GE 가 맡는다.
	friend class UYSInputStateGEComponent;

	void AddStateStack(FName State);
	void RemoveStateStack(FName State);

public :
	// 늘 깔려 있고 빠지지 않는 상태. 표에 행이 있어야 한다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Input", meta = (DisplayName = "바닥 상태", GetOptions = "MNYS.YSDeveloperSettings.GetInputStateOptions"))
	FName BaseInputState = TEXT("Idle");


	// 현재 InputState 에 대한 요청들을 담아둔다. Transition 이 불가능해도 요청은 남고, 제거될 때 최상단 State 로 바뀐다.
	UPROPERTY(VisibleAnywhere)
	TArray<FName> InputStateRequests;
	
	UPROPERTY()
	TObjectPtr<UYSInputStates> CurrentInputState;

	UPROPERTY()
	TMap<FName, TObjectPtr<UYSInputStates>> InputStates;

protected:
	UPROPERTY()
	FTimerHandle ComboTimerHandle;
	
	UPROPERTY()
	FTimerHandle InputTrimTimerHandle;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	TArray<FYSTagHistory> ComboInputTags;

	UPROPERTY()
	TArray<FYSInputHistory> InputHistories;
	
	UPROPERTY(VisibleAnywhere, Category = "YS | Input", meta = (DisplayName = "현재 눌려 있는 입력"))
	TSet<FGameplayTag> HeldInputTags;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite)
	float InputProcessingTime = 0.5f;
	
	// 입력 기록 유효 시간(초). 같은 주기로 타이머가 지난 기록을 지운다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite)
	float InputExpirationTime = 0.33f;

private :
	TArray<const FYSCommandSequence*> AllCommandSequence;

	TWeakObjectPtr<UYSAbilitySystemComponent> AbilitySystemComponent;
};
