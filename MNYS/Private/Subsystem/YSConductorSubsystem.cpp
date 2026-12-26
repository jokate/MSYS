// Fill out your copyright notice in the Description page of Project Settings.


#include "Subsystem/YSConductorSubsystem.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "YSAbilitySystemComponent.h"
#include "Ability/AIAbility/YSGameplayAbility_AIBase.h"
#include "Data/YSAbilityDataAsset.h"
#include "Data/YSConductorTuning.h"
#include "GameFramework/PlayerController.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "General/YSGameplayTag.h"
#include "General/YSStruct.h"
#include "Subsystem/YSCombatEventSubsystem.h"
#include "Subsystem/YSConductorMetricsSubsystem.h"

namespace
{
	const TCHAR* MetricsHeader = TEXT("시각(초),적,공격,앞 공격과 간격(초),결과\n");

	const TCHAR* ToAttackResult(const FYSConductorAttack& Attack, bool bRemoved)
	{
		if ( Attack.bHitPlayer )
		{
			return TEXT("맞음");
		}

		if ( Attack.bJustAvoided )
		{
			return TEXT("저스트");
		}

		// 공격 도중 죽었거나 판이 끝났다.
		if ( bRemoved )
		{
			return TEXT("중단");
		}

		return Attack.bDodged ? TEXT("회피") : TEXT("빗나감");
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

	TRACE_CPUPROFILER_EVENT_SCOPE(YSConductor_Step);
	AccumulatedTime = 0.f;

	for ( int32 Index = Members.Num() - 1; Index >= 0; --Index )
	{
		if ( Members[Index].Pawn.IsValid() == false )
		{
			RemoveMemberAt(Index);
		}
	}

	if ( Members.IsEmpty() )
	{
		return;
	}

	RefreshPlayer();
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

		if ( FGameplayEventMulticastDelegate* HitDelegate = ASC->GenericGameplayEventCallbacks.Find(YSTags::Event_OnHit) )
		{
			HitDelegate->Remove(Member.HitHandle);
		}
	}

	FinishAttack(Member, true);
	Members.RemoveAt(Index);
}

const UYSConductorTuning& UYSConductorSubsystem::GetTuning() const
{
	return IsValid(Tuning) ? *Tuning : *GetDefault<UYSConductorTuning>();
}

void UYSConductorSubsystem::RefreshPlayer()
{
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = IsValid(Controller) ? Controller->GetPawn() : nullptr;

	if ( Pawn == PlayerPawn.Get() )
	{
		return;
	}

	UnbindPlayerPawn();
	BindPlayerPawn(Pawn);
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

void UYSConductorSubsystem::FinishAttack(FYSConductorMember& Member, bool bRemoved)
{
	if ( Member.Attack.IsSet() == false )
	{
		return;
	}

	const FYSConductorAttack Attack = Member.Attack.GetValue();
	Member.Attack.Reset();
	AddMetricsRow(Member, Attack, ToAttackResult(Attack, bRemoved));
}

void UYSConductorSubsystem::AddMetricsRow(const FYSConductorMember& Member, const FYSConductorAttack& Attack, const TCHAR* Result) const
{
	UYSConductorMetricsSubsystem* MetricsLog = UYSConductorMetricsSubsystem::Get(this);

	if ( IsValid(MetricsLog) == false )
	{
		return;
	}

	const FString Interval = Attack.Interval >= 0.f ? FString::Printf(TEXT("%.2f"), Attack.Interval) : FString();
	MetricsLog->AddRow(MetricsHeader, FString::Printf(TEXT("%.2f,%s,%s,%s,%s\n"),
		Now(), *GetNameSafe(Member.Pawn.Get()), *Attack.AbilityName, *Interval, Result));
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

void UYSConductorSubsystem::HandleAbilityActivated(UGameplayAbility* Ability, TWeakObjectPtr<APawn> Pawn)
{
	FYSConductorMember* Member = FindMember(Pawn.Get());
	const UYSGameplayAbility_AIBase* AIAbility = Cast<UYSGameplayAbility_AIBase>(Ability);

	if ( Member == nullptr || IsValid(AIAbility) == false || AIAbility->IsAttack() == false )
	{
		return;
	}

	// 앞 공격이 끝나기 전에 다음 것이 켜지면 앞 행을 먼저 적는다.
	FinishAttack(*Member, false);

	FYSConductorAttack Attack;
	Attack.Handle = Ability->GetCurrentAbilitySpecHandle();
	Attack.AbilityName = GetNameSafe(Ability->GetClass());
	Attack.Interval = LastAttackStartTime >= 0.f ? Now() - LastAttackStartTime : -1.f;
	Member->Attack = Attack;
	LastAttackStartTime = Now();
}

void UYSConductorSubsystem::HandleAbilityEnded(const FAbilityEndedData& Data, TWeakObjectPtr<APawn> Pawn)
{
	FYSConductorMember* Member = FindMember(Pawn.Get());

	if ( Member == nullptr || Member->Attack.IsSet() == false || Member->Attack->Handle != Data.AbilitySpecHandle )
	{
		return;
	}

	FinishAttack(*Member, false);
}

void UYSConductorSubsystem::HandleMemberHit(const FGameplayEventData* Payload, TWeakObjectPtr<APawn> Pawn)
{
	FYSConductorMember* Member = FindMember(Pawn.Get());

	if ( Payload == nullptr || IsValid(Payload->Target) == false || Payload->Target != PlayerPawn.Get() )
	{
		return;
	}

	if ( Member == nullptr )
	{
		return;
	}

	if ( Member->Attack.IsSet() == false )
	{
		// 어빌리티가 끝난 뒤 닿은 투사체와 장판.
		AddMetricsRow(*Member, FYSConductorAttack(), TEXT("늦게 맞음"));
		return;
	}

	Member->Attack->bHitPlayer = true;

	// 맞은 횟수와 시각은 맞을 때마다 남긴다. 공격 한 번의 결과 행은 끝날 때 따로 적는다.
	FYSConductorAttack Hit;
	Hit.AbilityName = Member->Attack->AbilityName;
	AddMetricsRow(*Member, Hit, TEXT("피격"));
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

	FYSConductorMember* Member = FindMember(Spec.GetContext().GetInstigator());

	if ( Member == nullptr || Member->Attack.IsSet() == false )
	{
		return;
	}

	Member->Attack->bJustAvoided = true;
}

void UYSConductorSubsystem::HandlePlayerAbilityActivated(UGameplayAbility* Ability)
{
	if ( IsDodgeAbility(Ability) == false )
	{
		return;
	}

	for ( FYSConductorMember& Member : Members )
	{
		if ( Member.Attack.IsSet() )
		{
			Member.Attack->bDodged = true;
		}
	}
}
