// Fill out your copyright notice in the Description page of Project Settings.


#include "YSAbilitySystemComponent.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "YSDeveloperSettings.h"
#include "Ability/GameplayEffect/YSGE_LevelHpScale.h"
#include "Ability/YSActionJudge.h"
#include "Ability/YSGameplayAbility.h"
#include "Ability/YSGameplayEffectHandler.h"
#include "Character/YSCharacterPlayer.h"
#include "Character/AttributeSet/YSCharacterAttributeSetBase.h"
#include "Character/Components/YSCharacterMovementComponent.h"
#include "Character/Components/YSMemberStatComponent.h"
#include "Data/YSAbilityDataAsset.h"
#include "General/YSGameplayTag.h"
#include "General/YSGeneratedGameplayTags.h"
#include "General/YSStruct.h"
#include "Input/YSInputSaveData.h"
#include "Kismet/GameplayStatics.h"
#include "Library/YSBlueprintFunctionLibrary.h"
#include "TimerManager.h"
#include "Subsystem/YSRunSubsystem.h"
#include "Subsystem/YSSquadSubsystem.h"


UYSAbilitySystemComponent::UYSAbilitySystemComponent()
{

}

UYSAbilitySystemComponent* UYSAbilitySystemComponent::Get(AActor* Owner)
{
	UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Owner);

	if ( IsValid(ASC) == false )
		return nullptr;

	return Cast<UYSAbilitySystemComponent>(ASC);
}

void UYSAbilitySystemComponent::BeginPlay()
{
	Super::BeginPlay();
	OnGameplayEffectAppliedDelegateToSelf.AddUObject(this, &ThisClass::OnEffectAppliedToSelf);
}

void UYSAbilitySystemComponent::OnEffectAppliedToSelf(UAbilitySystemComponent* Source, const FGameplayEffectSpec& Spec, FActiveGameplayEffectHandle Handle)
{
	// 저스트 회피 판정 GE 는 YSTraceObject 가 공격자를 Instigator 로 넣어 건다. 그 순간이 공격자를 알 수 있는 유일한 지점이다.
	if ( Spec.GetDynamicAssetTags().HasTagExact(YSTags::Event_JustAvoid) == false )
		return;

	LastJustAvoidInstigator = Spec.GetContext().GetInstigator();
	bLastJustAvoidRanged = UYSBlueprintFunctionLibrary::IsRangedHit(Spec.GetContext());
}

void UYSAbilitySystemComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SaveInputBindings();
	Super::EndPlay(EndPlayReason);
}

void UYSAbilitySystemComponent::SaveInputBindings()
{
	AYSCharacterPlayer* Player = Cast<AYSCharacterPlayer>(GetOwner());
	if (IsValid(Player) == false)
	{
		return;
	}

	// 스쿼드 폰은 각자 EndPlay 를 맞아 필드 폰 한 번만 세 슬롯을 모아 저장한다. 스펙은 OnUnregister 에서 비워져 먼저 끝난 벤치 폰 스펙도 읽힌다.
	TArray<UYSAbilitySystemComponent*> Sources;
	const UYSSquadSubsystem* Squad = Player->GetGameInstance() ? Player->GetGameInstance()->GetSubsystem<UYSSquadSubsystem>() : nullptr;

	if (IsValid(Squad) && Squad->GetSlotCount() > 0)
	{
		if (Squad->GetActivePawn() != Player)
		{
			return;
		}

		for (int32 Index = 0; Index < Squad->GetSlotCount(); ++Index)
		{
			FYSCharacterInfo Definition;
			UYSAbilitySystemComponent* SlotASC = nullptr;

			if (Squad->GetSlotInfo(Index, Definition, SlotASC) && IsValid(SlotASC))
			{
				Sources.Add(SlotASC);
			}
		}
	}
	else
	{
		Sources.Add(this);
	}

	// 이번 스쿼드에 없는 캐릭터의 바인딩을 지우지 않도록 기존 저장에 덮어 쓴다.
	UYSInputSaveData* SaveGameInstance = Cast<UYSInputSaveData>(UGameplayStatics::LoadGameFromSlot(GetDefault<UYSDeveloperSettings>()->InputSaveSlotName, 0));
	if (IsValid(SaveGameInstance) == false)
	{
		SaveGameInstance = Cast<UYSInputSaveData>(UGameplayStatics::CreateSaveGameObject(UYSInputSaveData::StaticClass()));
	}

	if (IsValid(SaveGameInstance) == false)
	{
		return;
	}

	for (UYSAbilitySystemComponent* Source : Sources)
	{
		for ( FGameplayAbilitySpecHandle& AbilitySpecHandle : Source->AbilitySpecHandles )
		{
			FGameplayAbilitySpec* AbilitySpec = Source->FindAbilitySpecFromHandle(AbilitySpecHandle);

			if (AbilitySpec == nullptr || AbilitySpec->Ability == nullptr)
				continue;

			const FGameplayTagContainer InputTags = Source->GetInputTagsWithoutOverrides(*AbilitySpec);

			if (InputTags.IsEmpty())
				continue;

			FYSInputSaveDataMemeber InputSaveData(InputTags, AbilitySpec->Ability->GetClass(), Source->GetDataInputTag(AbilitySpec->Ability->GetClass()));
			SaveGameInstance->AddInputSaveData(InputSaveData);
		}
	}

	UGameplayStatics::SaveGameToSlot(SaveGameInstance, GetDefault<UYSDeveloperSettings>()->InputSaveSlotName, 0);
}

FGameplayTagContainer UYSAbilitySystemComponent::GetDataInputTag(const UClass* AbilityClass) const
{
	if (IsValid(GrantAbilityData) == false || AbilityClass == nullptr)
	{
		return FGameplayTagContainer();
	}

	for (const FYSGrantedAbilityData& GrantedAbilityData : GrantAbilityData->GetAllAbilities())
	{
		if (GrantedAbilityData.AbilityClass == AbilityClass)
		{
			return GrantedAbilityData.InputTag;
		}
	}

	return FGameplayTagContainer();
}

void UYSAbilitySystemComponent::OnGiveAbility(FGameplayAbilitySpec& AbilitySpec)
{
	Super::OnGiveAbility(AbilitySpec);

	// 차후 이 목록으로 어빌리티를 추적할 예정.
	AbilitySpecHandles.Emplace(AbilitySpec.Handle);
}

void UYSAbilitySystemComponent::GiveInitAbility()
{
	if ( IsValid(GrantAbilityData) == false || bInitAbilityGiven )
		return;

	bInitAbilityGiven = true;

	
	// 테스트 코드 나중에 바꿉시다.
	UYSInputSaveData* LoadedInput = Cast<UYSInputSaveData>(UGameplayStatics::LoadGameFromSlot(GetDefault<UYSDeveloperSettings>()->InputSaveSlotName, 0));
	
	bool bIsValidSaveData = IsValid(LoadedInput);
	
	for ( const FYSGrantedAbilityData& GrantedAbilityData : GrantAbilityData->GetAllAbilities())
	{
		FGameplayAbilitySpec AbilitySpec(GrantedAbilityData.AbilityClass, GrantedAbilityData.Level);

		bool bIsProcessed = false;
		if (bIsValidSaveData)
		{
			FGameplayTagContainer InputTag = LoadedInput->GetInputTagByAbilityClass(GrantedAbilityData.AbilityClass, GrantedAbilityData.InputTag);
			
			if ( InputTag.IsEmpty() == false )
			{
				bIsProcessed = true;
				AbilitySpec.GetDynamicSpecSourceTags().AppendTags(InputTag);
			}
		}
	
		if ( bIsProcessed == false && GrantedAbilityData.InputTag.IsEmpty() == false )
		{
			AbilitySpec.GetDynamicSpecSourceTags().AppendTags(GrantedAbilityData.InputTag);
		}	

		GiveAbility(AbilitySpec);
	}

	RefreshAbilityOverrides();
}

void UYSAbilitySystemComponent::SetAbilityOverrides(const TMap<FGameplayTag, TSubclassOf<UYSGameplayAbility>>& InOverrides)
{
	// 스탯 파츠만 바꿔도 여기로 온다. 같은 목록이면 쓰던 어빌리티를 끊지 않는다.
	if ( AbilityOverrides.OrderIndependentCompareEqual(InOverrides) )
	{
		return;
	}

	AbilityOverrides = InOverrides;
	RefreshAbilityOverrides();
}

void UYSAbilitySystemComponent::RefreshAbilityOverrides()
{
	// 벤치 대원은 첫 빙의 전에 파츠가 먼저 온다. 부여가 끝나면 GiveInitAbility 가 다시 부른다.
	if ( bInitAbilityGiven == false || ( AbilityOverrides.IsEmpty() && AppliedOverrides.IsEmpty() ) )
	{
		return;
	}

	for ( const FYSAppliedOverride& Applied : AppliedOverrides )
	{
		ClearAbility(Applied.GivenHandle);

		if ( FGameplayAbilitySpec* Base = FindAbilitySpecFromHandle(Applied.BaseHandle) )
		{
			Base->GetDynamicSpecSourceTags().AddTag(Applied.InputTag);
		}
	}

	AppliedOverrides.Reset();

	for ( const TPair<FGameplayTag, TSubclassOf<UYSGameplayAbility>>& Override : AbilityOverrides )
	{
		const FGameplayTag InputTag = Override.Key;

		FGameplayAbilitySpec* Base = ActivatableAbilities.Items.FindByPredicate([&InputTag](const FGameplayAbilitySpec& Spec)
		{
			return Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag);
		});

		if ( Base == nullptr || Override.Value == nullptr )
		{
			UE_LOG(LogTemp, Warning, TEXT("[어빌리티 교체] %s 입력에 묶인 어빌리티가 없거나 바꿀 어빌리티가 비었다."), *InputTag.ToString());
			continue;
		}

		Base->GetDynamicSpecSourceTags().RemoveTag(InputTag);

		// GiveAbility 가 목록을 늘리면 Base 포인터가 무효가 된다. 필요한 값을 먼저 옮긴다.
		FYSAppliedOverride Applied;
		Applied.InputTag = InputTag;
		Applied.BaseHandle = Base->Handle;

		FGameplayAbilitySpec NewSpec(Override.Value, Base->Level);
		NewSpec.GetDynamicSpecSourceTags().AddTag(InputTag);

		Applied.GivenHandle = GiveAbility(NewSpec);
		AppliedOverrides.Add(Applied);
	}

	OnAbilityOverridesChanged.Broadcast();
}

FGameplayTagContainer UYSAbilitySystemComponent::GetInputTagsWithoutOverrides(const FGameplayAbilitySpec& Spec) const
{
	FGameplayTagContainer Tags = Spec.GetDynamicSpecSourceTags();

	for ( const FYSAppliedOverride& Applied : AppliedOverrides )
	{
		if ( Applied.GivenHandle == Spec.Handle )
		{
			Tags.RemoveTag(Applied.InputTag);
		}
		else if ( Applied.BaseHandle == Spec.Handle )
		{
			Tags.AddTag(Applied.InputTag);
		}
	}

	return Tags;
}

void UYSAbilitySystemComponent::OnTagUpdated(const FGameplayTag& Tag, bool TagExists)
{
	Super::OnTagUpdated(Tag, TagExists);

	if ( Tag == YSTags::AcceptAbilityInput && TagExists == false )
	{
		GetActionJudge()->HandleInputWindowClosed();
	}

	if ( OnGameplayTagStateChanged.IsBound() )
	{
		OnGameplayTagStateChanged.Broadcast(Tag, TagExists);
	}
}

void UYSAbilitySystemComponent::AllocateSkillToAbilityTag(const FGameplayTag& SkillTag,
	const TSubclassOf<UGameplayAbility> AbilityClass)
{
	for ( FGameplayAbilitySpecHandle& AbilitySpecHandle : AbilitySpecHandles )
	{
		FGameplayAbilitySpec* AbilitySpec = FindAbilitySpecFromHandle(AbilitySpecHandle);

		if ( AbilitySpec == nullptr )
			continue;

		if ( AbilitySpec->GetDynamicSpecSourceTags().HasTagExact(SkillTag) )
		{
			AbilitySpec->GetDynamicSpecSourceTags().RemoveTag(SkillTag);
		}
			
		if ( AbilitySpec->Ability->GetClass() == AbilityClass )
		{
			AbilitySpec->GetDynamicSpecSourceTags().AddTag(SkillTag);
		}
	}
}

void UYSAbilitySystemComponent::ClearAirUsage()
{
	AirUsedHandles.Reset();
}


void UYSAbilitySystemComponent::OnRemoveAbility(FGameplayAbilitySpec& AbilitySpec)
{
	AbilitySpecHandles.Remove(AbilitySpec.Handle);
	Super::OnRemoveAbility(AbilitySpec);
}

void UYSAbilitySystemComponent::NotifyAbilityEnded(FGameplayAbilitySpecHandle Handle, UGameplayAbility* Ability, bool bWasCancelled)
{
	// 태그를 빼면 콜백이 이 목록을 다시 건드릴 수 있어, 먼저 떼어 낸 뒤 뺀다.
	TArray<FYSNotifyTagShare> Ended;

	for ( int32 Index = NotifyTagShares.Num() - 1; Index >= 0; --Index )
	{
		if ( NotifyTagShares[Index].Ability.Get() == Ability )
		{
			Ended.Add(MoveTemp(NotifyTagShares[Index]));
			NotifyTagShares.RemoveAt(Index);
		}
	}

	for ( const FYSNotifyTagShare& Share : Ended )
	{
		UE_LOG(LogYSJudge, Log, TEXT("[판정] t=%.3f 몫 정리 어빌리티=%s 태그=%s"), GetWorld()->GetTimeSeconds(), *GetNameSafe(Ability ? Ability->GetClass() : nullptr), *Share.Tags.ToStringSimple());
		RemoveLooseGameplayTags(Share.Tags);
	}

	Super::NotifyAbilityEnded(Handle, Ability, bWasCancelled);
}

UYSActionJudge* UYSAbilitySystemComponent::GetActionJudge()
{
	if ( ActionJudge == nullptr )
	{
		ActionJudge = NewObject<UYSActionJudge>(this);
	}

	return ActionJudge;
}

void UYSAbilitySystemComponent::AddNotifyTags(const UObject* Notify, int32 MontageInstanceID, const FGameplayTagContainer& Tags)
{
	if ( Tags.IsEmpty() )
	{
		return;
	}

	// 같은 몽타주가 겹쳐 돌면 애셋으로는 어느 재생인지 모른다. 어빌리티가 튼 그 재생일 때만 주인으로 적고, 밖에서 튼 몽타주는 노티파이 끝에서만 빠진다.
	const UAnimInstance* AnimInstance = AbilityActorInfo.IsValid() ? AbilityActorInfo->GetAnimInstance() : nullptr;
	const UAnimMontage* AbilityMontage = GetCurrentMontage();
	const FAnimMontageInstance* AbilityMontageInstance = ( IsValid(AnimInstance) && IsValid(AbilityMontage) ) ? AnimInstance->GetActiveInstanceForMontage(AbilityMontage) : nullptr;
	const bool bAbilityMontage = AbilityMontageInstance != nullptr && MontageInstanceID != INDEX_NONE && AbilityMontageInstance->GetInstanceID() == MontageInstanceID;
	UGameplayAbility* Owner = bAbilityMontage ? GetAnimatingAbility() : nullptr;

	FYSNotifyTagShare& Share = NotifyTagShares.AddDefaulted_GetRef();
	Share.Notify = Notify;
	Share.MontageInstanceID = MontageInstanceID;
	Share.Ability = Owner;
	Share.Tags = Tags;

	AddLooseGameplayTags(Tags);

	UE_LOG(LogYSJudge, Log, TEXT("[노티파이 태그] t=%.3f 붙음 태그=%s 주인=%s"), GetWorld()->GetTimeSeconds(), *Tags.ToStringSimple(), *GetNameSafe(Owner ? Owner->GetClass() : nullptr));
}

void UYSAbilitySystemComponent::RemoveNotifyTags(const UObject* Notify, int32 MontageInstanceID)
{
	const int32 Index = NotifyTagShares.IndexOfByPredicate([Notify, MontageInstanceID](const FYSNotifyTagShare& Share)
	{
		return Share.Notify.Get() == Notify && Share.MontageInstanceID == MontageInstanceID;
	});

	// 없으면 어빌리티가 끝날 때 이미 뺐다. 끊긴 몽타주의 노티파이 끝은 늦게 온다.
	if ( Index == INDEX_NONE )
	{
		UE_LOG(LogYSJudge, Log, TEXT("[노티파이 태그] t=%.3f 끝 — 몫 없음(이미 뺌)"), GetWorld()->GetTimeSeconds());
		return;
	}

	const FGameplayTagContainer Tags = NotifyTagShares[Index].Tags;
	UE_LOG(LogYSJudge, Log, TEXT("[노티파이 태그] t=%.3f 뗌 태그=%s"), GetWorld()->GetTimeSeconds(), *Tags.ToStringSimple());
	NotifyTagShares.RemoveAt(Index);
	RemoveLooseGameplayTags(Tags);
}

int32 UYSAbilitySystemComponent::HandleGameplayEvent(FGameplayTag EventTag, const FGameplayEventData* Payload)
{
	return HandleDamageEvent(EventTag, Payload, EYSDamageType::None);
}

int32 UYSAbilitySystemComponent::HandleDamageEvent(FGameplayTag EventTag, const FGameplayEventData* Payload, EYSDamageType DamageType)
{
	const int32 TriggeredCount = Super::HandleGameplayEvent(EventTag, Payload);

	if ( IsValid(GrantAbilityData) )
	{
		for ( const FYSPassiveEffectRow& Row : GrantAbilityData->GetPassiveEffects() )
		{
			if ( Row.Matches(EventTag, DamageType) )
			{
				ApplyEffectToSelf(Row.Effect);
			}
		}
	}

	for ( FYSPartPassive& Passive : PartPassives )
	{
		if ( Passive.Row.Matches(EventTag, DamageType) == false )
		{
			continue;
		}

		// 앞서 건 것을 빼고 다시 건다. 한 번에 여럿을 처치해도 배율이 쌓이지 않고 시간만 새로 잰다.
		RemoveActiveGameplayEffect(Passive.AppliedHandle);
		Passive.AppliedHandle = ApplyEffectToSelf(Passive.Row.Effect);
	}

	return TriggeredCount;
}

FActiveGameplayEffectHandle UYSAbilitySystemComponent::ApplyEffectToSelf(const FYSGameplayEffectHandler& Effect)
{
	const FGameplayEffectSpecHandle Spec = MakeOutgoingSpec(Effect.EffectClass, 1.f, MakeEffectContext());

	if ( Spec.IsValid() == false )
	{
		return FActiveGameplayEffectHandle();
	}

	// 수치 칸이 없거나 0 이면 0 을 곱한다. 최대 체력이 0 이 되어 쓰러지므로 걸지 않는다.
	for ( const FGameplayModifierInfo& Modifier : Spec.Data->Def->Modifiers )
	{
		if ( Modifier.ModifierMagnitude.GetMagnitudeCalculationType() != EGameplayEffectMagnitudeCalculation::SetByCaller )
		{
			continue;
		}

		const FGameplayTag Tag = Modifier.ModifierMagnitude.GetSetByCallerFloat().DataTag;

		if ( Tag.IsValid() && Effect.Magnitudes.FindRef(Tag) == 0.f )
		{
			UE_LOG(LogTemp, Warning, TEXT("[Stat] %s 의 %s 수치가 없거나 0 이라 걸지 않았다."), *GetNameSafe(Effect.EffectClass), *Tag.ToString());
			return FActiveGameplayEffectHandle();
		}
	}

	for ( const TPair<FGameplayTag, float>& Pair : Effect.Magnitudes )
	{
		Spec.Data->SetSetByCallerMagnitude(Pair.Key, Pair.Value);
	}

	return ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
}

void UYSAbilitySystemComponent::SetPartPassives(const TArray<FYSPassiveEffectRow>& Rows)
{
	for ( const FYSPartPassive& Passive : PartPassives )
	{
		RemoveActiveGameplayEffect(Passive.AppliedHandle);
	}

	PartPassives.Reset();

	for ( const FYSPassiveEffectRow& Row : Rows )
	{
		PartPassives.AddDefaulted_GetRef().Row = Row;
	}
}

bool UYSAbilitySystemComponent::TryResistFatalDamage()
{
	if ( bFatalResisted || IsValid(GrantAbilityData) == false )
	{
		return false;
	}

	const bool bHasFatalRow = GrantAbilityData->GetPassiveEffects().ContainsByPredicate([](const FYSPassiveEffectRow& Row)
	{
		return Row.Matches(YSTags::Event_OnFatal, EYSDamageType::None);
	});

	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	UYSRunSubsystem* Run = GameInstance ? GameInstance->GetSubsystem<UYSRunSubsystem>() : nullptr;
	const UYSMemberStatComponent* Stats = GetOwner()->FindComponentByClass<UYSMemberStatComponent>();
	const int32 MemberIndex = IsValid(Stats) ? Stats->GetMemberIndex() : INDEX_NONE;

	if ( bHasFatalRow == false || ( IsValid(Run) && Run->CanRevive(MemberIndex) == false ) )
	{
		return false;
	}

	// 이벤트를 처리하는 동안 또 맞아도 두 번 들어오지 않는다.
	bFatalResisted = true;

	FGameplayEventData EventData;
	EventData.EventTag = YSTags::Event_OnFatal;
	EventData.Instigator = GetOwner();
	EventData.Target = GetOwner();

	// 일어서는 어빌리티가 안 켜졌으면 쓰지 않은 것으로 두고 그대로 쓰러진다.
	if ( HandleGameplayEvent(YSTags::Event_OnFatal, &EventData) == 0 )
	{
		bFatalResisted = false;
		return false;
	}

	if ( IsValid(Run) )
	{
		Run->MarkRevived(MemberIndex);
		FatalHealHandle = GetGameplayAttributeValueChangeDelegate(UYSCharacterAttributeSetBase::GetHpAttribute()).AddUObject(this, &UYSAbilitySystemComponent::HandleHpChangedAfterFatal);
	}

	return true;
}

void UYSAbilitySystemComponent::HandleHpChangedAfterFatal(const FOnAttributeChangeData& Data)
{
	// 1 에서 붙잡는 변경도 여기로 온다.
	if ( Data.NewValue <= FMath::Max(Data.OldValue, 1.f) )
	{
		return;
	}

	GetGameplayAttributeValueChangeDelegate(UYSCharacterAttributeSetBase::GetHpAttribute()).Remove(FatalHealHandle);
	FatalHealHandle.Reset();

	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;

	// 부활 기록은 체력 1 일 때 저장됐다. 다시 저장하지 않으면 이어 할 때 1 로 시작한다.
	if ( UYSRunSubsystem* Run = GameInstance ? GameInstance->GetSubsystem<UYSRunSubsystem>() : nullptr )
	{
		Run->RequestSave();
	}
}

bool UYSAbilitySystemComponent::AreInputAbilitiesOnCooldown(const FGameplayTagContainer& InputTags) const
{
	bool bAnyBound = false;

	for ( const FGameplayAbilitySpecHandle& AbilitySpecHandle : AbilitySpecHandles )
	{
		const FGameplayAbilitySpec* AbilitySpec = FindAbilitySpecFromHandle(AbilitySpecHandle);

		if ( AbilitySpec == nullptr || AbilitySpec->Ability == nullptr || AbilitySpec->GetDynamicSpecSourceTags().HasAnyExact(InputTags) == false )
			continue;

		bAnyBound = true;

		if ( AbilitySpec->Ability->CheckCooldown(AbilitySpecHandle, AbilityActorInfo.Get()) )
			return false;
	}

	return bAnyBound;
}

bool UYSAbilitySystemComponent::IsOnCooldown(TSubclassOf<UGameplayAbility> Ability, int32 MaxCharges) const
{
	return GetRechargingCount(Ability) >= FMath::Max(MaxCharges, 1);
}

const FYSCooldownEntry* UYSAbilitySystemComponent::FindCooldownEntry(TSubclassOf<UGameplayAbility> Ability) const
{
	return CooldownEntries.FindByPredicate([Ability](const FYSCooldownEntry& Entry)
	{
		return IsCooldownEntryOf(Entry, Ability);
	});
}

FYSCooldownEntry* UYSAbilitySystemComponent::FindCooldownEntry(TSubclassOf<UGameplayAbility> Ability)
{
	return CooldownEntries.FindByPredicate([Ability](const FYSCooldownEntry& Entry)
	{
		return IsCooldownEntryOf(Entry, Ability);
	});
}

FName UYSAbilitySystemComponent::GetCooldownGroup(TSubclassOf<UGameplayAbility> Ability)
{
	if ( Ability == nullptr )
	{
		return NAME_None;
	}

	const UYSGameplayAbility* AbilityCDO = Cast<UYSGameplayAbility>(Ability->GetDefaultObject());

	if ( IsValid(AbilityCDO) == false )
	{
		return NAME_None;
	}

	return AbilityCDO->GetCooldownGroup();
}

bool UYSAbilitySystemComponent::IsCooldownEntryOf(const FYSCooldownEntry& Entry, TSubclassOf<UGameplayAbility> Ability)
{
	const FName Group = GetCooldownGroup(Ability);

	if ( Group.IsNone() )
	{
		return Entry.CooldownGroup.IsNone() && Entry.AbilityClass == Ability;
	}

	return Entry.CooldownGroup == Group;
}

bool UYSAbilitySystemComponent::SharesCooldown(TSubclassOf<UGameplayAbility> A, TSubclassOf<UGameplayAbility> B) const
{
	if ( A == B )
	{
		return true;
	}

	const FName Group = GetCooldownGroup(A);
	return Group.IsNone() == false && Group == GetCooldownGroup(B);
}

float UYSAbilitySystemComponent::GetNextRechargeEndTime(TSubclassOf<UGameplayAbility> Ability) const
{
	const FYSCooldownEntry* Entry = FindCooldownEntry(Ability);

	if ( Entry == nullptr )
	{
		return 0.f;
	}

	const float Now = GetWorld()->GetTimeSeconds();

	for ( const float EndTime : Entry->RechargeEndTimes )
	{
		if ( EndTime > Now )
		{
			return EndTime;
		}
	}

	return 0.f;
}

float UYSAbilitySystemComponent::GetRechargeDuration(TSubclassOf<UGameplayAbility> Ability) const
{
	const FYSCooldownEntry* Entry = FindCooldownEntry(Ability);
	return Entry ? Entry->RechargeDuration : 0.f;
}

int32 UYSAbilitySystemComponent::GetRechargingCount(TSubclassOf<UGameplayAbility> Ability) const
{
	const FYSCooldownEntry* Entry = FindCooldownEntry(Ability);

	if ( Entry == nullptr )
	{
		return 0;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	int32 Count = 0;

	for ( const float EndTime : Entry->RechargeEndTimes )
	{
		if ( EndTime > Now )
		{
			++Count;
		}
	}

	return Count;
}

void UYSAbilitySystemComponent::StartCoolDown(TSubclassOf<UGameplayAbility> Ability, float Duration)
{
	FYSCooldownEntry* Entry = FindCooldownEntry(Ability);

	if ( Entry == nullptr )
	{
		Entry = &CooldownEntries.Add_GetRef(FYSCooldownEntry{ Ability, GetCooldownGroup(Ability) });
	}

	const float Now = GetWorld()->GetTimeSeconds();
	Entry->RechargeEndTimes.RemoveAll([Now](const float EndTime)
	{
		return EndTime <= Now;
	});

	// 충전은 한 칸씩 차례로 찬다. 앞 칸이 다 차야 다음 칸이 차기 시작한다.
	const float StartTime = Entry->RechargeEndTimes.Num() > 0 ? Entry->RechargeEndTimes.Last() : Now;
	Entry->RechargeEndTimes.Add(StartTime + Duration);
	Entry->RechargeDuration = Duration;

	ScheduleRechargeTimer(Ability);
	OnCooldownChanged.Broadcast(Ability);
}

void UYSAbilitySystemComponent::ScheduleRechargeTimer(TSubclassOf<UGameplayAbility> Ability)
{
	FYSCooldownEntry* Entry = FindCooldownEntry(Ability);

	UWorld* World = GetWorld();

	if ( Entry == nullptr || IsValid(World) == false )
	{
		return;
	}

	const float NextEndTime = GetNextRechargeEndTime(Ability);

	if ( NextEndTime <= 0.f )
	{
		World->GetTimerManager().ClearTimer(Entry->RechargeTimer);
		return;
	}

	World->GetTimerManager().SetTimer(Entry->RechargeTimer, FTimerDelegate::CreateWeakLambda(this, [this, Ability]()
	{
		ScheduleRechargeTimer(Ability);
		OnCooldownChanged.Broadcast(Ability);
	}), FMath::Max(NextEndTime - World->GetTimeSeconds(), KINDA_SMALL_NUMBER), false);
}

void UYSAbilitySystemComponent::ApplyStatInitialization()
{
	// 교대로 다시 빙의될 때 HP 가 가득 차거나 초기화 GE 가 겹쳐 쌓이지 않게 한다.
	if ( bStatInitialized )
	{
		return;
	}

	AYSCharacterBase* CharacterBase = GetOwner<AYSCharacterBase>();
	
	if ( IsValid(CharacterBase) == false )
	{
		return;
	}

	const FYSCharacterInfo* CharacterInfo = CharacterBase->GetCharacterInfo();
	
	if ( CharacterInfo == nullptr )
	{
		return;
	}

	const UYSDeveloperSettings* DeveloperSettings = GetDefault<UYSDeveloperSettings>();
	if ( DeveloperSettings == nullptr )
	{
		return;
	}

	const FGameplayEffectContextHandle Context = MakeEffectContext();
	const FGameplayEffectSpecHandle Spec = MakeOutgoingSpec(DeveloperSettings->StatInitEffect, 1.f, Context);
	if (!Spec.IsValid())
	{
		return;
	}
	
	const FYSStatBlock& Stats = CharacterInfo->Stats;
	Spec.Data->SetSetByCallerMagnitude(YSTags::Data_Stat_HP,  Stats.HP);
	Spec.Data->SetSetByCallerMagnitude(YSTags::Data_Stat_MEL, Stats.MEL);
	Spec.Data->SetSetByCallerMagnitude(YSTags::Data_Stat_RNG, Stats.RNG);
	Spec.Data->SetSetByCallerMagnitude(YSTags::Data_Stat_AGI, Stats.AGI);
	Spec.Data->SetSetByCallerMagnitude(YSTags::Data_Stat_SYN, Stats.SYN);
	Spec.Data->SetSetByCallerMagnitude(YSTags::Data_Stat_SCL, Stats.SCL);
	Spec.Data->SetSetByCallerMagnitude(YSTags::Data_Stat_RangeAttackCount, CharacterInfo->MaxRangeAttackCount);

	ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
	bStatInitialized = true;
	ApplyDerivedStats(true);
	ApplyLevelHpScale();
	ApplyResourceRecharge(CharacterInfo);
}

void UYSAbilitySystemComponent::ApplyLevelHpScale(bool bRefillHp)
{
	// 시작에 한 번만 건다. 다시 걸면 배율이 겹쳐 곱해진다.
	if ( LevelHpScaleHandle.IsValid() )
	{
		return;
	}

	const UYSDeveloperSettings* DeveloperSettings = GetDefault<UYSDeveloperSettings>();
	const float Scale = DeveloperSettings ? DeveloperSettings->GetLevelHpScale(GetWorld()) : 1.f;

	// 0 이하를 곱하면 체력이 0 이 되어 바로 쓰러진다.
	if (Scale <= 0.f || FMath::IsNearlyEqual(Scale, 1.f))
	{
		return;
	}

	const FGameplayEffectSpecHandle Spec = MakeOutgoingSpec(UYSGE_LevelHpScale::StaticClass(), 1.f, MakeEffectContext());

	if ( Spec.IsValid() == false )
	{
		return;
	}

	Spec.Data->SetSetByCallerMagnitude(UYSGE_LevelHpScale::ScaleName, Scale);
	LevelHpScaleHandle = ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());

	if (bRefillHp == false)
	{
		return;
	}

	if (UYSCharacterAttributeSetBase* AttributeSet =
			const_cast<UYSCharacterAttributeSetBase*>(GetSet<UYSCharacterAttributeSetBase>()))
	{
		AttributeSet->SetHp(AttributeSet->GetMaxHp());
	}
}

void UYSAbilitySystemComponent::ApplyResourceRecharge(const FYSCharacterInfo* CharacterInfo)
{
	if (CharacterInfo == nullptr || CharacterInfo->ResourceRechargeEffect == nullptr)
	{
		return;
	}

	// PossessedBy는 교대마다 불린다. 가드가 없으면 충전 GE가 교대 횟수만큼 쌓인다.
	if (ResourceRechargeHandle.IsValid())
	{
		return;
	}

	const FGameplayEffectContextHandle Context = MakeEffectContext();
	const FGameplayEffectSpecHandle Spec = MakeOutgoingSpec(CharacterInfo->ResourceRechargeEffect, 1.f, Context);

	if (Spec.IsValid() == false)
	{
		return;
	}

	ResourceRechargeHandle = ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
}

void UYSAbilitySystemComponent::ApplyDerivedStats(bool bRefillHp)
{
	const AYSCharacterBase* CharacterBase = GetOwner<AYSCharacterBase>();

	if ( IsValid(CharacterBase) == false )
	{
		return;
	}

	const FYSCharacterInfo* CharacterInfo = CharacterBase->GetCharacterInfo();

	const UYSDeveloperSettings* DeveloperSettings = GetDefault<UYSDeveloperSettings>();
	if ( CharacterInfo == nullptr || DeveloperSettings == nullptr || !DeveloperSettings->StatDeriveEffect )
	{
		return;
	}

	const FGameplayEffectContextHandle Context = MakeEffectContext();
	const FGameplayEffectSpecHandle Spec = MakeOutgoingSpec(DeveloperSettings->StatDeriveEffect, 1.f, Context);

	if (!Spec.IsValid())
	{
		return;
	}

	ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());

	if (!bRefillHp)
	{
		return;
	}
	
	if (UYSCharacterAttributeSetBase* AttributeSet =
			const_cast<UYSCharacterAttributeSetBase*>(GetSet<UYSCharacterAttributeSetBase>()))
	{
		AttributeSet->SetHp(AttributeSet->GetMaxHp());
		AttributeSet->SetRangeAttackCount(AttributeSet->GetMaxRangeAttackCount());
	}
}

void UYSAbilitySystemComponent::RefreshDerivedStats()
{
	// 레벨 배율은 수정치로 남아 있어 다시 곱하지 않는다. 최대 체력이 배율 없는 값으로 잠깐 내려가지 않는다.
	ApplyDerivedStats(false);
}

