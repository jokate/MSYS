// Fill out your copyright notice in the Description page of Project Settings.


#include "Subsystem/YSSquadSubsystem.h"

#include "YSAbilitySystemComponent.h"
#include "YSDeveloperSettings.h"
#include "AI/Component/YSAIPerceptionComponent.h"
#include "Ability/YSGameplayAbility.h"
#include "Ability/AbilityComponent/YSAbilityPlayback.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "Character/AttributeSet/YSCharacterAttributeSetBase.h"
#include "Character/Components/YSCombatTargetComponent.h"
#include "Character/Components/YSMemberStatComponent.h"
#include "Combat/YSSwitchWindowCloseCondition.h"
#include "Subsystem/YSCombatEventSubsystem.h"
#include "Data/YSAbilityDataAsset.h"
#include "Data/YSDataStruct.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "General/YSGameplayTag.h"
#include "General/YSInputGameplayTags.h"
#include "Input/StateMachine/YSInputStateMachineComponent.h"


UYSSquadSubsystem::UYSSquadSubsystem()
{
}

void UYSSquadSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	WorldCleanupHandle = FWorldDelegates::OnWorldCleanup.AddUObject(this, &ThisClass::HandleWorldCleanup);

	if ( UYSCombatEventSubsystem* CombatEvents = Collection.InitializeDependency<UYSCombatEventSubsystem>() )
	{
		TargetSelectRequestedHandle = CombatEvents->OnTargetSelectRequested.AddUObject(this, &ThisClass::HandleTargetSelectRequested);
		ActorDefeatedHandle = CombatEvents->OnActorDefeated.AddUObject(this, &ThisClass::HandleActorDefeated);
		ZoneClearedHandle = CombatEvents->OnZoneCleared.AddUObject(this, &ThisClass::HandleZoneCleared);
		JustAvoidedHandle = CombatEvents->OnJustAvoided.AddUObject(this, &ThisClass::HandleJustAvoided);
		DamageTakenHandle = CombatEvents->OnDamageTaken.AddUObject(this, &ThisClass::HandleDamageTaken);
	}
}

void UYSSquadSubsystem::Deinitialize()
{
	FWorldDelegates::OnWorldCleanup.Remove(WorldCleanupHandle);
	UnbindSlotInputs();

	if ( UYSCombatEventSubsystem* CombatEvents = GetGameInstance()->GetSubsystem<UYSCombatEventSubsystem>() )
	{
		CombatEvents->OnTargetSelectRequested.Remove(TargetSelectRequestedHandle);
		CombatEvents->OnActorDefeated.Remove(ActorDefeatedHandle);
		CombatEvents->OnZoneCleared.Remove(ZoneClearedHandle);
		CombatEvents->OnJustAvoided.Remove(JustAvoidedHandle);
		CombatEvents->OnDamageTaken.Remove(DamageTakenHandle);
	}

	Super::Deinitialize();
}

void UYSSquadSubsystem::HandleTargetSelectRequested()
{
	// 고르는 중에 다시 누르면 그만둔다. 쿨은 돌려주지 않는다.
	if (IsSelectingTarget())
	{
		CloseSwitchWindow(GetActiveASC());
		return;
	}

	UWorld* World = GetWorld();

	if (IsValid(World) == false || IsTargetSelectOnCooldown())
	{
		return;
	}

	// 아직 고른 적이 없어 빈 타겟으로 연다. 게이지는 쓰지 않는다.
	if (TryOpenSwitchWindow(EYSSwitchTrigger::TargetSwitch, nullptr, 0.f) == false)
	{
		return;
	}

	World->GetTimerManager().SetTimer(TargetSelectCooldownTimer, GetDefault<UYSDeveloperSettings>()->TargetSelectCooldown, /*bLoop=*/false);
}

void UYSSquadSubsystem::HandleAbilityHit(UYSGameplayAbility* Ability, const TArray<FHitResult>& HitResults)
{
	if ( IsValid(Ability) == false || Ability->GetAbilitySystemComponentFromActorInfo() != GetASC(ActiveSlot) )
	{
		return;
	}

	TSet<const AActor*> HitActors;

	for ( const FHitResult& HitResult : HitResults )
	{
		if ( const AActor* HitActor = HitResult.GetActor() )
		{
			HitActors.Add(HitActor);
		}
	}

	GainTagGauge(GetHitGaugeGain(Ability) * HitActors.Num());
}

void UYSSquadSubsystem::HandleActorDefeated(AActor* Defeated)
{
	GainTagGauge(GetDefault<UYSDeveloperSettings>()->TagGaugeGainOnKill);
}

void UYSSquadSubsystem::HandleZoneCleared(int32 ZoneSlotIndex)
{
	GainTagGauge(GetDefault<UYSDeveloperSettings>()->TagGaugeGainOnZoneCleared);
}

void UYSSquadSubsystem::HandleJustAvoided(AActor* Avoider)
{
	if ( Avoider == nullptr || Avoider != GetActivePawn() )
	{
		return;
	}

	GainTagGauge(GetDefault<UYSDeveloperSettings>()->TagGaugeGainOnJustAvoid);
}

void UYSSquadSubsystem::HandleDamageTaken(AActor* Target)
{
	if ( Target == nullptr || Target != GetActivePawn() )
	{
		return;
	}

	// 피격 상태가 창 위로 쌓이기 전에 닫는다. 창이 남으면 피격 중 회피 창이 그 아래에 깔린다.
	if (LastOpenTrigger == EYSSwitchTrigger::TargetSwitch)
	{
		CloseSwitchWindow(GetActiveASC());
	}

	GainTagGauge(GetDefault<UYSDeveloperSettings>()->TagGaugeGainOnDamaged);
}

float UYSSquadSubsystem::GetHitGaugeGain(UYSGameplayAbility* Ability) const
{
	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();
	const UYSAbilityPlaybackBase* Node = Ability->GetPlaybackMachine().GetCurrent();

	// ReportHit 은 노드를 넘기기 전에 알린다. 지금 노드가 맞힌 노드다.
	if ( IsValid(Node) && Node->bComboFinisher )
	{
		return Settings->TagGaugeGainOnComboFinisherHit;
	}

	UYSAbilitySystemComponent* ASC = GetASC(ActiveSlot);
	const UYSAbilityDataAsset* AbilityData = IsValid(ASC) ? UYSAbilityDataAsset::GetDataAssetFromAbilitySystemComponent(ASC) : nullptr;

	if ( IsValid(AbilityData) && AbilityData->IsSkillAbility(Ability->GetClass()) )
	{
		return Settings->TagGaugeGainOnSkillHit;
	}

	return Settings->TagGaugeGainOnHit;
}

void UYSSquadSubsystem::GainTagGauge(float BaseAmount)
{
	if ( Slots.Num() < 2 || BaseAmount <= 0.f )
	{
		return;
	}

	const UYSAbilitySystemComponent* ASC = GetASC(ActiveSlot);

	if ( IsValid(ASC) == false )
	{
		return;
	}

	AddTagGauge(BaseAmount * ASC->GetNumericAttribute(UYSCharacterAttributeSetBase::GetTagGaugeRateAttribute()));
}

void UYSSquadSubsystem::HandleWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources)
{
	// 남용 기록의 시각은 월드 시계라 새 월드에선 미래값이 된다. 태그 게이지는 런 자원이라 방 이동에서 그대로 둔다.
	if (IsValid(World) && World->GetGameInstance() == GetGameInstance())
	{
		ResetSwitchAbuseStates();
		ClearBenchHold();
	}
}

void UYSSquadSubsystem::InitializeSquad(const TArray<FYSCharacterInfo>& Definitions, const FTransform& SpawnTransform, const TArray<float>& HpRatios)
{
	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return;
	}

	// 게임 인스턴스 수명이라 지난 런 상태가 남아 있다. 새 런은 여기서 비운다.
	UnbindSlotInputs();
	Slots.Reset();
	ActiveSlot = 0;
	World->GetTimerManager().ClearTimer(TagCooldownTimer);
	World->GetTimerManager().ClearTimer(SwitchEntryCooldownTimer);
	World->GetTimerManager().ClearTimer(TargetSelectCooldownTimer);
	ClearBenchHold();
	ResetSwitchAbuseStates();

	if (TagGauge != 0.f)
	{
		TagGauge = 0.f;
		OnTagGaugeChanged.Broadcast(TagGauge);
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	for (int32 MemberIndex = 0; MemberIndex < Definitions.Num(); ++MemberIndex)
	{
		const FYSCharacterInfo& Definition = Definitions[MemberIndex];

		if (IsValid(Definition.PawnClass) == false )
		{
			continue;
		}

		FYSSquadSlot Slot;
		Slot.CharacterInfo = Definition;
		Slot.MemberIndex = MemberIndex;
		Slot.Pawn = World->SpawnActor<APawn>(Definition.PawnClass, SpawnTransform, Params);

		if (Slot.Pawn)
		{
			Slots.Add(MoveTemp(Slot));
		}
	}

	if (Slots.Num() == 0)
	{
		return;
	}

	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		const int32 MemberIndex = Slots[Index].MemberIndex;
		InitializeSlotStats(Index, HpRatios.IsValidIndex(MemberIndex) ? HpRatios[MemberIndex] : 1.f);
	}

	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		if (IsSlotAlive(Index))
		{
			ActiveSlot = Index;
			break;
		}
	}

	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		SetPawnActive(Slots[Index].Pawn, Index == ActiveSlot);
	}

	BindSlotInputs();

	if (APlayerController* PC = Cast<APlayerController>(GetWorld()->GetFirstPlayerController()))
	{
		if (APawn* Target = Slots[ActiveSlot].Pawn)
		{
			PC->Possess(Target);
			PC->SetViewTarget(Target);
		}
	}

	RefreshBackupPassives();
	OnActiveSlotChanged.Broadcast(INDEX_NONE, ActiveSlot);
}

bool UYSSquadSubsystem::RequestTag(int32 SlotIndex, bool bSwitchAttack)
{
	if (!Slots.IsValidIndex(SlotIndex) || SlotIndex == ActiveSlot)
	{
		return false;
	}

	if (bSwitchAttack && IsSwitchEntryOnCooldown())
	{
		UE_LOG(LogTemp, Log, TEXT("[Squad] 진입기 교대 무시 — 진입기 쿨 중 (슬롯 %d, 남은 %.2f초)."), SlotIndex, GetWorld()->GetTimerManager().GetTimerRemaining(SwitchEntryCooldownTimer));
		return false;
	}

	if (IsTagOnCooldown())
	{
		UE_LOG(LogTemp, Log, TEXT("[Squad] 교대 무시 — 쿨 중 (슬롯 %d, 남은 %.2f초)."), SlotIndex, GetWorld()->GetTimerManager().GetTimerRemaining(TagCooldownTimer));
		return false;
	}

	if (!IsValid(Slots[SlotIndex].Pawn))
	{
		return false;
	}

	if (IsSlotAlive(SlotIndex) == false)
	{
		UE_LOG(LogTemp, Log, TEXT("[Squad] 교대 무시 — 쓰러진 대원 (슬롯 %d)."), SlotIndex);
		return false;
	}

	// 붙인 어빌리티가 끝날 때까지 교대하지 않는다. 쓰러져서 하는 강제 교대는 이 함수를 거치지 않는다.
	const UYSAbilitySystemComponent* ActiveASC = Slots.IsValidIndex(ActiveSlot) ? UYSAbilitySystemComponent::Get(Slots[ActiveSlot].Pawn) : nullptr;

	if ( IsValid(ActiveASC) && ActiveASC->HasMatchingGameplayTag(YSTags::BlockMemberSwitch) )
	{
		return false;
	}

	// 스위치 어택은 게이지를 먼저 확보하고, 실패하면 일반 교대로 강등하지 않고 거절한다 (진입기를 기대한 플레이어가 맨몸으로 맞는 것을 막는다). 태그 교대가 창을 여는 설정이면 남용 제어도 교대 전에 본다.
	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();
	const bool bOpenWindow = bSwitchAttack && Settings->ShouldOpenSwitchWindow(EYSSwitchTrigger::TagSwap);
	float Cost = Settings->SwitchAttackCost;

	if (bOpenWindow && !EvaluateSwitchWindow(EYSSwitchTrigger::TagSwap, GetCurrentCombatTarget(), Settings->SwitchAttackCost, Cost))
	{
		return false;
	}

	if (bSwitchAttack && !TryConsumeGauge(Cost))
	{
		UE_LOG(LogTemp, Log, TEXT("[Squad] 진입기 교대 무시 — 게이지 부족 (슬롯 %d, %.2f / %.2f칸)."), SlotIndex, TagGauge, Cost);
		return false;
	}

	PerformTag(SlotIndex, bSwitchAttack, bOpenWindow);
	return true;
}

bool UYSSquadSubsystem::EvaluateSwitchWindow(EYSSwitchTrigger Trigger, const AActor* Target, float BaseCost, float& OutCost) const
{
	OutCost = BaseCost;

	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();

	if (Settings->ShouldOpenSwitchWindow(Trigger) == false)
	{
		return false;
	}

	// 창 GE 가 없으면 창이 안 열린다. 게이지 · 쿨을 쓰기 전에 거절한다.
	if (Settings->SwitchWindowEffect == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Squad] 스위치 창 GE 가 비어 있어 창을 열지 않았다 (게이지 · 쿨 미소모). YS Developer Settings 에서 채워야 한다."));
		return false;
	}

	const UYSAbilitySystemComponent* ASC = GetActiveASC();

	// 창에서 쓸 어빌리티가 모두 쿨타임이면 창은 할 일이 없다. 남용 기록 · 비용을 건드리기 전에 그만둔다.
	const FGameplayTagContainer* WindowInputs = Settings->SwitchWindowInputs.Find(Trigger);

	if (IsValid(ASC) && WindowInputs != nullptr && ASC->AreInputAbilitiesOnCooldown(*WindowInputs))
	{
		UE_LOG(LogTemp, Log, TEXT("[Squad] 스위치 창 안 엶 — 창 입력(%s)의 어빌리티가 모두 쿨타임이다 (Trigger=%s)."),
			*WindowInputs->ToStringSimple(), *UEnum::GetValueAsString(Trigger));
		return false;
	}

	const FYSSwitchAbusePolicy* Policy = Settings->ResolveSwitchAbusePolicy(ASC);

	if (Policy == nullptr)
	{
		return true;
	}

	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.f;

	const FYSSwitchAbuseState& AbuseState = GetAbuseState(Trigger);

	if (Policy->CanOpen(AbuseState, Target, Now) == false)
	{
		return false;
	}

	OutCost = Policy->GetGaugeCost(AbuseState, Target, BaseCost);
	return true;
}

bool UYSSquadSubsystem::OpenSwitchWindow(EYSSwitchTrigger Trigger, UYSAbilitySystemComponent* ASC, AActor* Target)
{
	const UWorld* World = GetWorld();
	const TSubclassOf<UGameplayEffect> WindowEffect = GetDefault<UYSDeveloperSettings>()->SwitchWindowEffect;

	// 창이 안 열렸으면 기록도 남기지 않는다.
	if (IsValid(ASC) == false || IsValid(World) == false || WindowEffect == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Squad] 스위치 창을 열지 못했다 — 창 GE 를 걸 ASC 가 없다 (Trigger=%s)."), *UEnum::GetValueAsString(Trigger));
		return false;
	}

	FGameplayEffectContextHandle Context = ASC->MakeEffectContext();
	Context.AddSourceObject(Target);

	const FGameplayEffectSpecHandle Spec = ASC->MakeOutgoingSpec(WindowEffect, 1.f, Context);
	const FActiveGameplayEffectHandle Handle = Spec.IsValid() ? ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get()) : FActiveGameplayEffectHandle();

	if (Handle.WasSuccessfullyApplied() == false)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Squad] 스위치 창을 열지 못했다 — 창 GE 가 %s 에 걸리지 않았다 (Trigger=%s)."),
			*GetNameSafe(ASC->GetOwner()), *UEnum::GetValueAsString(Trigger));
		return false;
	}

	const float Now = World->GetTimeSeconds();
	FYSSwitchAbuseState& AbuseState = SwitchAbuseStates.FindOrAdd(GetAbuseStateKey(Trigger));
	LastOpenTrigger = Trigger;

	// 타겟 선택은 적을 고르기 전에 창을 연다. 공격이 나갔을 때 ReportSwitchAttack 이 기록한다.
	if (Trigger != EYSSwitchTrigger::TargetSwitch)
	{
		AbuseState.Record(Target, Now);
	}

	TrackSwitchWindow(Trigger, ASC, Handle, Target);

	float AbuseCooldown = 0.f;
	const FYSSwitchAbusePolicy* Policy = GetDefault<UYSDeveloperSettings>()->ResolveSwitchAbusePolicy(ASC);

	if (Policy != nullptr)
	{
		AbuseCooldown = Policy->GetCooldownRemaining(AbuseState, Target, Now);
	}

	OnSwitchWindowOpened.Broadcast(Trigger, Target, AbuseCooldown);
	return true;
}

const FYSSwitchAbuseState& UYSSquadSubsystem::GetAbuseState(EYSSwitchTrigger Trigger) const
{
	static const FYSSwitchAbuseState Empty;

	const FYSSwitchAbuseState* Found = SwitchAbuseStates.Find(GetAbuseStateKey(Trigger));
	return Found ? *Found : Empty;
}

EYSSwitchTrigger UYSSquadSubsystem::GetAbuseStateKey(EYSSwitchTrigger Trigger) const
{
	return GetDefault<UYSDeveloperSettings>()->SwitchAbuseScope == EYSSwitchAbuseScope::Shared ? EYSSwitchTrigger::TagSwap : Trigger;
}

void UYSSquadSubsystem::ResetSwitchAbuseStates()
{
	SwitchAbuseStates.Reset();
	LastOpenTrigger = EYSSwitchTrigger::TagSwap;

	// 창 기록도 월드 시계 기준이고, 걸려 있던 ASC 는 지난 월드 것이다.
	TrackedSwitchWindows.Reset();
}

void UYSSquadSubsystem::TrackSwitchWindow(EYSSwitchTrigger Trigger, UAbilitySystemComponent* ASC, FActiveGameplayEffectHandle Handle, AActor* Target)
{
	UWorld* World = GetWorld();

	if (IsValid(World) == false || GetDefault<UYSDeveloperSettings>()->FindSwitchWindowCloseCondition(Trigger) == nullptr)
	{
		return;
	}

	// 이전 창의 대상은 이미 화면 중심이 아니라 조건이 참이 될 일이 없다. 남기면 새 창이 일찍 닫혀도 Switch 상태가 상한까지 이어진다.
	for (int32 Index = TrackedSwitchWindows.Num() - 1; Index >= 0; --Index)
	{
		if (TrackedSwitchWindows[Index].Trigger != Trigger)
		{
			continue;
		}

		const FYSTrackedSwitchWindow Previous = TrackedSwitchWindows[Index];
		TrackedSwitchWindows.RemoveAt(Index);

		// 스택형 GE 면 같은 핸들이 돌아온다. 그건 새 창이므로 걷지 않는다.
		if (Previous.Handle != Handle && Previous.ASC.IsValid())
		{
			Previous.ASC->RemoveActiveGameplayEffect(Previous.Handle);
		}
	}

	FYSTrackedSwitchWindow& Tracked = TrackedSwitchWindows.AddDefaulted_GetRef();
	Tracked.Handle = Handle;
	Tracked.ASC = ASC;
	Tracked.Target = Target;
	Tracked.Trigger = Trigger;
	Tracked.OpenTime = World->GetTimeSeconds();

	if (World->GetTimerManager().TimerExists(SwitchWindowPollTimer) == false)
	{
		SwitchWindowPollTimer = World->GetTimerManager().SetTimerForNextTick(this, &ThisClass::PollTrackedSwitchWindows);
	}
}

void UYSSquadSubsystem::PollTrackedSwitchWindows()
{
	UWorld* World = GetWorld();

	if (IsValid(World) == false)
	{
		TrackedSwitchWindows.Reset();
		return;
	}

	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();
	const float Now = World->GetTimeSeconds();

	for (int32 Index = TrackedSwitchWindows.Num() - 1; Index >= 0; --Index)
	{
		const FYSTrackedSwitchWindow& Tracked = TrackedSwitchWindows[Index];
		UAbilitySystemComponent* ASC = Tracked.ASC.Get();
		const FYSSwitchWindowCloseCondition* Condition = Settings->FindSwitchWindowCloseCondition(Tracked.Trigger);

		if (IsValid(ASC) == false || ASC->GetActiveGameplayEffect(Tracked.Handle) == nullptr || Condition == nullptr)
		{
			TrackedSwitchWindows.RemoveAt(Index);
			continue;
		}

		FYSSwitchWindowCloseContext Context;
		Context.Controller = World->GetFirstPlayerController();
		Context.Pawn = Cast<APawn>(ASC->GetAvatarActor());
		Context.Target = Tracked.Target.Get();
		Context.OpenedFor = Now - Tracked.OpenTime;

		// 기록을 먼저 지운다. GE 제거 콜백 안에서 창이 다시 열리면 배열이 바뀐다.
		if (Condition->CanCloseEarly(Context))
		{
			const FActiveGameplayEffectHandle Handle = Tracked.Handle;
			TrackedSwitchWindows.RemoveAt(Index);
			ASC->RemoveActiveGameplayEffect(Handle);
		}
	}

	if (TrackedSwitchWindows.Num() > 0)
	{
		SwitchWindowPollTimer = World->GetTimerManager().SetTimerForNextTick(this, &ThisClass::PollTrackedSwitchWindows);
	}
}

void UYSSquadSubsystem::CloseSwitchWindow(UAbilitySystemComponent* ASC) const
{
	const TSubclassOf<UGameplayEffect> WindowEffect = GetDefault<UYSDeveloperSettings>()->SwitchWindowEffect;

	if (IsValid(ASC) == false || WindowEffect == nullptr)
	{
		return;
	}

	ASC->RemoveActiveGameplayEffectBySourceEffect(WindowEffect, nullptr);
}

void UYSSquadSubsystem::ReportSwitchAttack(const FYSSwitchAttackReport& Report)
{
	if (const UWorld* World = GetWorld())
	{
		SwitchAbuseStates.FindOrAdd(GetAbuseStateKey(Report.Trigger)).Record(Report.Target, World->GetTimeSeconds());
	}

	OnSwitchAttackFired.Broadcast(Report);
}

bool UYSSquadSubsystem::TryOpenSwitchWindow(EYSSwitchTrigger Trigger, AActor* Target, float BaseCost)
{
	float Cost = BaseCost;

	if (EvaluateSwitchWindow(Trigger, Target, BaseCost, Cost) == false)
	{
		return false;
	}

	UYSAbilitySystemComponent* ASC = GetActiveASC();

	// 게이지를 쓰기 전에 창을 걸 곳부터 본다.
	if (IsValid(ASC) == false)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Squad] 스위치 창을 열지 못했다 — 필드 캐릭터 ASC 가 없다 (Trigger=%s, 게이지 미소모)."), *UEnum::GetValueAsString(Trigger));
		return false;
	}

	if (TryConsumeGauge(Cost) == false)
	{
		return false;
	}

	if (OpenSwitchWindow(Trigger, ASC, Target) == false)
	{
		AddTagGauge(Cost);
		return false;
	}

	return true;
}

float UYSSquadSubsystem::GetSwitchEffectScale(const AActor* Target) const
{
	const FYSSwitchAbusePolicy* Policy = GetDefault<UYSDeveloperSettings>()->ResolveSwitchAbusePolicy(GetActiveASC());
	const UWorld* World = GetWorld();

	if (Policy == nullptr || World == nullptr)
	{
		return 1.f;
	}

	return Policy->GetEffectScale(GetAbuseState(LastOpenTrigger), Target, World->GetTimeSeconds());
}

float UYSSquadSubsystem::GetSwitchAbuseCooldownRemaining(const AActor* Target) const
{
	const FYSSwitchAbusePolicy* Policy = GetDefault<UYSDeveloperSettings>()->ResolveSwitchAbusePolicy(GetActiveASC());
	const UWorld* World = GetWorld();

	if (Policy == nullptr || World == nullptr)
	{
		return 0.f;
	}

	return Policy->GetCooldownRemaining(GetAbuseState(LastOpenTrigger), Target, World->GetTimeSeconds());
}

AActor* UYSSquadSubsystem::GetCurrentCombatTarget() const
{
	const UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const UYSCombatTargetComponent* CombatTarget = UYSCombatTargetComponent::Get(PC);

	return IsValid(CombatTarget) ? CombatTarget->GetCurrentTarget() : nullptr;
}

bool UYSSquadSubsystem::ForceTagOnDown()
{
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		if (Index == ActiveSlot || IsSlotAlive(Index) == false)
		{
			continue;
		}

		UE_LOG(LogTemp, Log, TEXT("[Squad] 다운 강제 교대 — 슬롯 %d 가 쓰러져 생존 슬롯 %d 로 교대한다."), ActiveSlot, Index);
		PerformTag(Index, false);
		return true;
	}

	UE_LOG(LogTemp, Log, TEXT("[Squad] 전멸 판정 — 생존 대원 없음 (슬롯 수 %d)."), Slots.Num());

	if (UYSCombatEventSubsystem* CombatEvents = UYSCombatEventSubsystem::Get(this))
	{
		CombatEvents->OnSquadWiped.Broadcast();
	}

	return false;
}

void UYSSquadSubsystem::PerformTag(int32 NewSlot, bool bSwitchAttack, bool bOpenSwitchWindow)
{
	UWorld* World = GetWorld();
	if (!IsValid(World) || !Slots.IsValidIndex(NewSlot))
	{
		return;
	}

	const int32 OldSlot = ActiveSlot;
	APawn* OldPawn = Slots.IsValidIndex(OldSlot) ? Slots[OldSlot].Pawn : nullptr;
	APawn* NewPawn = Slots[NewSlot].Pawn;

	if (!IsValid(NewPawn))
	{
		return;
	}

	if (IsValid(OldPawn))
	{
		NewPawn->SetActorTransform(OldPawn->GetActorTransform(), false, nullptr, ETeleportType::TeleportPhysics);
	}

	// 들어간 캐릭터에게 창이 남으면 적이 느린 채로 이어진다.
	CloseSwitchWindow(GetASC(OldSlot));

	ActiveSlot = NewSlot;

	// 벤치 번호는 필드 대원 기준이다. 교대가 났으면 쥐고 있던 키의 판정은 버린다.
	ClearBenchHold();

	SetPawnActive(NewPawn, true);

	// 숨기면 AI 가 이전 대원을 잊는다. 그 전에 새 대원으로 넘겨 싸움이 끊기지 않게 한다.
	UYSAIPerceptionComponent::HandOverTarget(OldPawn, NewPawn);
	SetPawnActive(OldPawn, false);

	// 소유권 이전 — 카메라는 짧게 블렌드해야 교대가 뚝 끊기지 않는다
	if (APlayerController* PC = Cast<APlayerController>(GetWorld()->GetFirstPlayerController()))
	{
		// 빙의는 조작 회전을 새 캐릭터의 몸 방향으로 덮어쓴다. 보던 방향을 지켜야 카메라가 대상만 바뀐다.
		const FRotator ViewRotation = PC->GetControlRotation();

		PC->UnPossess();
		PC->Possess(NewPawn);
		PC->SetControlRotation(ViewRotation);
		PC->SetViewTargetWithBlend(NewPawn, GetDefault<UYSDeveloperSettings>()->TagSwapCameraBlendTime);
	}

	UE_LOG(LogTemp, Log, TEXT("[Squad] 교대 슬롯 %d → %d (%s)"), OldSlot, NewSlot, *GetNameSafe(NewPawn));

	ApplyTagSwapEnterEffect(NewSlot);
	RefreshBackupPassives();

	World->GetTimerManager().SetTimer(TagCooldownTimer, GetDefault<UYSDeveloperSettings>()->TagCooldown, /*bLoop=*/false);
	
	OnActiveSlotChanged.Broadcast(OldSlot, NewSlot);

	// 창을 먼저 연다. 진입기 이벤트가 같은 프레임에 들어온 입력을 Switch 상태로 해석하게 하기 위해서다.
	if (bOpenSwitchWindow)
	{
		OpenSwitchWindow(EYSSwitchTrigger::TagSwap, GetASC(NewSlot), GetCurrentCombatTarget());
	}

	if (bSwitchAttack == false)
	{
		return;
	}

	World->GetTimerManager().SetTimer(SwitchEntryCooldownTimer, GetDefault<UYSDeveloperSettings>()->SwitchEntryCooldown, /*bLoop=*/false);

	FGameplayEventData EventData;
	EventData.EventTag = YSTags::Event_TagEnter;
	EventData.Instigator = NewPawn;

	UYSAbilitySystemComponent* NewASC = GetASC(NewSlot);
	int32 TriggeredCount = 0;

	if (IsValid(NewASC))
	{
		TriggeredCount = NewASC->HandleGameplayEvent(YSTags::Event_TagEnter, &EventData);
	}

	UE_LOG(LogTemp, Log, TEXT("[Squad] 진입기 교대 — %s 에 진입 이벤트, 켜진 진입기 %d개"), *GetNameSafe(NewPawn), TriggeredCount);
	UE_CLOG(TriggeredCount == 0, LogTemp, Warning, TEXT("[Squad] %s 에 진입 이벤트(Event.TagEnter)로 켜지는 어빌리티가 없다. 게이지만 쓰고 맨몸으로 들어왔다."), *GetNameSafe(NewPawn));
}

void UYSSquadSubsystem::RefreshBackupPassives()
{
	UYSAbilitySystemComponent* FieldASC = GetASC(ActiveSlot);
	if (IsValid(FieldASC) == false )
	{
		return;
	}

	UYSAbilityDataAsset* DataAsset = UYSAbilityDataAsset::GetDataAssetFromAbilitySystemComponent(FieldASC);
	if (IsValid(DataAsset) == false)
	{
		return;
	}
	
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		FYSSquadSlot& Slot = Slots[Index];

		// 대상이 바뀌어 이전 백업 패시브는 전부 제거한다. 핸들이 가리키는 ASC 가 이미 교체됐을 수 있어 각 슬롯 ASC 에서 개별 제거한다.
		if (Slot.BackupHandleOnField.IsValid())
		{
			for (int32 Inner = 0; Inner < Slots.Num(); ++Inner)
			{
				if (UYSAbilitySystemComponent* ASC = GetASC(Inner))
				{
					ASC->RemoveActiveGameplayEffect(Slot.BackupHandleOnField);
				}
			}
			Slot.BackupHandleOnField.Invalidate();
		}
		

		if (Index == ActiveSlot)
		{
			continue;
		}

		if (TSubclassOf<UGameplayEffect> BackupPassiveEffect = DataAsset->GetBackupPassiveEffect())
		{
			FGameplayEffectContextHandle Context = FieldASC->MakeEffectContext();
			Context.AddSourceObject(FieldASC);

			const FGameplayEffectSpecHandle Spec =
				FieldASC->MakeOutgoingSpec(BackupPassiveEffect, 1.f, Context);

			if (Spec.IsValid())
			{
				Slot.BackupHandleOnField = FieldASC->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
			}
		}
	}
}

void UYSSquadSubsystem::SetPawnActive(APawn* Pawn, bool bActive)
{
	if (!IsValid(Pawn))
	{
		return;
	}

	Pawn->SetActorHiddenInGame(!bActive);
	Pawn->SetActorEnableCollision(bActive);
	
	Pawn->SetActorTickEnabled(bActive);

	// 나올 때 넣는 것은 AYSCharacterPlayer::PossessedBy 가 한다.
	if (bActive == false)
	{
		UYSAIPerceptionComponent::RemoveSource(Pawn);
	}
}

bool UYSSquadSubsystem::IsTagOnCooldown() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimerManager().IsTimerActive(TagCooldownTimer);
}

bool UYSSquadSubsystem::IsSwitchEntryOnCooldown() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimerManager().IsTimerActive(SwitchEntryCooldownTimer);
}

bool UYSSquadSubsystem::IsTargetSelectOnCooldown() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimerManager().IsTimerActive(TargetSelectCooldownTimer);
}

bool UYSSquadSubsystem::IsSelectingTarget() const
{
	const UYSAbilitySystemComponent* ASC = GetActiveASC();

	if (IsValid(ASC) == false || LastOpenTrigger != EYSSwitchTrigger::TargetSwitch)
	{
		return false;
	}

	// 다른 상태가 창을 덮으면 클릭이 전환 공격으로 가지 않는다. 그동안은 고르는 중으로 보지 않는다.
	const UYSInputStateMachineComponent* InputStateMachine = UYSInputStateMachineComponent::Get(ASC->GetAvatarActor());
	const FName WindowState = GetDefault<UYSDeveloperSettings>()->GetSwitchWindowState();

	return IsValid(InputStateMachine) && WindowState.IsNone() == false && InputStateMachine->IsCurrentState(WindowState);
}

APawn* UYSSquadSubsystem::GetActivePawn() const
{
	return Slots.IsValidIndex(ActiveSlot) ? Slots[ActiveSlot].Pawn : nullptr;
}

void UYSSquadSubsystem::AddTagGauge(float Amount)
{
	if (Amount <= 0.f)
	{
		return;
	}

	const float Old = TagGauge;
	TagGauge = FMath::Clamp(TagGauge + Amount, 0.f, GetDefault<UYSDeveloperSettings>()->MaxTagGauge);

	if (!FMath::IsNearlyEqual(Old, TagGauge))
	{
		OnTagGaugeChanged.Broadcast(TagGauge);
	}
}

bool UYSSquadSubsystem::TryConsumeGauge(float Cost)
{
	if (Cost <= 0.f)
	{
		return true;
	}

	if (TagGauge + KINDA_SMALL_NUMBER < Cost)
	{
		return false;
	}

	TagGauge = FMath::Clamp(TagGauge - Cost, 0.f, GetDefault<UYSDeveloperSettings>()->MaxTagGauge);
	OnTagGaugeChanged.Broadcast(TagGauge);
	return true;
}

bool UYSSquadSubsystem::GetSlotInfo(int32 SlotIndex, FYSCharacterInfo& OutDefinition, UYSAbilitySystemComponent*& OutASC) const
{
	OutASC = nullptr;

	if (!Slots.IsValidIndex(SlotIndex))
	{
		return false;
	}

	OutDefinition = Slots[SlotIndex].CharacterInfo;
	OutASC = GetASC(SlotIndex);
	return true;
}

UYSAbilitySystemComponent* UYSSquadSubsystem::GetActiveASC() const
{
	if (Slots.Num() > 0)
	{
		return GetASC(ActiveSlot);
	}

	// 스쿼드 없이 띄운 맵(캐릭터 1명)은 조종 중인 폰이 필드 캐릭터다.
	const UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	APawn* Pawn = IsValid(PC) ? PC->GetPawn() : nullptr;
	UYSAbilitySystemComponent* ASC = IsValid(Pawn) ? Pawn->FindComponentByClass<UYSAbilitySystemComponent>() : nullptr;

	UE_CLOG(IsValid(ASC), LogTemp, Verbose, TEXT("[Squad] 스쿼드가 비어 조종 중인 폰(%s)의 ASC 를 필드 캐릭터로 쓴다."), *GetNameSafe(Pawn));
	return ASC;
}

UYSAbilitySystemComponent* UYSSquadSubsystem::GetASC(int32 SlotIndex) const
{
	if (!Slots.IsValidIndex(SlotIndex) || !IsValid(Slots[SlotIndex].Pawn))
	{
		return nullptr;
	}

	return Slots[SlotIndex].Pawn->FindComponentByClass<UYSAbilitySystemComponent>();
}

namespace YSSquadInput
{
	// 배열 순서가 벤치 번호다. 벤치 키가 늘면 여기에 태그만 더한다.
	TArray<FGameplayTag> GetBenchInputs()
	{
		return { YSInputTags::InputSwap1, YSInputTags::InputSwap2 };
	}
}

void UYSSquadSubsystem::HandleRawInput(const FGameplayTag& InputTag, EYSInputPhase InputPhase)
{
	const int32 BenchIndex = YSSquadInput::GetBenchInputs().IndexOfByKey(InputTag);

	if (BenchIndex == INDEX_NONE)
	{
		return;
	}

	if (InputPhase == EYSInputPhase::Pressed)
	{
		BeginBenchHold(BenchIndex);
		return;
	}

	// 홀드 시간 전에 뗐으면 탭이다.
	if (BenchIndex == HeldBenchIndex)
	{
		ResolveBenchHold(false);
	}
}

void UYSSquadSubsystem::BeginBenchHold(int32 BenchIndex)
{
	UWorld* World = GetWorld();
	const float HoldTime = GetDefault<UYSDeveloperSettings>()->TagSwapHoldTime;

	HeldBenchIndex = BenchIndex;

	if (IsValid(World) == false || HoldTime <= 0.f)
	{
		ResolveBenchHold(false);
		return;
	}

	World->GetTimerManager().SetTimer(BenchHoldTimer, this, &ThisClass::HandleBenchHoldElapsed, HoldTime, /*bLoop=*/false);
}

void UYSSquadSubsystem::HandleBenchHoldElapsed()
{
	const TArray<FGameplayTag> BenchInputs = YSSquadInput::GetBenchInputs();
	const UYSInputStateMachineComponent* InputStateMachine = UYSInputStateMachineComponent::Get(GetActivePawn());

	// 입력이 막힌 동안 눌렀다 뗀 키는 막힘이 풀린 뒤 누름만 온다. 지금 눌려 있을 때만 홀드다.
	const bool bStillHeld = IsValid(InputStateMachine) && BenchInputs.IsValidIndex(HeldBenchIndex) && InputStateMachine->IsInputHeld(BenchInputs[HeldBenchIndex]);

	ResolveBenchHold(bStillHeld);
}

void UYSSquadSubsystem::ResolveBenchHold(bool bSwitchAttack)
{
	const int32 BenchIndex = HeldBenchIndex;
	ClearBenchHold();

	const int32 SlotIndex = GetBenchSlot(BenchIndex);

	if (SlotIndex == INDEX_NONE)
	{
		UE_LOG(LogTemp, Log, TEXT("[Squad] 교대 무시 — 벤치 %d번 대원이 없다."), BenchIndex + 1);
		return;
	}

	RequestTag(SlotIndex, bSwitchAttack);
}

void UYSSquadSubsystem::ClearBenchHold()
{
	HeldBenchIndex = INDEX_NONE;

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(BenchHoldTimer);
	}
}

void UYSSquadSubsystem::BindSlotInputs()
{
	const TArray<FGameplayTag> BenchInputs = YSSquadInput::GetBenchInputs();

	for (const FYSSquadSlot& Slot : Slots)
	{
		if ( UYSAbilitySystemComponent* ASC = UYSAbilitySystemComponent::Get(Slot.Pawn) )
		{
			ASC->OnAbilityHit.RemoveAll(this);
			ASC->OnAbilityHit.AddUObject(this, &ThisClass::HandleAbilityHit);
		}

		UYSInputStateMachineComponent* InputStateMachine = UYSInputStateMachineComponent::Get(Slot.Pawn);

		if (IsValid(InputStateMachine) == false)
		{
			continue;
		}

		// 교대는 어빌리티가 아니다. 활성 콤보가 1 · 2 를 받아 체인을 끊지 않게 소비 등록한다.
		InputStateMachine->OnRawInputAccepted.AddUniqueDynamic(this, &ThisClass::HandleRawInput);

		for (const FGameplayTag& Tag : BenchInputs)
		{
			InputStateMachine->ClaimRawInput(Tag, this);
		}
	}
}

void UYSSquadSubsystem::UnbindSlotInputs()
{
	for (const FYSSquadSlot& Slot : Slots)
	{
		if ( UYSAbilitySystemComponent* ASC = IsValid(Slot.Pawn) ? UYSAbilitySystemComponent::Get(Slot.Pawn) : nullptr )
		{
			ASC->OnAbilityHit.RemoveAll(this);
		}

		UYSInputStateMachineComponent* InputStateMachine = IsValid(Slot.Pawn) ? UYSInputStateMachineComponent::Get(Slot.Pawn) : nullptr;

		if (IsValid(InputStateMachine) == false)
		{
			continue;
		}

		InputStateMachine->OnRawInputAccepted.RemoveDynamic(this, &ThisClass::HandleRawInput);
		InputStateMachine->ReleaseRawInputs(this);
	}
}

int32 UYSSquadSubsystem::GetBenchSlot(int32 BenchIndex) const
{
	int32 Bench = 0;

	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		if (Index == ActiveSlot)
		{
			continue;
		}

		if (Bench == BenchIndex)
		{
			return Index;
		}

		++Bench;
	}

	return INDEX_NONE;
}

bool UYSSquadSubsystem::IsSlotAlive(int32 SlotIndex) const
{
	const UYSAbilitySystemComponent* ASC = GetASC(SlotIndex);
	const UYSCharacterAttributeSetBase* Attributes = IsValid(ASC) ? ASC->GetSet<UYSCharacterAttributeSetBase>() : nullptr;

	if (Attributes == nullptr)
	{
		return false;
	}

	return Attributes->GetHp() > 0.f;
}

void UYSSquadSubsystem::InitializeSlotStats(int32 SlotIndex, float HpRatio) const
{
	UYSAbilitySystemComponent* ASC = GetASC(SlotIndex);

	if (IsValid(ASC) == false)
	{
		return;
	}

	// 첫 빙의에 맡기면 벤치 대원이 처음 나올 때 체력이 가득 찬다. 한 번만 도는 초기화라 여기서 먼저 끝낸다.
	ASC->ApplyStatInitialization();

	// 런 효과 · 파츠는 대원 스탯 컴포넌트가 출처마다 모아 건다.
	// 스탯 초기화가 덮지 않게 그 뒤에, 최대치가 바뀌어도 비율이 맞게 체력보다 먼저 부른다.
	if (UYSMemberStatComponent* Stats = Slots[SlotIndex].Pawn->FindComponentByClass<UYSMemberStatComponent>())
	{
		Stats->InitializeForMember(Slots[SlotIndex].MemberIndex);
	}

	UYSCharacterAttributeSetBase* Attributes = const_cast<UYSCharacterAttributeSetBase*>(ASC->GetSet<UYSCharacterAttributeSetBase>());

	if (Attributes == nullptr)
	{
		return;
	}

	// SetHp 로 0 을 넣으면 방금 쓰러진 것으로 처리돼 처치 알림과 강제 교대가 나간다.
	Attributes->InitHp(Attributes->GetMaxHp() * FMath::Clamp(HpRatio, 0.f, 1.f));
}

void UYSSquadSubsystem::ApplyEffectToMembers(TSubclassOf<UGameplayEffect> Effect) const
{
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		if (IsSlotAlive(Index) == false)
		{
			continue;
		}

		ApplyEffectToSlot(Index, Effect);
	}
}

void UYSSquadSubsystem::ApplyEffectToSlot(int32 SlotIndex, TSubclassOf<UGameplayEffect> Effect) const
{
	UYSAbilitySystemComponent* ASC = GetASC(SlotIndex);

	if (IsValid(ASC) == false || Effect == nullptr)
	{
		return;
	}

	const FGameplayEffectSpecHandle Spec = ASC->MakeOutgoingSpec(Effect, 1.f, ASC->MakeEffectContext());

	if (Spec.IsValid() == false)
	{
		return;
	}

	ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());

	// 기본 스탯을 올린 효과면 파생 스탯을 다시 내야 반영된다. 어느 어트리뷰트를 올리든 같은 길이다.
	ASC->RefreshDerivedStats();
}

bool UYSSquadSubsystem::GetMemberHpRatio(int32 MemberIndex, float& OutRatio) const
{
	const int32 SlotIndex = Slots.IndexOfByPredicate([MemberIndex](const FYSSquadSlot& Slot) { return Slot.MemberIndex == MemberIndex; });

	if (Slots.IsValidIndex(SlotIndex) == false)
	{
		return false;
	}

	// 쓰러진 폰은 사망 몽타주 뒤에 파괴된다. 슬롯은 있는데 폰이 없으면 다운이다.
	if (IsSlotAlive(SlotIndex) == false)
	{
		OutRatio = 0.f;
		return true;
	}

	const UYSCharacterAttributeSetBase* Attributes = GetASC(SlotIndex)->GetSet<UYSCharacterAttributeSetBase>();
	OutRatio = Attributes->GetHp() / FMath::Max(Attributes->GetMaxHp(), UE_KINDA_SMALL_NUMBER);
	return true;
}

void UYSSquadSubsystem::ApplyTagSwapEnterEffect(int32 SlotIndex) const
{
	const TSubclassOf<UGameplayEffect> EnterEffect = GetDefault<UYSDeveloperSettings>()->TagSwapEnterEffect;
	UYSAbilitySystemComponent* ASC = GetASC(SlotIndex);

	if (EnterEffect == nullptr)
	{
		static bool bWarned = false;
		UE_CLOG(bWarned == false, LogTemp, Warning, TEXT("[Squad] 교대 진입 GE 가 비어 있어 교대 무적이 없다. YS Developer Settings 에서 채워야 한다."));
		bWarned = true;
		return;
	}

	if (IsValid(ASC) == false)
	{
		return;
	}

	const FGameplayEffectSpecHandle Spec = ASC->MakeOutgoingSpec(EnterEffect, 1.f, ASC->MakeEffectContext());

	if (Spec.IsValid() == false)
	{
		return;
	}

	const FActiveGameplayEffectHandle Handle = ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());

	UE_LOG(LogTemp, Log, TEXT("[Squad] 교대 진입 GE %s → %s (%s)"),
		*GetNameSafe(EnterEffect), *GetNameSafe(ASC->GetOwner()), Handle.WasSuccessfullyApplied() ? TEXT("걸림") : TEXT("안 걸림"));
}

#if !UE_BUILD_SHIPPING
namespace YSSquadTest
{
	UWorld* FindGameWorld(UWorld* World)
	{
		if (IsValid(World) && World->IsGameWorld())
		{
			return World;
		}

		// 에디터 콘솔에서 치면 에디터 월드가 온다. 도는 PIE 월드로 보낸다.
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if ((Context.WorldType == EWorldType::PIE || Context.WorldType == EWorldType::Game) && IsValid(Context.World()))
			{
				return Context.World();
			}
		}

		return nullptr;
	}

	void Run(const TArray<FString>& Args, UWorld* InWorld)
	{
		UWorld* World = FindGameWorld(InWorld);
		UGameInstance* GameInstance = IsValid(World) ? World->GetGameInstance() : nullptr;
		UYSSquadSubsystem* Squad = IsValid(GameInstance) ? GameInstance->GetSubsystem<UYSSquadSubsystem>() : nullptr;
		APlayerController* PC = IsValid(World) ? World->GetFirstPlayerController() : nullptr;
		const UDataTable* Table = GetDefault<UYSDeveloperSettings>()->GetCharacterTable();

		if (IsValid(Squad) == false || IsValid(PC) == false || Table == nullptr)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Squad] 시험 편성 실패 — 도는 게임 월드 · 플레이어 · 캐릭터 표 중 하나가 없다."));
			return;
		}

		TArray<FYSCharacterInfo> Definitions;

		for (const FString& Arg : Args)
		{
			const FYSCharacterInfo* Info = Table->FindRow<FYSCharacterInfo>(FName(*Arg), TEXT("SquadTest"), false);

			if (Info == nullptr)
			{
				UE_LOG(LogTemp, Warning, TEXT("[Squad] 시험 편성 — 캐릭터 표에 행 %s 이 없어 뺐다."), *Arg);
				continue;
			}

			Definitions.Add(*Info);
		}

		if (Definitions.IsEmpty())
		{
			UE_LOG(LogTemp, Warning, TEXT("[Squad] 시험 편성 실패 — 띄울 행이 없다."));
			return;
		}

		// 맵이 띄운 기본 폰과 앞서 띄운 시험 대원은 새 스쿼드를 세운 뒤 치운다. 그 자리에 새로 세운다.
		TArray<AActor*> OldPawns;
		APawn* ControlledPawn = PC->GetPawn();
		const FTransform SpawnTransform = IsValid(ControlledPawn) ? ControlledPawn->GetActorTransform() : FTransform::Identity;

		if (IsValid(ControlledPawn))
		{
			OldPawns.Add(ControlledPawn);
		}

		for (int32 Index = 0; Index < Squad->GetSlotCount(); ++Index)
		{
			FYSCharacterInfo Unused;
			UYSAbilitySystemComponent* ASC = nullptr;

			if (Squad->GetSlotInfo(Index, Unused, ASC) && IsValid(ASC))
			{
				OldPawns.AddUnique(ASC->GetOwner());
			}
		}

		for (AActor* OldPawn : OldPawns)
		{
			OldPawn->SetActorEnableCollision(false);
		}

		Squad->InitializeSquad(Definitions, SpawnTransform, TArray<float>());

		for (AActor* OldPawn : OldPawns)
		{
			OldPawn->Destroy();
		}

		UE_LOG(LogTemp, Log, TEXT("[Squad] 시험 편성 %d명: %s"), Squad->GetSlotCount(), *FString::Join(Args, TEXT(" ")));
	}

	FAutoConsoleCommandWithWorldAndArgs Command(
		TEXT("YS.Squad.Test"),
		TEXT("시험용 스쿼드를 캐릭터 표 행 이름으로 띄운다. 첫 행이 필드 대원이다. 예: YS.Squad.Test RyzaskaHon"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Run));
}
#endif
