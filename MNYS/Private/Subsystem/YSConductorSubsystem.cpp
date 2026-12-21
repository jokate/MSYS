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
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "General/YSGameplayTag.h"
#include "General/YSStruct.h"
#include "Subsystem/YSCombatEventSubsystem.h"
#include "Subsystem/YSConductorMetricsSubsystem.h"
#include "Subsystem/Conductor/YSConductorPermitPool.h"

namespace
{
	void UpdateAttention(TArray<FYSConductorMember>& Members, const FYSConductorFrame& Frame)
	{
		const UYSConductorTuning* Tuning = Frame.Tuning;
		const APlayerController* Controller = Frame.Controller;

		if ( Tuning == nullptr )
		{
			return;
		}

		int32 ViewportWidth = 0;
		int32 ViewportHeight = 0;

		if ( IsValid(Controller) )
		{
			Controller->GetViewportSize(ViewportWidth, ViewportHeight);
		}

		const FVector2D ScreenCenter(ViewportWidth * 0.5f, ViewportHeight * 0.5f);
		const float HalfDiagonal = FMath::Max(ScreenCenter.Size(), 1.f);

		for ( FYSConductorMember& Member : Members )
		{
			const APawn* Pawn = Member.Pawn.Get();

			FVector2D ScreenLocation = FVector2D::ZeroVector;
			const bool bProjected = IsValid(Controller) && Controller->ProjectWorldLocationToScreen(Pawn->GetActorLocation(), ScreenLocation, true);

			Member.bOnScreen = bProjected
				&& ScreenLocation.X >= 0.f && ScreenLocation.X <= ViewportWidth
				&& ScreenLocation.Y >= 0.f && ScreenLocation.Y <= ViewportHeight;

			const float Centered = Member.bOnScreen ? 1.f - FVector2D::Distance(ScreenLocation, ScreenCenter) / HalfDiagonal : 0.f;
			const float Hit = 1.f - (Frame.Now - Member.LastHitTime) / Tuning->AttentionFallTime;

			float Goal = FMath::Max(Centered * Tuning->ScreenCenterAttentionMax, FMath::Clamp(Hit, 0.f, 1.f));

			if ( Frame.CurrentTarget == Pawn || Frame.LockedTarget == Pawn )
			{
				Goal = 1.f;
			}

			if ( Goal > Member.Attention )
			{
				Member.Attention = FMath::Min(Goal, Member.Attention + Frame.DeltaTime / Tuning->AttentionRiseTime);
				continue;
			}

			Member.Attention = FMath::Max(Goal, Member.Attention - Frame.DeltaTime / Tuning->AttentionFallTime);
		}
	}

	const TCHAR* MetricsHeader = TEXT("시각(초),종류,적,합 간격(초),박자 결과,피격 원인\n");

	const TCHAR* ToBeatResult(const FYSConductorPermitHolder& Holder)
	{
		if ( Holder.Phase == EYSPermitPhase::Assigned )
		{
			return TEXT("회수");
		}

		if ( Holder.bHitPlayer )
		{
			return TEXT("맞음");
		}

		if ( Holder.bJustAvoided )
		{
			return TEXT("저스트");
		}

		return Holder.bDodged ? TEXT("회피") : TEXT("빗나감");
	}
}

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

	BeatPool = NewObject<UYSConductorBeatPool>(this);
	Pools.Add(BeatPool);
	Pools.Add(NewObject<UYSConductorJabPool>(this));

	for ( const EYSConductorPermit CapPermit : { EYSConductorPermit::Ranged, EYSConductorPermit::Special } )
	{
		UYSConductorCapPool* CapPool = NewObject<UYSConductorCapPool>(this);
		CapPool->Init(CapPermit);
		Pools.Add(CapPool);
	}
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
	for ( int32 Index = Members.Num() - 1; Index >= 0; --Index )
	{
		RemoveMemberAt(Index);
	}

	UnbindPlayerPawn();
	UnbindTargetComponent();

	if ( UYSCombatEventSubsystem* Hub = UYSCombatEventSubsystem::Get(GetWorld()) )
	{
		Hub->OnActorDefeated.Remove(DefeatedHandle);
	}

	if ( UYSConductorMetricsSubsystem* MetricsLog = UYSConductorMetricsSubsystem::Get(GetWorld()) )
	{
		MetricsLog->Flush();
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

void UYSConductorSubsystem::Register(APawn* Pawn)
{
	if ( IsValid(Pawn) == false || FindMember(Pawn) != nullptr )
	{
		return;
	}

	FYSConductorMember& Member = Members.AddDefaulted_GetRef();
	Member.Pawn = Pawn;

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
	const FYSConductorMember* Member = FYSConductorMember::Find(Members, Pawn);

	if ( Member == nullptr )
	{
		return;
	}

	RemoveMemberAt(static_cast<int32>(Member - Members.GetData()));
}

void UYSConductorSubsystem::RemoveMemberAt(int32 Index)
{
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

	const APawn* Pawn = Member.Pawn.Get();

	for ( UYSConductorPermitPool* Pool : Pools )
	{
		TArray<FYSConductorPermitHolder> Ended;

		if ( IsValid(Pawn) )
		{
			Pool->RemoveOwner(Pawn, Now(), Ended);
		}
		else
		{
			Pool->RemoveVanishedOwners(Now(), Ended);
		}

		RecordEnded(Pool->GetPermit(), Ended, Now());
	}

	Members.RemoveAt(Index);
}

bool UYSConductorSubsystem::HasPermit(const AActor* Actor, EYSConductorPermit Permit) const
{
	const UYSConductorPermitPool* Pool = FindPool(Permit);
	return Pool != nullptr && Pool->Grants(Actor);
}

void UYSConductorSubsystem::SetRequests(const APawn* Pawn, const TArray<EYSConductorPermit>& Permits)
{
	FYSConductorMember* Member = FindMember(Pawn);

	if ( Member == nullptr )
	{
		return;
	}

	// 같은 종류를 다시 보내도 처음 시각을 지켜야 먼저 온 순서가 남는다.
	Member->Requests = Member->Requests.FilterByPredicate([&Permits](const TPair<EYSConductorPermit, float>& Request)
	{
		return Permits.Contains(Request.Key);
	});

	for ( const EYSConductorPermit Permit : Permits )
	{
		if ( Member->Requests.Contains(Permit) == false )
		{
			Member->Requests.Add(Permit, Now());
		}
	}
}

void UYSConductorSubsystem::SetArrived(const APawn* Pawn, bool bArrived)
{
	FYSConductorMember* Member = FindMember(Pawn);

	if ( Member == nullptr )
	{
		return;
	}

	Member->bArrived = bArrived;
}

bool UYSConductorSubsystem::IsArrived(const AActor* Actor) const
{
	const FYSConductorMember* Member = FYSConductorMember::Find(Members, Actor);
	return Member == nullptr || Member->bArrived;
}

const FYSConductorPermitHolder* UYSConductorSubsystem::FindHolder(const AActor* Actor, EYSConductorPermit Permit) const
{
	const UYSConductorPermitPool* Pool = FindPool(Permit);
	return Pool != nullptr ? Pool->Find(Actor) : nullptr;
}

int32 UYSConductorSubsystem::CountOccupied(EYSConductorPermit Permit) const
{
	const UYSConductorPermitPool* Pool = FindPool(Permit);
	return Pool != nullptr ? Pool->CountOccupied() : 0;
}

const UYSConductorTuning& UYSConductorSubsystem::GetTuning() const
{
	return IsValid(Tuning) ? *Tuning : *GetDefault<UYSConductorTuning>();
}

void UYSConductorSubsystem::Step(float DeltaTime)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(YSConductor_Step);

	for ( int32 Index = Members.Num() - 1; Index >= 0; --Index )
	{
		if ( Members[Index].Pawn.IsValid() == false )
		{
			RemoveMemberAt(Index);
		}
	}

	RefreshPlayer();

	Profile = ChooseProfile();

	const FYSConductorFrame Frame = MakeFrame(DeltaTime);

	UpdateAttention(Members, Frame);

	for ( UYSConductorPermitPool* Pool : Pools )
	{
		TArray<FYSConductorPermitHolder> Ended;
		Pool->Update(Members, CollectHolders(Pool, false), Frame, Ended);
		RecordEnded(Pool->GetPermit(), Ended, Frame.Now);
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
	Frame.CurrentTarget = CurrentTarget.Get();
	Frame.LockedTarget = LockedTarget.Get();
	Frame.Now = Now();
	Frame.DeltaTime = DeltaTime;
	Frame.LastBeatAttackStartTime = BeatPool->GetLastAttackStartTime();
	Frame.Profile = Profile;
	return Frame;
}

EYSConductorProfile UYSConductorSubsystem::ChooseProfile() const
{
	if ( Members.Num() == 1 )
	{
		return EYSConductorProfile::OneOnOne;
	}

	for ( int32 Index = ProfileOverrides.Num() - 1; Index >= 0; --Index )
	{
		if ( ProfileOverrides[Index].Key.IsValid() )
		{
			return ProfileOverrides[Index].Value;
		}
	}

	return EYSConductorProfile::Surround;
}

void UYSConductorSubsystem::SetProfileOverride(const UObject* Source, EYSConductorProfile InProfile)
{
	if ( IsValid(Source) == false )
	{
		return;
	}

	ClearProfileOverride(Source);
	ProfileOverrides.Emplace(Source, InProfile);
}

void UYSConductorSubsystem::ClearProfileOverride(const UObject* Source)
{
	ProfileOverrides.RemoveAll([Source](const TPair<TWeakObjectPtr<const UObject>, EYSConductorProfile>& Override)
	{
		return Override.Key.IsValid() == false || Override.Key.Get() == Source;
	});
}

bool UYSConductorSubsystem::FindPermitRing(const AActor* Actor, EYSConductorRing& OutRing) const
{
	for ( const UYSConductorPermitPool* Pool : Pools )
	{
		if ( Pool->Grants(Actor) && GetTuning().FindPermitRing(Pool->GetPermit(), OutRing) )
		{
			return true;
		}
	}

	return false;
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
	return const_cast<FYSConductorMember*>(FYSConductorMember::Find(Members, Actor));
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

void UYSConductorSubsystem::RecordEnded(EYSConductorPermit Permit, const TArray<FYSConductorPermitHolder>& Ended, float Time) const
{
	UYSConductorMetricsSubsystem* MetricsLog = UYSConductorMetricsSubsystem::Get(this);

	if ( IsValid(MetricsLog) == false || Permit != EYSConductorPermit::Beat )
	{
		return;
	}

	for ( const FYSConductorPermitHolder& Holder : Ended )
	{
		const FString Interval = Holder.BeatInterval >= 0.f ? FString::Printf(TEXT("%.2f"), Holder.BeatInterval) : FString();

		MetricsLog->AddRow(MetricsHeader, FString::Printf(TEXT("%.2f,박자,%s,%s,%s,\n"),
			Time, *GetNameSafe(Holder.Owner.Get()), *Interval, ToBeatResult(Holder)));
	}
}

void UYSConductorSubsystem::RecordPlayerHit(const APawn* Attacker, const TCHAR* Cause, float Time) const
{
	UYSConductorMetricsSubsystem* MetricsLog = UYSConductorMetricsSubsystem::Get(this);

	if ( IsValid(MetricsLog) == false )
	{
		return;
	}

	MetricsLog->AddRow(MetricsHeader, FString::Printf(TEXT("%.2f,피격,%s,,,%s\n"), Time, *GetNameSafe(Attacker), Cause));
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
		RecordEnded(Pool->GetPermit(), Ended, Now());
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
		RecordPlayerHit(Pawn.Get(), TEXT("박자 공격"), Now());
		return;
	}

	const UYSConductorPermitPool* JabPool = FindPool(EYSConductorPermit::Jab);
	const bool bJab = JabPool != nullptr && JabPool->IsAttacking(Pawn.Get());
	RecordPlayerHit(Pawn.Get(), bJab ? TEXT("견제 공격") : TEXT("그 밖"), Now());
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
}

void UYSConductorSubsystem::HandleLockOnChanged(AActor* InLockedTarget)
{
	LockedTarget = InLockedTarget;
}
