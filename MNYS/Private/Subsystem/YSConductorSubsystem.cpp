// Fill out your copyright notice in the Description page of Project Settings.


#include "Subsystem/YSConductorSubsystem.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "YSAbilitySystemComponent.h"
#include "Character/AttributeSet/YSCharacterAttributeSetBase.h"
#include "Character/Components/YSCombatTargetComponent.h"
#include "Data/YSAbilityDataAsset.h"
#include "Data/YSConductorTuning.h"
#include "GameFramework/PlayerController.h"
#include "General/YSGameplayTag.h"
#include "General/YSStruct.h"
#include "Subsystem/YSCombatEventSubsystem.h"
#include "Subsystem/Conductor/YSConductorAttention.h"
#include "Subsystem/Conductor/YSConductorMetrics.h"
#include "Subsystem/Conductor/YSConductorPermitPool.h"
#include "Subsystem/Conductor/YSConductorSlots.h"

UYSConductorSubsystem* UYSConductorSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = IsValid(WorldContextObject) ? WorldContextObject->GetWorld() : nullptr;

	if ( IsValid(World) == false )
	{
		return nullptr;
	}

	return World->GetSubsystem<UYSConductorSubsystem>();
}

bool UYSConductorSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UYSConductorSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// 소프트 참조로 읽은 애셋은 쥐고 있지 않으면 GC 로 사라진다.
	Tuning = UYSConductorTuning::Get();

	Slots = NewObject<UYSConductorSlots>(this);
	Attention = NewObject<UYSConductorAttention>(this);
	BeatPool = NewObject<UYSConductorBeatPool>(this);
	Pools.Add(BeatPool);
	Pools.Add(NewObject<UYSConductorJabPool>(this));
	Metrics = NewObject<UYSConductorMetrics>(this);
}

void UYSConductorSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	UYSCombatEventSubsystem* Hub = UYSCombatEventSubsystem::Get(&InWorld);

	if ( IsValid(Hub) == false )
	{
		return;
	}

	DefeatedHandle = Hub->OnActorDefeated.AddUObject(this, &ThisClass::HandleActorDefeated);
}

void UYSConductorSubsystem::Deinitialize()
{
	TArray<TWeakObjectPtr<APawn>> Registered;

	for ( const FYSConductorMember& Member : Members )
	{
		Registered.Add(Member.Pawn);
	}

	for ( const TWeakObjectPtr<APawn>& Pawn : Registered )
	{
		Unregister(Pawn.Get());
	}

	Members.Reset();
	UnbindPlayerPawn();
	UnbindTargetComponent();

	if ( UYSCombatEventSubsystem* Hub = UYSCombatEventSubsystem::Get(GetWorld()) )
	{
		Hub->OnActorDefeated.Remove(DefeatedHandle);
	}

	Super::Deinitialize();
}

void UYSConductorSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	AccumulatedTime += DeltaTime;

	if ( AccumulatedTime < GetTuning().TickInterval )
	{
		return;
	}

	const float StepTime = AccumulatedTime;
	AccumulatedTime = 0.f;

	if ( Members.Num() == 0 )
	{
		return;
	}

	Step(StepTime);
}

void UYSConductorSubsystem::Register(APawn* Pawn, int32 WeightOverride)
{
	if ( IsValid(Pawn) == false || FindMember(Pawn) != nullptr )
	{
		return;
	}

	FYSConductorMember& Member = Members.AddDefaulted_GetRef();
	Member.Pawn = Pawn;
	Member.Weight = UYSConductorSlots::ComputeWeight(Pawn, WeightOverride, GetTuning());
	Member.LastTargetedTime = Now();

	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn);

	if ( IsValid(ASC) == false )
	{
		return;
	}

	const TWeakObjectPtr<APawn> WeakPawn = Pawn;
	Member.ASC = ASC;
	Member.ActivatedHandle = ASC->AbilityActivatedCallbacks.AddUObject(this, &ThisClass::HandleAbilityActivated, WeakPawn);
	Member.EndedHandle = ASC->OnAbilityEnded.AddUObject(this, &ThisClass::HandleAbilityEnded, WeakPawn);
	Member.HpHandle = ASC->GetGameplayAttributeValueChangeDelegate(UYSCharacterAttributeSetBase::GetHpAttribute()).AddUObject(this, &ThisClass::HandleMemberHpChanged, WeakPawn);
	Member.HitHandle = ASC->GenericGameplayEventCallbacks.FindOrAdd(YSTags::Event_OnHit).AddUObject(this, &ThisClass::HandleMemberHit, WeakPawn);
}

void UYSConductorSubsystem::Unregister(APawn* Pawn)
{
	const int32 Index = Members.IndexOfByPredicate([Pawn](const FYSConductorMember& Member) { return Member.Pawn.Get() == Pawn; });

	if ( IsValid(Pawn) == false || Index == INDEX_NONE )
	{
		return;
	}

	FYSConductorMember& Member = Members[Index];

	if ( UAbilitySystemComponent* ASC = Member.ASC.Get() )
	{
		ASC->AbilityActivatedCallbacks.Remove(Member.ActivatedHandle);
		ASC->OnAbilityEnded.Remove(Member.EndedHandle);
		ASC->GetGameplayAttributeValueChangeDelegate(UYSCharacterAttributeSetBase::GetHpAttribute()).Remove(Member.HpHandle);

		if ( FGameplayEventMulticastDelegate* HitDelegate = ASC->GenericGameplayEventCallbacks.Find(YSTags::Event_OnHit) )
		{
			HitDelegate->Remove(Member.HitHandle);
		}
	}

	Slots->Release(Member);

	for ( UYSConductorPermitPool* Pool : Pools )
	{
		TArray<FYSConductorPermitHolder> Ended;
		Pool->RemoveOwner(Pawn, Now(), Ended);
		Metrics->RecordEnded(Pool->GetPermit(), Ended, Now());
	}

	Members.RemoveAt(Index);
}

bool UYSConductorSubsystem::HasPermit(const AActor* Actor, EYSConductorPermit Permit) const
{
	const UYSConductorPermitPool* Pool = FindPool(Permit);
	return Pool != nullptr && Pool->Grants(Actor);
}

bool UYSConductorSubsystem::GetWaitLocation(const APawn* Pawn, FVector& OutLocation) const
{
	const FYSConductorMember* Member = Members.FindByPredicate([Pawn](const FYSConductorMember& Each) { return Each.Pawn.Get() == Pawn; });

	if ( IsValid(Pawn) == false || Member == nullptr )
	{
		return false;
	}

	return Slots->GetWaitLocation(*Member, PlayerPawn.Get(), GetTuning().OuterBandRadius, OutLocation);
}

const TArray<FYSConductorSlot>& UYSConductorSubsystem::GetSlots() const
{
	return Slots->GetSlots();
}

const FYSConductorPermitHolder* UYSConductorSubsystem::FindHolder(const AActor* Actor, EYSConductorPermit Permit) const
{
	const UYSConductorPermitPool* Pool = FindPool(Permit);
	return Pool != nullptr ? Pool->Find(Actor) : nullptr;
}

int32 UYSConductorSubsystem::CountHolders(EYSConductorPermit Permit) const
{
	const UYSConductorPermitPool* Pool = FindPool(Permit);
	return Pool != nullptr ? Pool->Num() : 0;
}

const UYSConductorTuning& UYSConductorSubsystem::GetTuning() const
{
	return IsValid(Tuning) ? *Tuning : *GetDefault<UYSConductorTuning>();
}

void UYSConductorSubsystem::Step(float DeltaTime)
{
	Members.RemoveAll([](const FYSConductorMember& Member) { return Member.Pawn.IsValid() == false; });

	RefreshPlayer();

	const FYSConductorFrame Frame = MakeFrame(DeltaTime);

	Slots->Update(Members, CollectHolders(nullptr, true), Frame);
	Attention->Update(Members, Frame);

	for ( UYSConductorPermitPool* Pool : Pools )
	{
		TArray<FYSConductorPermitHolder> Ended;
		Pool->Update(Members, CollectHolders(Pool, false), Frame, Ended);
		Metrics->RecordEnded(Pool->GetPermit(), Ended, Frame.Now);
	}
}

void UYSConductorSubsystem::RefreshPlayer()
{
	APlayerController* Controller = GetWorld()->GetFirstPlayerController();

	if ( Controller != BoundController.Get() || BoundTargetComponent.IsValid() == false )
	{
		UnbindTargetComponent();
		BoundController = Controller;

		if ( UYSCombatTargetComponent* TargetComponent = UYSCombatTargetComponent::Get(Controller) )
		{
			BoundTargetComponent = TargetComponent;
			TargetComponent->OnTargetChanged.AddUniqueDynamic(this, &ThisClass::HandleTargetChanged);
			TargetComponent->OnLockOnChanged.AddUniqueDynamic(this, &ThisClass::HandleLockOnChanged);
			CurrentTarget = TargetComponent->GetCurrentTarget();
			LockedTarget = TargetComponent->GetLockedTarget();
		}
	}

	APawn* Pawn = IsValid(Controller) ? Controller->GetPawn() : nullptr;

	if ( Pawn != PlayerPawn.Get() )
	{
		UnbindPlayerPawn();
		BindPlayerPawn(Pawn);
	}
}

FYSConductorFrame UYSConductorSubsystem::MakeFrame(float DeltaTime) const
{
	FYSConductorFrame Frame;
	Frame.Tuning = &GetTuning();
	Frame.Controller = BoundController.Get();
	Frame.Player = PlayerPawn.Get();
	Frame.CurrentTarget = CurrentTarget.Get();
	Frame.LockedTarget = LockedTarget.Get();
	Frame.Now = Now();
	Frame.DeltaTime = DeltaTime;
	Frame.LastBeatAttackStartTime = BeatPool->GetLastAttackStartTime();
	return Frame;
}

TSet<const APawn*> UYSConductorSubsystem::CollectHolders(const UYSConductorPermitPool* Except, bool bAttackingOnly) const
{
	TSet<const APawn*> Result;

	for ( const UYSConductorPermitPool* Pool : Pools )
	{
		if ( Pool == Except )
		{
			continue;
		}

		for ( const FYSConductorPermitHolder& Holder : Pool->GetHolders() )
		{
			const bool bCounts = bAttackingOnly ? Holder.Phase == EYSPermitPhase::Attacking : Holder.GrantsPermit();

			if ( bCounts )
			{
				Result.Add(Holder.Owner.Get());
			}
		}
	}

	return Result;
}

UYSConductorPermitPool* UYSConductorSubsystem::FindPool(EYSConductorPermit Permit) const
{
	const TObjectPtr<UYSConductorPermitPool>* Pool = Pools.FindByPredicate([Permit](const UYSConductorPermitPool* Each) { return Each->GetPermit() == Permit; });
	return Pool != nullptr ? Pool->Get() : nullptr;
}

FYSConductorMember* UYSConductorSubsystem::FindMember(const AActor* Actor)
{
	if ( IsValid(Actor) == false )
	{
		return nullptr;
	}

	return Members.FindByPredicate([Actor](const FYSConductorMember& Member) { return Member.Pawn.Get() == Actor; });
}

bool UYSConductorSubsystem::IsDodgeAbility(const UGameplayAbility* Ability) const
{
	UYSAbilitySystemComponent* ASC = Cast<UYSAbilitySystemComponent>(PlayerASC.Get());

	if ( IsValid(Ability) == false || IsValid(ASC) == false )
	{
		return false;
	}

	const UYSAbilityDataAsset* AbilityData = UYSAbilityDataAsset::GetDataAssetFromAbilitySystemComponent(ASC);

	if ( IsValid(AbilityData) == false )
	{
		return false;
	}

	for ( const FYSGrantedAbilityData& Granted : AbilityData->GetAllAbilities() )
	{
		if ( Granted.SkillType == EYSSkillType::JustAvoid && Ability->GetClass() == Granted.AbilityClass.Get() )
		{
			return true;
		}
	}

	return false;
}

float UYSConductorSubsystem::Now() const
{
	const UWorld* World = GetWorld();
	return IsValid(World) ? World->GetTimeSeconds() : 0.f;
}

void UYSConductorSubsystem::BindPlayerPawn(APawn* Pawn)
{
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn);
	PlayerPawn = Pawn;

	if ( IsValid(ASC) == false )
	{
		return;
	}

	PlayerASC = ASC;
	PlayerEffectHandle = ASC->OnGameplayEffectAppliedDelegateToSelf.AddUObject(this, &ThisClass::HandlePlayerEffectApplied);
	PlayerAbilityHandle = ASC->AbilityActivatedCallbacks.AddUObject(this, &ThisClass::HandlePlayerAbilityActivated);
}

void UYSConductorSubsystem::UnbindPlayerPawn()
{
	if ( UAbilitySystemComponent* ASC = PlayerASC.Get() )
	{
		ASC->OnGameplayEffectAppliedDelegateToSelf.Remove(PlayerEffectHandle);
		ASC->AbilityActivatedCallbacks.Remove(PlayerAbilityHandle);
	}

	PlayerASC.Reset();
	PlayerPawn.Reset();
}

void UYSConductorSubsystem::UnbindTargetComponent()
{
	if ( UYSCombatTargetComponent* TargetComponent = BoundTargetComponent.Get() )
	{
		TargetComponent->OnTargetChanged.RemoveDynamic(this, &ThisClass::HandleTargetChanged);
		TargetComponent->OnLockOnChanged.RemoveDynamic(this, &ThisClass::HandleLockOnChanged);
	}

	BoundTargetComponent.Reset();
}

void UYSConductorSubsystem::HandleAbilityActivated(UGameplayAbility* Ability, TWeakObjectPtr<APawn> Pawn)
{
	for ( UYSConductorPermitPool* Pool : Pools )
	{
		Pool->TryStartAttack(Pawn.Get(), Ability, Now());
	}
}

void UYSConductorSubsystem::HandleAbilityEnded(const FAbilityEndedData& Data, TWeakObjectPtr<APawn> Pawn)
{
	for ( UYSConductorPermitPool* Pool : Pools )
	{
		TArray<FYSConductorPermitHolder> Ended;
		Pool->TryFinishAttack(Pawn.Get(), Data.AbilitySpecHandle, Now(), Ended);
		Metrics->RecordEnded(Pool->GetPermit(), Ended, Now());
	}
}

void UYSConductorSubsystem::HandleMemberHpChanged(const FOnAttributeChangeData& Data, TWeakObjectPtr<APawn> Pawn)
{
	FYSConductorMember* Member = FindMember(Pawn.Get());

	if ( Member == nullptr || Data.NewValue >= Data.OldValue )
	{
		return;
	}

	Member->LastHitTime = Now();
}

void UYSConductorSubsystem::HandleMemberHit(const FGameplayEventData* Payload, TWeakObjectPtr<APawn> Pawn)
{
	if ( Payload == nullptr || IsValid(Payload->Target) == false || Payload->Target != PlayerPawn.Get() )
	{
		return;
	}

	FYSConductorPermitHolder* Beat = BeatPool->FindMutable(Pawn.Get());

	if ( Beat != nullptr && Beat->Phase == EYSPermitPhase::Attacking )
	{
		Beat->bHitPlayer = true;
		Metrics->RecordPlayerHit(Pawn.Get(), TEXT("박자 공격"), Now());
		return;
	}

	const UYSConductorPermitPool* JabPool = FindPool(EYSConductorPermit::Jab);
	const bool bJab = JabPool != nullptr && JabPool->IsAttacking(Pawn.Get());
	Metrics->RecordPlayerHit(Pawn.Get(), bJab ? TEXT("견제 공격") : TEXT("그 밖"), Now());
}

void UYSConductorSubsystem::HandleActorDefeated(AActor* Defeated)
{
	Unregister(Cast<APawn>(Defeated));
}

void UYSConductorSubsystem::HandlePlayerEffectApplied(UAbilitySystemComponent* Source, const FGameplayEffectSpec& Spec, FActiveGameplayEffectHandle Handle)
{
	if ( Spec.GetDynamicAssetTags().HasTagExact(YSTags::Event_JustAvoid) == false )
	{
		return;
	}

	FYSConductorPermitHolder* Beat = BeatPool->FindMutable(Spec.GetContext().GetInstigator());

	if ( Beat == nullptr || Beat->Phase != EYSPermitPhase::Attacking )
	{
		return;
	}

	Beat->bJustAvoided = true;
}

void UYSConductorSubsystem::HandlePlayerAbilityActivated(UGameplayAbility* Ability)
{
	if ( IsDodgeAbility(Ability) == false )
	{
		return;
	}

	for ( FYSConductorPermitHolder& Holder : BeatPool->GetHoldersMutable() )
	{
		if ( Holder.Phase == EYSPermitPhase::Attacking )
		{
			Holder.bDodged = true;
		}
	}
}

void UYSConductorSubsystem::HandleTargetChanged(AActor* OldTarget, AActor* NewTarget, EYSTargetChangeReason Reason)
{
	CurrentTarget = NewTarget;

	FYSConductorPermitHolder* Beat = BeatPool->FindMutable(NewTarget);

	if ( Beat == nullptr || Beat->bInterrupt == false || Beat->GrantsPermit() == false || Beat->TargetSwitch.IsSet() )
	{
		return;
	}

	Beat->TargetSwitch = Reason;
}

void UYSConductorSubsystem::HandleLockOnChanged(AActor* InLockedTarget)
{
	LockedTarget = InLockedTarget;
}
