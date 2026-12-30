#include "Character/Components/YSMemberStatComponent.h"

#include "GameplayEffect.h"
#include "YSAbilitySystemComponent.h"
#include "Ability/YSGameplayAbility.h"
#include "Ability/YSGameplayEffectHandler.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Growth/YSGrowthSubsystem.h"
#include "Parts/YSInventorySubsystem.h"
#include "Subsystem/YSRunSubsystem.h"

UYSMemberStatComponent::UYSMemberStatComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UYSMemberStatComponent::InitializeForMember(int32 InMemberIndex)
{
	// 두 번 불려도 구독과 핸들이 겹치지 않게 비우고 시작한다.
	UnbindSources();
	MemberIndex = InMemberIndex;
	BindSources();

	// 출처마다 갱신하지 않고 다 건 뒤 한 번만 파생 스탯을 갱신한다.
	for ( const EYSStatSource Source : TEnumRange<EYSStatSource>() )
	{
		RefreshSource(Source, false);
	}

	RefreshPartAbilities();

	if ( UYSAbilitySystemComponent* ASC = GetASC() )
	{
		ASC->RefreshDerivedStats();
	}
}

int32 UYSMemberStatComponent::GetAppliedCount(EYSStatSource Source) const
{
	const TArray<FActiveGameplayEffectHandle>* Handles = AppliedHandles.Find(Source);
	return Handles ? Handles->Num() : 0;
}

void UYSMemberStatComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindSources();
	Super::EndPlay(EndPlayReason);
}

void UYSMemberStatComponent::BindSources()
{
	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;

	if ( GameInstance == nullptr )
	{
		return;
	}

	if ( UYSRunSubsystem* Run = GameInstance->GetSubsystem<UYSRunSubsystem>() )
	{
		RunEffectsHandle = Run->OnRunEffectsChanged.AddUObject(this, &ThisClass::HandleRunEffectsChanged);
	}

	if ( UYSInventorySubsystem* Inventory = GameInstance->GetSubsystem<UYSInventorySubsystem>() )
	{
		PartsHandle = Inventory->OnMemberPartsChanged.AddUObject(this, &ThisClass::HandleMemberPartsChanged);
	}

	if ( UYSGrowthSubsystem* Growth = GameInstance->GetSubsystem<UYSGrowthSubsystem>() )
	{
		CardsHandle = Growth->OnMemberCardsChanged.AddUObject(this, &ThisClass::HandleMemberCardsChanged);
	}
}

void UYSMemberStatComponent::UnbindSources()
{
	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;

	if ( GameInstance == nullptr )
	{
		return;
	}

	if ( UYSRunSubsystem* Run = GameInstance->GetSubsystem<UYSRunSubsystem>() )
	{
		Run->OnRunEffectsChanged.Remove(RunEffectsHandle);
	}

	if ( UYSInventorySubsystem* Inventory = GameInstance->GetSubsystem<UYSInventorySubsystem>() )
	{
		Inventory->OnMemberPartsChanged.Remove(PartsHandle);
	}

	if ( UYSGrowthSubsystem* Growth = GameInstance->GetSubsystem<UYSGrowthSubsystem>() )
	{
		Growth->OnMemberCardsChanged.Remove(CardsHandle);
	}
}

void UYSMemberStatComponent::SetSourceEffects(EYSStatSource Source, const TArray<FYSGameplayEffectHandler>& Effects, bool bRefreshDerived)
{
	UYSAbilitySystemComponent* ASC = GetASC();

	if ( IsValid(ASC) == false )
	{
		return;
	}

	// 새 목록을 먼저 걸고 옛 효과를 뺀다. 먼저 빼면 최대 체력이 잠깐 내려가 체력이 깎인 채 남는다.
	TArray<FActiveGameplayEffectHandle> NewHandles;

	for ( const FYSGameplayEffectHandler& Effect : Effects )
	{
		if ( Effect.EffectClass == nullptr )
		{
			continue;
		}

		// 빼고 다시 거는 길이라 무한 지속만 받는다. 즉시 효과를 다시 걸면 값이 두 번 오른다.
		if ( Effect.EffectClass->GetDefaultObject<UGameplayEffect>()->DurationPolicy != EGameplayEffectDurationType::Infinite )
		{
			UE_LOG(LogTemp, Warning, TEXT("[Stat] %s 출처의 %s 가 무한 지속이 아니라 걸지 않았다."), *UEnum::GetValueAsString(Source), *GetNameSafe(Effect.EffectClass));
			continue;
		}

		const FActiveGameplayEffectHandle Handle = ASC->ApplyEffectToSelf(Effect);

		if ( Handle.IsValid() )
		{
			NewHandles.Add(Handle);
		}
	}

	TArray<FActiveGameplayEffectHandle>& Handles = AppliedHandles.FindOrAdd(Source);

	for ( const FActiveGameplayEffectHandle& Handle : Handles )
	{
		ASC->RemoveActiveGameplayEffect(Handle);
	}

	Handles = MoveTemp(NewHandles);

	UE_LOG(LogTemp, Log, TEXT("[Stat] 대원 %d %s 출처 효과 %d개"), MemberIndex, *UEnum::GetValueAsString(Source), Handles.Num());

	if ( bRefreshDerived )
	{
		ASC->RefreshDerivedStats();
	}
}

void UYSMemberStatComponent::RefreshSource(EYSStatSource Source, bool bRefreshDerived)
{
	if ( MemberIndex == INDEX_NONE )
	{
		return;
	}

	TArray<FYSGameplayEffectHandler> Effects;
	GatherEffects(Source, Effects);
	SetSourceEffects(Source, Effects, bRefreshDerived);
}

void UYSMemberStatComponent::GatherEffects(EYSStatSource Source, TArray<FYSGameplayEffectHandler>& OutEffects) const
{
	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;

	if ( GameInstance == nullptr )
	{
		return;
	}

	switch ( Source )
	{
	case EYSStatSource::Run:
		if ( const UYSRunSubsystem* Run = GameInstance->GetSubsystem<UYSRunSubsystem>() )
		{
			for ( const TSoftClassPtr<UGameplayEffect>& Effect : Run->GetRunEffects() )
			{
				OutEffects.AddDefaulted_GetRef().EffectClass = Effect.LoadSynchronous();
			}
		}
		break;

	case EYSStatSource::Parts:
		if ( const UYSInventorySubsystem* Inventory = GameInstance->GetSubsystem<UYSInventorySubsystem>() )
		{
			Inventory->GetMemberEffects(MemberIndex, OutEffects);
		}
		break;

	case EYSStatSource::Growth:
		if ( const UYSGrowthSubsystem* Growth = GameInstance->GetSubsystem<UYSGrowthSubsystem>() )
		{
			TArray<TSubclassOf<UGameplayEffect>> CardEffects;
			Growth->GetMemberEffects(MemberIndex, CardEffects);

			for ( const TSubclassOf<UGameplayEffect>& Effect : CardEffects )
			{
				OutEffects.AddDefaulted_GetRef().EffectClass = Effect;
			}
		}
		break;

	default:
		break;
	}
}

void UYSMemberStatComponent::HandleRunEffectsChanged()
{
	RefreshSource(EYSStatSource::Run, true);
}

void UYSMemberStatComponent::HandleMemberPartsChanged(int32 ChangedMember)
{
	if ( ChangedMember != MemberIndex )
	{
		return;
	}

	RefreshSource(EYSStatSource::Parts, true);
	RefreshPartAbilities();
}

void UYSMemberStatComponent::HandleMemberCardsChanged(int32 ChangedMember)
{
	if ( ChangedMember != MemberIndex )
	{
		return;
	}

	RefreshSource(EYSStatSource::Growth, true);
}

void UYSMemberStatComponent::RefreshPartAbilities()
{
	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UYSInventorySubsystem* Inventory = GameInstance ? GameInstance->GetSubsystem<UYSInventorySubsystem>() : nullptr;
	UYSAbilitySystemComponent* ASC = GetASC();

	if ( IsValid(Inventory) == false || IsValid(ASC) == false )
	{
		return;
	}

	TMap<FGameplayTag, TSubclassOf<UYSGameplayAbility>> Overrides;
	Inventory->GetMemberAbilityOverrides(MemberIndex, Overrides);
	ASC->SetAbilityOverrides(Overrides);

	TArray<FYSPassiveEffectRow> Passives;
	Inventory->GetMemberPassives(MemberIndex, Passives);
	ASC->SetPartPassives(Passives);
}

UYSAbilitySystemComponent* UYSMemberStatComponent::GetASC() const
{
	const AActor* Owner = GetOwner();
	return Owner ? Owner->FindComponentByClass<UYSAbilitySystemComponent>() : nullptr;
}
