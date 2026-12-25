// Fill out your copyright notice in the Description page of Project Settings.


#include "Ability/YSActionJudge.h"

#include "YSAbilitySystemComponent.h"
#include "Ability/YSGameplayAbility.h"
#include "Ability/GameplayEffectComponents/YSInputStateGEComponent.h"
#include "Character/Components/YSCharacterMovementComponent.h"
#include "General/YSGameplayTag.h"
#include "Input/StateMachine/YSInputStateMachineComponent.h"
#include "Input/StateMachine/YSInputStates.h"

DEFINE_LOG_CATEGORY(LogYSJudge);

UYSAbilitySystemComponent* UYSActionJudge::GetOwnerASC() const
{
	return GetTypedOuter<UYSAbilitySystemComponent>();
}

bool UYSActionJudge::Judge(const TArray<FGameplayTag>& Intents, EYSInputPhase InputPhase, bool bBuffered)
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

	if ( UGameplayAbility* Started = JudgeStart(Intents) )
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

		// 창이 닫혀 있으면 늦은 입력 구간인 노드만 묻는다. 잎과 그 묶음 중 하나라도 그 구간이면 묻는다.
		if ( bWindowOpen == false && Ability->GetPlaybackMachine().IsInLateInput() == false )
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

UGameplayAbility* UYSActionJudge::JudgeStart(const TArray<FGameplayTag>& Intents)
{
	UYSAbilitySystemComponent* ASC = GetOwnerASC();

	const UYSCharacterMovementComponent* Movement = UYSCharacterMovementComponent::Get(ASC->GetOwner());
	const bool bAirborne = IsValid(Movement) && Movement->IsFalling();

	// 세부 → 대분류 순. 먼저 맞는 하나만 켠다.
	for ( const FGameplayTag& Intent : Intents )
	{
		for ( const FGameplayAbilitySpecHandle& AbilitySpecHandle : ASC->AbilitySpecHandles )
		{
			const UGameplayAbility* Startable = FindStartable(AbilitySpecHandle, Intent, bAirborne);

			if ( Startable == nullptr )
			{
				continue;
			}

			const UYSGameplayAbility* YSStartable = Cast<UYSGameplayAbility>(Startable);

			if ( IsValid(YSStartable) == false || YSStartable->bCutAnimatingAbility )
			{
				CutAnimatingAbility();
			}

			FGameplayAbilitySpec* AbilitySpec = ASC->FindAbilitySpecFromHandle(AbilitySpecHandle);

			if ( AbilitySpec == nullptr )
			{
				continue;
			}

			if ( ASC->TryActivateAbility(AbilitySpecHandle) )
			{
				UYSInputStateGEComponent::EndWindowsForIntent(ASC, Intent);
				return AbilitySpec->GetPrimaryInstance() ? AbilitySpec->GetPrimaryInstance() : AbilitySpec->Ability.Get();
			}

			UE_LOG(LogYSJudge, Warning, TEXT("[판정] %s 시작 조건은 맞았는데 발동하지 못했다."), *GetNameSafe(AbilitySpec->Ability));
		}

		if ( IsBoundOnCooldown(Intent) )
		{
			return nullptr;
		}
	}

	return nullptr;
}

const UGameplayAbility* UYSActionJudge::FindStartable(const FGameplayAbilitySpecHandle& AbilitySpecHandle, const FGameplayTag& Intent, bool bAirborne) const
{
	UYSAbilitySystemComponent* ASC = GetOwnerASC();
	const FGameplayAbilitySpec* AbilitySpec = ASC->FindAbilitySpecFromHandle(AbilitySpecHandle);

	if ( AbilitySpec == nullptr || AbilitySpec->Ability == nullptr )
	{
		return nullptr;
	}

	if ( AbilitySpec->IsActive() && CanRestart(*AbilitySpec) == false )
	{
		return nullptr;
	}

	if ( AbilitySpec->GetDynamicSpecSourceTags().HasTagExact(Intent) == false )
	{
		return nullptr;
	}

	if ( bAirborne && ASC->AirUsedHandles.Contains(AbilitySpecHandle) )
	{
		return nullptr;
	}

	// 이전 어빌리티가 켜진 채로 시작 조건을 본다. 끊은 뒤에 보면 이전 어빌리티가 막던 발동이 새어 나간다.
	const UGameplayAbility* Source = AbilitySpec->GetPrimaryInstance() ? AbilitySpec->GetPrimaryInstance() : AbilitySpec->Ability.Get();

	if ( Source->CanActivateAbility(AbilitySpecHandle, ASC->AbilityActorInfo.Get()) == false )
	{
		return nullptr;
	}

	return Source;
}

bool UYSActionJudge::CanRestart(const FGameplayAbilitySpec& AbilitySpec) const
{
	const UYSGameplayAbility* Ability = Cast<UYSGameplayAbility>(AbilitySpec.GetPrimaryInstance());

	if ( IsValid(Ability) == false || Ability->RestartInputState.IsNone() )
	{
		return false;
	}

	// 켜기 전에 끊는 것은 지금 몽타주를 도는 어빌리티뿐이다. 다른 어빌리티가 몽타주를 돌면 이쪽은 켜진 채로 남는다.
	if ( Ability->bCutAnimatingAbility == false || GetOwnerASC()->GetAnimatingAbility() != Ability )
	{
		return false;
	}

	const UYSInputStateMachineComponent* InputStateMachine = UYSInputStateMachineComponent::Get(GetOwnerASC()->GetOwner());

	if ( IsValid(InputStateMachine) == false || IsValid(InputStateMachine->CurrentInputState) == false )
	{
		return false;
	}

	return InputStateMachine->CurrentInputState->GetStateName() == Ability->RestartInputState;
}

bool UYSActionJudge::IsBoundOnCooldown(const FGameplayTag& Intent) const
{
	const UYSAbilitySystemComponent* ASC = GetOwnerASC();

	for ( const FGameplayAbilitySpecHandle& AbilitySpecHandle : ASC->AbilitySpecHandles )
	{
		const FGameplayAbilitySpec* AbilitySpec = ASC->FindAbilitySpecFromHandle(AbilitySpecHandle);

		if ( AbilitySpec == nullptr || AbilitySpec->Ability == nullptr )
		{
			continue;
		}

		if ( AbilitySpec->GetDynamicSpecSourceTags().HasTagExact(Intent) == false )
		{
			continue;
		}

		if ( AbilitySpec->Ability->CheckCooldown(AbilitySpecHandle, ASC->AbilityActorInfo.Get()) == false )
		{
			return true;
		}
	}

	return false;
}

const UYSAbilityPlaybackBase* UYSActionJudge::Preview(const TArray<FGameplayTag>& Intents) const
{
	UYSAbilitySystemComponent* ASC = GetOwnerASC();

	if ( Intents.Num() == 0 || IsValid(ASC) == false )
	{
		return nullptr;
	}

	// ① 입력 창 열림 · 늦은 입력은 보지 않는다. 창 밖 누름은 선입력으로 남았다가 창이 열리면 ① 로 들어간다.
	for ( const FGameplayAbilitySpecHandle& AbilitySpecHandle : ASC->AbilitySpecHandles )
	{
		const FGameplayAbilitySpec* AbilitySpec = ASC->FindAbilitySpecFromHandle(AbilitySpecHandle);
		UYSGameplayAbility* Ability = AbilitySpec != nullptr ? Cast<UYSGameplayAbility>(AbilitySpec->GetPrimaryInstance()) : nullptr;

		if ( IsValid(Ability) == false || Ability->IsActive() == false )
		{
			continue;
		}

		const UYSAbilityPlaybackBase* Node = nullptr;

		if ( Ability->PreviewInput(Intents[0], Node) )
		{
			return Node;
		}
	}

	// ②
	const UYSCharacterMovementComponent* Movement = UYSCharacterMovementComponent::Get(ASC->GetOwner());
	const bool bAirborne = IsValid(Movement) && Movement->IsFalling();

	for ( const FGameplayTag& Intent : Intents )
	{
		for ( const FGameplayAbilitySpecHandle& AbilitySpecHandle : ASC->AbilitySpecHandles )
		{
			const UYSGameplayAbility* Ability = Cast<UYSGameplayAbility>(FindStartable(AbilitySpecHandle, Intent, bAirborne));

			if ( IsValid(Ability) )
			{
				return Ability->PreviewStart(Intent, ASC->GetOwner());
			}
		}

		if ( IsBoundOnCooldown(Intent) )
		{
			return nullptr;
		}
	}

	return nullptr;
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

	UE_LOG(LogYSJudge, Log, TEXT("[판정] t=%.3f 끊음 어빌리티=%s"), ASC->GetWorld()->GetTimeSeconds(), *GetNameSafe(Previous->GetClass()));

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

		if ( IsValid(Ability) == false || Ability->IsActive() == false )
		{
			continue;
		}

		Ability->GetPlaybackMachine().HandleInputWindowClosed();
	}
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

const UYSGameplayAbility* UYSActionJudge::FindBoundAbility(const TArray<FGameplayTag>& Intents, FGameplayTag& OutIntent) const
{
	const UYSAbilitySystemComponent* ASC = GetOwnerASC();

	if ( IsValid(ASC) == false )
	{
		return nullptr;
	}

	for ( const FGameplayTag& Intent : Intents )
	{
		const FGameplayAbilitySpec* Bound = ASC->GetActivatableAbilities().FindByPredicate([&Intent](const FGameplayAbilitySpec& AbilitySpec)
		{
			return AbilitySpec.GetDynamicSpecSourceTags().HasTagExact(Intent);
		});

		if ( Bound != nullptr )
		{
			OutIntent = Intent;
			return Cast<UYSGameplayAbility>(Bound->Ability);
		}
	}

	return nullptr;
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
