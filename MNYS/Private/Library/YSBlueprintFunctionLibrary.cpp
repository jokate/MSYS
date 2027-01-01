// Fill out your copyright notice in the Description page of Project Settings.


#include "Library/YSBlueprintFunctionLibrary.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "GenericTeamAgentInterface.h"
#include "NavigationSystem.h"
#include "NiagaraFunctionLibrary.h"
#include "YSAbilitySystemComponent.h"
#include "YSBattleActor.h"
#include "YSDeveloperSettings.h"
#include "Ability/YSGameplayAbility.h"
#include "Ability/AbilityComponent/YSAbilityPlayback.h"
#include "AnimNotify/YSAnimNotify_SendGameplayEvent.h"
#include "AnimNotifyState/YSAnimNotifyState_SendGameplayTagEvent.h"
#include "Animation/AnimMontage.h"
#include "AttackableActor/YSAttackableBase.h"
#include "AttackableActor/YSHitPayload.h"
#include "AttackableActor/YSTelegraphActor.h"
#include "AttackableActor/DamageEffect/YSDamageEffect.h"
#include "Character/YSCharacterBase.h"
#include "Character/YSMonster.h"
#include "Character/AttributeSet/YSGroggyAttributeSet.h"
#include "Character/AttributeSet/YSCharacterAttributeSetBase.h"
#include "Camera/PlayerCameraManager.h"
#include "Character/Components/YSCameraManageComponent.h"
#include "AI/Component/YSAIPerceptionComponent.h"
#include "Data/YSAmmoTypes.h"
#include "Character/Components/YSCombatTargetComponent.h"
#include "Character/Components/YSTargetingComponent.h"
#include "Framework/YSGameModeBase.h"
#include "General/YSDefine.h"
#include "General/YSGameplayTag.h"
#include "Interface/YSDamageProxy.h"
#include "Interface/YSLinkedActor.h"
#include "Perception/AISense_Damage.h"
#include "Subsystem/YSCombatEventSubsystem.h"
#include "Subsystem/YSObjectPoolingSubsystem.h"

namespace
{
	float GetRelativeEvaluationMultiplier(const UYSCharacterAttributeSetBase* Owner, const UYSCharacterAttributeSetBase* Target)
	{
		const UAbilitySystemComponent* OwnerASC = Owner->GetOwningAbilitySystemComponent();
		if (IsValid(OwnerASC) == false || OwnerASC->HasMatchingGameplayTag(YSTags::Passive_RelativeEvaluation) == false)
			return 1.f;

		// HP 비율 비교를 교차곱으로 해서 MaxHp 0 나눗셈을 피한다
		const bool bTargetHealthier = Owner->GetHp() * Target->GetMaxHp() < Target->GetHp() * Owner->GetMaxHp();
		return bTargetHealthier ? GetDefault<UYSDeveloperSettings>()->RelativeEvaluationBonus : 1.f;
	}

	bool LaunchesTarget(const FYSDamageInfo& DamageInfo, AActor* Target)
	{
		FYSDamageEffectContext Context;
		Context.Target = Target;

		for ( const FInstancedStruct& Instanced : DamageInfo.DamageEffects )
		{
			const FYSDamageEffectBase* Effect = Instanced.GetPtr<FYSDamageEffectBase>();

			if ( Effect != nullptr && Effect->LaunchesTarget() && Effect->CanApply(Context) )
			{
				return true;
			}
		}

		return false;
	}
}

float UYSBlueprintFunctionLibrary::GetFinalDamage(const UYSCharacterAttributeSetBase* Owner,
                                                  const UYSCharacterAttributeSetBase* Target, const FName& SkillID, float EffectScale)
{
	const FYSDamageInfo* DamageInfo = UYSDeveloperSettings::GetDamageInfo(SkillID);

	if (IsValid(Owner) == false || IsValid(Target) == false )
		return 0.f;

	if ( DamageInfo == nullptr )
		return 0.f;

	float BaselineDamage = DamageInfo->DamageType == EYSDamageType::Melee ? Owner->GetMeleeAttackDmg() : Owner->GetRangedAttackDmg();

	// (공격 데미지 * 공격 계수) * (1 - DefenceRate) * 받는 피해 배율 * 상대평가 * 대상 상태 배율 * 효과 배율 + 고정 데미지. 고정 데미지는 배율을 받지 않는다.
	float ScaledDamage = ( BaselineDamage * DamageInfo->DamageMultiplier ) * ( 1 - Target->GetDefenseRate()) * Target->GetIncomingDamageMultiplier();
	ScaledDamage *= GetRelativeEvaluationMultiplier(Owner, Target);

	if ( const UAbilitySystemComponent* TargetASC = Target->GetOwningAbilitySystemComponent() )
	{
		for ( const TPair<FGameplayTag, float>& StateMultiplier : DamageInfo->TargetStateMultipliers )
		{
			if ( TargetASC->HasMatchingGameplayTag(StateMultiplier.Key) )
			{
				ScaledDamage *= StateMultiplier.Value;
			}
		}
	}

	return ScaledDamage * EffectScale + DamageInfo->AdditiveTrueDamage;
}

bool UYSBlueprintFunctionLibrary::AdmitHit(AActor* Instigator, AActor* Target, TSet<TWeakObjectPtr<AActor>>* JustAvoidGranted, AActor* Source, EYSHitTrait HitTraits)
{
	if ( IsValid(Instigator) == false || IsValid(Target) == false )
		return false;

	UAbilitySystemComponent* OwnerASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Instigator);
	if ( IsValid(OwnerASC) == false || IsValid(OwnerASC->GetSet<UYSCharacterAttributeSetBase>()) == false )
		return false;

	const IGenericTeamAgentInterface* TeamAgent = Cast<IGenericTeamAgentInterface>(Instigator);
	if ( TeamAgent == nullptr || TeamAgent->GetTeamAttitudeTowards(*Target) == ETeamAttitude::Friendly )
		return false;

	const IYSBattleActor* BattleActor = Cast<IYSBattleActor>(Target);
	if ( BattleActor == nullptr || BattleActor->IsDead() )
		return false;

	UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target);
	if ( IsValid(TargetASC) == false || IsValid(TargetASC->GetSet<UYSCharacterAttributeSetBase>()) == false )
		return false;

	// 저스트 회피 창: 피해 대신 버프를 부여한다. 이 시점의 버프가 이펙트 출력을 담당한다.
	if ( TargetASC->HasMatchingGameplayTag(YSTags::JustAvoid_Window) )
	{
		// 회피 무적으로 피하는 것은 같고 보상만 없다.
		if ( EnumHasAnyFlags(HitTraits, EYSHitTrait::Unjustable) )
		{
			return false;
		}

		// 이 창에서 이미 줬으면 다시 걸지 않는다 (Add 가 이미 있었다고 알려 준다).
		bool bAlreadyGranted = false;
		if ( JustAvoidGranted != nullptr )
		{
			JustAvoidGranted->Add(Target, &bAlreadyGranted);
		}

		const UYSDeveloperSettings* DevSetting = GetDefault<UYSDeveloperSettings>();

		if ( bAlreadyGranted == false && IsValid(DevSetting) && DevSetting->JustAvoidGameplayEffect != nullptr )
		{
			FGameplayEffectContextHandle EffectContextHandle = OwnerASC->MakeEffectContext();
			// 반격 락온이 EffectCauser 로 근거리 · 원거리를 가른다.
			EffectContextHandle.AddInstigator(Instigator, IsValid(Source) ? Source : Instigator);
			FGameplayEffectSpec Spec(DevSetting->JustAvoidGameplayEffect.GetDefaultObject(), EffectContextHandle);
			Spec.AddDynamicAssetTag(YSTags::Event_JustAvoid);

			OwnerASC->ApplyGameplayEffectSpecToTarget(Spec, TargetASC);
		}

		UYSCombatEventSubsystem* CombatEvents = UYSCombatEventSubsystem::Get(Target);

		if ( bAlreadyGranted == false && IsValid(CombatEvents) )
		{
			CombatEvents->OnJustAvoided.Broadcast(Target);
		}

		return false;
	}

	// 창이 닫혔으면 다음 창에서 다시 받을 수 있게 기록을 지운다.
	if ( JustAvoidGranted != nullptr )
	{
		JustAvoidGranted->Remove(Target);
	}

	return TargetASC->HasMatchingGameplayTag(YSTags::Invincible) == false;
}

void UYSBlueprintFunctionLibrary::SendHitEventToTarget(AActor* Instigator, AActor* Target, const FName& SkillID, float EffectScale, bool bHeavyAttack)
{
	SendHitEventWithTraits(Instigator, Target, SkillID, EffectScale, bHeavyAttack ? EYSHitTrait::Heavy : EYSHitTrait::None);
}

float UYSBlueprintFunctionLibrary::SendHitEventWithTraits(AActor* Instigator, AActor* Target, const FName& SkillID, float EffectScale, EYSHitTrait HitTraits)
{
	const FYSDamageInfo* DamageInfo = UYSDeveloperSettings::GetDamageInfo(SkillID);

	if ( DamageInfo == nullptr )
		return 0.f;

	UYSAbilitySystemComponent* ASC = UYSAbilitySystemComponent::Get(Instigator);
	UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target);

	if ( IsValid(ASC) == false || IsValid(TargetASC) == false )
		return 0.f;

	// 무적이면 피해가 통째로 버려진다(AttributeSet). 그로기 피해 · 적중 · 처치 · 피격 모션(HitTag)도 보내지 않는다.
	if ( TargetASC->HasMatchingGameplayTag(YSTags::Invincible) )
		return 0.f;

	const UYSCharacterAttributeSetBase* TargetSet = TargetASC->GetSet<UYSCharacterAttributeSetBase>();
	const float HpBefore = TargetSet != nullptr ? TargetSet->GetHp() : 0.f;
	const bool bWasAlive = HpBefore > 0.f;

	float FinalDamage = GetFinalDamage(ASC->GetSet<UYSCharacterAttributeSetBase>(), TargetSet, SkillID, EffectScale);
	TargetASC->SetNumericAttributeBase(UYSCharacterAttributeSetBase::GetIncomingDamageAttribute(), FinalDamage);

	// 뒤의 이벤트가 체력을 또 바꿀 수 있어 여기서 잰다.
	const float DealtDamage = TargetSet != nullptr ? FMath::Max(HpBefore - TargetSet->GetHp(), 0.f) : 0.f;

	FGameplayEventData EventData;
	EventData.Instigator = Instigator;
	EventData.Target = Target;
	EventData.EventMagnitude = FinalDamage;

	ASC->HandleDamageEvent(YSTags::Event_OnHit, &EventData, DamageInfo->DamageType);

	if ( UYSCombatEventSubsystem* CombatEvents = UYSCombatEventSubsystem::Get(Target) )
	{
		CombatEvents->OnDamageTaken.Broadcast(Target);
	}

	if ( bWasAlive && TargetSet->GetHp() <= 0.f )
	{
		ASC->HandleDamageEvent(YSTags::Event_OnKill, &EventData, DamageInfo->DamageType);
	}

	const bool bStillAlive = TargetSet != nullptr && TargetSet->GetHp() > 0.f;

	if ( DamageInfo->GroggyDamage > 0.f && bStillAlive )
	{
		UYSGroggyAttributeSet::ApplyGroggyDamage(Instigator, Target, DamageInfo->GroggyDamage * EffectScale);
	}

	const FYSStaggerRule& StaggerRule = GetStaggerRule(Target);

	if ( StaggerRule.AdmitsReaction(HitTraits) )
	{
		const bool bLaunch = LaunchesTarget(*DamageInfo, Target);

		// 띄우기는 이 이벤트 뒤 ApplyHitEffects 에서 걸리고 다음 틱에 뜬다. 리액션이 지금 공중 갈래를 고르게 알려 준다.
		if ( bLaunch && StaggerRule.bLaunchable )
		{
			EventData.TargetTags.AddTag(YSTags::State_Airborne);
		}

		TargetASC->HandleGameplayEvent(StaggerRule.ResolveReaction(DamageInfo->HitTag, bLaunch), &EventData);
	}

	// 세기 0 이하 자극은 엔진이 무효로 본다. 피해 0 히트도 ASC 이벤트처럼 맞음으로 남긴다.
	UAISense_Damage::ReportDamageEvent(Target, Target, Instigator, FMath::Max(FinalDamage, UE_KINDA_SMALL_NUMBER), Instigator->GetActorLocation(), Target->GetActorLocation());

	return DealtDamage;
}

const FYSStaggerRule& UYSBlueprintFunctionLibrary::GetStaggerRule(const AActor* Target)
{
	static const FYSStaggerRule NonMonster;
	const AYSMonster* Monster = Cast<AYSMonster>(Target);

	if ( IsValid(Monster) == false )
	{
		return NonMonster;
	}

	return GetDefault<UYSDeveloperSettings>()->GetStaggerRule(Monster->StaggerGrade);
}

bool UYSBlueprintFunctionLibrary::CanBeLaunched(const AActor* Target)
{
	return GetStaggerRule(Target).bLaunchable;
}

FName UYSBlueprintFunctionLibrary::ResolveDamageRow(const AActor* Target, const FName& DamageRow)
{
	const FYSDamageInfo* DamageInfo = UYSDeveloperSettings::GetDamageInfo(DamageRow);

	if ( DamageInfo == nullptr || DamageInfo->LightGradeDamageRow.IsNone() || IsValid(Cast<AYSMonster>(Target)) == false )
	{
		return DamageRow;
	}

	if ( GetStaggerRule(Target).bUseLightGradeDamageRow == false )
	{
		return DamageRow;
	}

	return DamageInfo->LightGradeDamageRow;
}

void UYSBlueprintFunctionLibrary::SpawnEffects(UObject* WorldContextObject, const FName& DamageRow,
	const FVector& Location, const FRotator& Rotation)
{
	const FYSDamageInfo* DamageInfo = UYSDeveloperSettings::GetDamageInfo(DamageRow);
	
	if ( DamageInfo == nullptr )
	{
		return;
	}
	
	UNiagaraFunctionLibrary::SpawnSystemAtLocation(WorldContextObject, DamageInfo->HitEffect, Location, Rotation);
}

void UYSBlueprintFunctionLibrary::PlayHitImpact(AActor* Instigator, const TArray<AActor*>& Targets, const FName& DamageRow, const FVector& HitPoint)
{
	const FYSDamageInfo* DamageInfo = UYSDeveloperSettings::GetDamageInfo(DamageRow);

	if ( DamageInfo == nullptr )
	{
		return;
	}

	PlayImpact(Instigator, Targets, DamageInfo->Impact, HitPoint);
}

namespace
{
	// APlayerCameraManager::CalcRadialShakeScale 과 같은 식(감쇠 지수 1)이다. 엔진 함수는 protected 이고 셰이크 배율을 받지 않는다.
	float CalcHitPointShakeScale(const FVector& CameraLocation, const FVector& HitPoint, float InnerRadius, float OuterRadius)
	{
		const float Distance = FVector::Dist(CameraLocation, HitPoint);

		if ( InnerRadius >= OuterRadius )
		{
			return Distance < InnerRadius ? 1.f : 0.f;
		}

		return 1.f - FMath::Clamp((Distance - InnerRadius) / (OuterRadius - InnerRadius), 0.f, 1.f);
	}

	// 건 세기를 돌려준다. 0 이면 걸지 않았다.
	float StartImpactShake(APlayerCameraManager* CameraManager, const FYSImpactProfile& Profile, const TOptional<FVector>& HitPoint)
	{
		if ( IsValid(CameraManager) == false || IsValid(Profile.ShakeClass) == false )
		{
			return 0.f;
		}

		if ( Profile.ShakeOuterRadius <= 0.f || HitPoint.IsSet() == false )
		{
			CameraManager->StartCameraShake(Profile.ShakeClass, Profile.ShakeScale);
			return Profile.ShakeScale;
		}

		const FVector CameraLocation = CameraManager->GetCameraLocation();
		const float Scale = Profile.ShakeScale * CalcHitPointShakeScale(CameraLocation, HitPoint.GetValue(), Profile.ShakeInnerRadius, Profile.ShakeOuterRadius);

		if ( Scale <= 0.f )
		{
			return 0.f;
		}

		CameraManager->StartCameraShake(Profile.ShakeClass, Scale, ECameraShakePlaySpace::UserDefined, (HitPoint.GetValue() - CameraLocation).Rotation());
		return Scale;
	}
}

void UYSBlueprintFunctionLibrary::PlayImpact(AActor* Instigator, const TArray<AActor*>& Targets, EYSImpactGrade Grade, const TOptional<FVector>& HitPoint)
{
	UWorld* World = IsValid(Instigator) ? Instigator->GetWorld() : nullptr;
	const FYSImpactProfile* Profile = GetDefault<UYSDeveloperSettings>()->GetImpactProfile(Grade);
	const FString HitPointText = HitPoint.IsSet() ? HitPoint->ToCompactString() : FString(TEXT("없음"));

	if ( World == nullptr || Profile == nullptr )
	{
		UE_LOG(LogTemp, Log, TEXT("[Impact] 등급=%s 임팩트 행 없음 — 정지 0초 · 셰이크 없음 맞은점=%s"), *UEnum::GetValueAsString(Grade), *HitPointText);
		return;
	}

	if ( Profile->TimeDuration > 0.f )
	{
		if ( AYSGameModeBase* GameMode = World->GetAuthGameMode<AYSGameModeBase>() )
		{
			GameMode->StartTimedDilation(Profile->TimeDilation, Profile->TimeDuration, Profile->TimeScope, Instigator, Targets);
		}
	}

	APlayerController* PC = World->GetFirstPlayerController();
	APlayerCameraManager* CameraManager = IsValid(PC) ? PC->PlayerCameraManager.Get() : nullptr;
	const float ShakeScale = StartImpactShake(CameraManager, *Profile, HitPoint);

	UE_LOG(LogTemp, Log, TEXT("[Impact] t=%.3f 등급=%s 정지=%.3f초 시간배율=%.2f 셰이크=%s 세기=%.2f 밖반경=%.0f 맞은점=%s"),
		World->GetTimeSeconds(), *UEnum::GetValueAsString(Grade), Profile->TimeDuration, Profile->TimeDilation,
		*GetNameSafe(Profile->ShakeClass), ShakeScale, Profile->ShakeOuterRadius, *HitPointText);

	if ( IsValid(PC) == false || Profile->ZoomDuration <= 0.f )
	{
		return;
	}

	if ( UYSCameraManageComponent* CameraManage = UYSCameraManageComponent::Get(PC->GetPawn()) )
	{
		CameraManage->PlayImpactZoom(*Profile);
	}
}

AActor* UYSBlueprintFunctionLibrary::AcquirePooledActor(UWorld* World, TSubclassOf<AActor> ActorClass,
	const FTransform& SpawnTransform)
{
	UYSObjectPoolingSubsystem* ObjectPooling = UYSObjectPoolingSubsystem::Get(World);
	if ( IsValid(ObjectPooling) == false || ActorClass == nullptr )
	{
		return nullptr;
	}

	if ( AActor* PooledActor = ObjectPooling->GetPooledActor(ActorClass) )
	{
		PooledActor->SetActorTransform(SpawnTransform);
		return PooledActor;
	}

	AActor* SpawnedActor = World->SpawnActorDeferred<AActor>(ActorClass, SpawnTransform);
	if ( IsValid(SpawnedActor) == false )
	{
		return nullptr;
	}

	ObjectPooling->AddPooledActor(SpawnedActor);

	// 컴포넌트 등록과 BeginPlay 는 여기서 끝난다. 초기화·활성화보다 반드시 먼저여야 한다.
	SpawnedActor->FinishSpawning(SpawnTransform);

	// FinishSpawning 이 스폰 콜리전 정책이나 컨스트럭션 스크립트로 액터를 파괴할 수 있다.
	return IsValid(SpawnedActor) ? SpawnedActor : nullptr;
}

namespace
{
	AActor* SpawnAtTransform(UWorld* World, TSubclassOf<AActor> ActorClass, bool bAttachToActor, const FTransform& SpawnTransform,
		AActor* OwnerActor, AActor* AttachParent, const TSharedPtr<FYSAbilityHitContext>& HitContext, const FYSHitPayload& HitPayload)
	{
		AActor* PooledActor = UYSBlueprintFunctionLibrary::AcquirePooledActor(World, ActorClass, SpawnTransform);
		if (IsValid(PooledActor) == false)
			return nullptr;

		AActor* Instigator = UYSBlueprintFunctionLibrary::ResolveDamageInstigator(OwnerActor);

		if (bAttachToActor && IsValid(AttachParent))
		{
			PooledActor->AttachToActor(AttachParent, FAttachmentTransformRules::KeepWorldTransform);
		}
		
		if ( IYSSpawnInitializable* Initializable = Cast<IYSSpawnInitializable>(PooledActor) )
		{
			if ( Initializable->OnSpawnInitialize(OwnerActor, Instigator, HitContext) == false )
			{
				UYSObjectPoolingSubsystem::ReturnToPool(PooledActor);
				return nullptr;
			}

			// 활성화가 곧장 반환·파괴로 이어질 수 있어(bTraceOnce 등) SetPoolActive 전에 등록한다.
			if ( HitContext.IsValid() && PooledActor->Implements<UYSLinkedActor>() )
			{
				HitContext->RegisterLinkedActor(PooledActor);
			}

			if ( AYSAttackableBase* Attackable = Cast<AYSAttackableBase>(PooledActor) )
			{
				Attackable->SetHitPayload(HitPayload);
			}

			Initializable->SetPoolActive(true);
		}
		
		return PooledActor;
	}
}

FVector UYSBlueprintFunctionLibrary::ClipToNavigation(AActor* Querier, const FVector& From, const FVector& To)
{
	const UNavigationSystemV1* NavSystem = UNavigationSystemV1::GetCurrent(Querier);
	const FVector Extent(50.f, 50.f, GetDefault<UYSDeveloperSettings>()->NavProjectionMaxHeight);
	FNavLocation Start;

	// 내비가 없으면 레이캐스트는 늘 막혔다고 답한다. 그때는 제자리에 둔다.
	if ( IsValid(NavSystem) == false || NavSystem->ProjectPointToNavigation(From, Start, Extent) == false )
	{
		return From;
	}

	FVector Reached = To;

	if ( UNavigationSystemV1::NavigationRaycast(Querier, Start.Location, To, Reached) == false )
	{
		return To;
	}

	return FVector(Reached.X, Reached.Y, To.Z);
}

AActor* UYSBlueprintFunctionLibrary::SpawnByConfig(UObject* WorldContext, const FYSSpawnActorConfig& Config,
	const FYSTransformPolicyContext& PolicyContext, AActor* AttachParent, const TSharedPtr<FYSAbilityHitContext>& HitContext,
	const FYSHitPayload* HitPayload)
{
	if (IsValid(WorldContext) == false)
		return nullptr;

	UWorld* World = WorldContext->GetWorld();
	if (IsValid(World) == false || Config.ActorClass == nullptr )
		return nullptr;

	// 자리는 요청한 때 정한다. 예고 표시와 같은 자리에 나와야 한다.
	const FTransform SpawnTransform = CalculateSpawnTransform(WorldContext, Config, PolicyContext);

	const bool bDelayed = Config.SpawnDelay > 0.f;
	const bool bCancelOnEnd = bDelayed && Config.bCancelOnAbilityEnd && HitContext.IsValid();
	if ( bCancelOnEnd && HitContext->IsOwnerActive() == false )
		return nullptr;

	// 탄도 요청한 때 쓴다. 지연 뒤에 나와도 쏜 때의 탄이 실린다.
	FYSHitPayload Payload = HitPayload != nullptr ? *HitPayload : FYSHitPayload();

	if ( const FYSAmmoLoadBase* AmmoLoad = Config.AmmoLoad.GetPtr<FYSAmmoLoadBase>() )
	{
		AmmoLoad->Load(ResolveDamageInstigator(PolicyContext.OwnerActor), Payload);
	}

	if ( bDelayed == false )
	{
		return SpawnAtTransform(World, Config.ActorClass, Config.bAttachToActor, SpawnTransform, PolicyContext.OwnerActor, AttachParent, HitContext, Payload);
	}

	const AYSAttackableBase* AttackableCDO = Cast<AYSAttackableBase>(Config.ActorClass->GetDefaultObject());
	const TWeakObjectPtr<AYSTelegraphActor> WeakTelegraph = IsValid(AttackableCDO) ? AttackableCDO->SpawnTelegraph(World, SpawnTransform, Config.SpawnDelay) : nullptr;

	const TWeakObjectPtr<AActor> WeakOwner = PolicyContext.OwnerActor;
	const TWeakObjectPtr<AActor> WeakAttachParent = AttachParent;
	const TSubclassOf<AActor> ActorClass = Config.ActorClass;
	const bool bAttachToActor = Config.bAttachToActor;

	// 히트 기록은 강하게 쥔다. 어빌리티가 끝난 뒤에 나와도 배율을 이어받는다.
	FTimerHandle DelayHandle;
	World->GetTimerManager().SetTimer(DelayHandle, FTimerDelegate::CreateWeakLambda(World,
		[World, HitContext, WeakOwner, WeakAttachParent, ActorClass, bAttachToActor, SpawnTransform, WeakTelegraph, Payload]()
		{
			if ( AYSTelegraphActor* Telegraph = WeakTelegraph.Get() )
			{
				Telegraph->Destroy();
			}

			if ( WeakOwner.IsValid() == false )
				return;

			SpawnAtTransform(World, ActorClass, bAttachToActor, SpawnTransform, WeakOwner.Get(), WeakAttachParent.Get(), HitContext, Payload);
		}), Config.SpawnDelay, false);

	if ( bCancelOnEnd )
	{
		HitContext->OnOwnerEndedEvent.AddWeakLambda(World, [World, DelayHandle, WeakTelegraph]() mutable
		{
			World->GetTimerManager().ClearTimer(DelayHandle);

			if ( AYSTelegraphActor* Telegraph = WeakTelegraph.Get() )
			{
				Telegraph->Destroy();
			}
		});
	}

	return nullptr;
}

FTransform UYSBlueprintFunctionLibrary::CalculateSpawnTransform(UObject* WorldContext,
	const FYSSpawnActorConfig& Config, const FYSTransformPolicyContext& PolicyContext)
{
	const FTransform PolicyTransform = Config.TransformPolicy.GetFinalTransform(PolicyContext);

	FVector Position = PolicyTransform.GetLocation();
	const FRotator Rotation = PolicyTransform.Rotator();

	if (Config.bStickGround)
	{
		if (UNavigationSystemV1* NavSystem = UNavigationSystemV1::GetCurrent(WorldContext))
		{
			FNavLocation NavLocation;
			if (NavSystem->ProjectPointToNavigation(Position, NavLocation, FVector(0.f, 0.f, GetDefault<UYSDeveloperSettings>()->NavProjectionMaxHeight)))
			{
				Position = NavLocation.Location;
			}
		}
	}

	return FTransform(Rotation, Position);
}

void UYSBlueprintFunctionLibrary::ApplyHitEffects(AActor* Source, AActor* Instigator, AActor* Target, const FName& SkillID,
	const FHitResult& HitResult, EYSHitTrait HitTraits, float DealtDamage, const TArray<FInstancedStruct>* ExtraEffects)
{
	FYSDamageEffectContext Context;
	Context.Source = Source;
	Context.Instigator = Instigator;
	Context.Target = Target;
	Context.HitResult = HitResult;
	Context.DealtDamage = DealtDamage;

	const auto ApplyAll = [&Context, HitTraits](const TArray<FInstancedStruct>& Effects)
	{
		for ( const FInstancedStruct& Instanced : Effects )
		{
			const FYSDamageEffectBase* Effect = Instanced.GetPtr<FYSDamageEffectBase>();

			if ( Effect == nullptr || Effect->CanApply(Context) == false )
			{
				continue;
			}

			// 띄우기는 피격 리액션과 따로 걸린다. 리액션만 막으면 띄우기로 끊긴다.
			if ( EnumHasAnyFlags(HitTraits, EYSHitTrait::NoStagger) && Effect->LaunchesTarget() )
			{
				continue;
			}

			Effect->Apply(Context);
		}
	};

	if ( const FYSDamageInfo* DamageInfo = UYSDeveloperSettings::GetDamageInfo(SkillID) )
	{
		ApplyAll(DamageInfo->DamageEffects);
	}

	if ( ExtraEffects != nullptr )
	{
		ApplyAll(*ExtraEffects);
	}
}

AActor* UYSBlueprintFunctionLibrary::ResolveDamageInstigator(AActor* Actor)
{
	if ( const IYSDamageProxy* Proxy = Cast<IYSDamageProxy>(Actor) )
	{
		return Proxy->GetDamageInstigator();
	}

	return Actor;
}

bool UYSBlueprintFunctionLibrary::ApplyHitToTarget(AActor* Source, AActor* DamageInstigator, AActor* Target,
	const FName& DamageRow, float EffectScale, const FHitResult& HitResult, const FRotator& EffectRotation,
	TSet<TWeakObjectPtr<AActor>>* JustAvoidGranted, EYSHitTrait HitTraits, const TArray<FInstancedStruct>* ExtraEffects)
{
	if ( AdmitHit(DamageInstigator, Target, JustAvoidGranted, Source, HitTraits) == false )
		return false;

	const FName ResolvedRow = ResolveDamageRow(Target, DamageRow);

	const float DealtDamage = SendHitEventWithTraits(DamageInstigator, Target, ResolvedRow, EffectScale, HitTraits);
	SpawnEffects(DamageInstigator, ResolvedRow, HitResult.ImpactPoint, EffectRotation);
	ApplyHitEffects(Source, DamageInstigator, Target, ResolvedRow, HitResult, HitTraits, DealtDamage, ExtraEffects);

	return true;
}

bool UYSBlueprintFunctionLibrary::IsRangedHit(const FGameplayEffectContextHandle& Context)
{
	const AActor* Source = Context.GetEffectCauser();
	return IsValid(Source) && Source != Context.GetInstigator();
}

bool UYSBlueprintFunctionLibrary::MontageCarriesHit(const UAnimMontage* Montage)
{
	float FirstHitTime = 0.f;
	return FindFirstHitTime(Montage, FirstHitTime);
}

bool UYSBlueprintFunctionLibrary::FindFirstHitTime(const UAnimMontage* Montage, float& OutSeconds)
{
	if ( IsValid(Montage) == false )
	{
		return false;
	}

	OutSeconds = TNumericLimits<float>::Max();

	for ( const FAnimNotifyEvent& Event : Montage->Notifies )
	{
		if ( const UYSAnimNotifyState_SendGameplayTagEvent* State = Cast<UYSAnimNotifyState_SendGameplayTagEvent>(Event.NotifyStateClass) )
		{
			if ( State->TriggerGameplayData.CarriesHit() )
			{
				OutSeconds = FMath::Min(OutSeconds, Event.GetTriggerTime());
			}

			if ( State->EndTriggerGameplayData.CarriesHit() )
			{
				OutSeconds = FMath::Min(OutSeconds, Event.GetEndTriggerTime());
			}

			continue;
		}

		const UYSAnimNotify_SendGameplayEvent* Notify = Cast<UYSAnimNotify_SendGameplayEvent>(Event.Notify);

		if ( IsValid(Notify) && Notify->TriggerGameplayData.CarriesHit() )
		{
			OutSeconds = FMath::Min(OutSeconds, Event.GetTriggerTime());
		}
	}

	return OutSeconds < TNumericLimits<float>::Max();
}

AActor* UYSBlueprintFunctionLibrary::FindCurrentTarget(AActor* Avatar)
{
	if ( IsValid(Avatar) == false )
	{
		return nullptr;
	}

	// 분신은 컨트롤러가 없고, 주인도 벤치로 교대되면 컨트롤러를 잃는다.
	const bool bProxy = ResolveDamageInstigator(Avatar) != Avatar;
	const UYSCombatTargetComponent* CombatTarget = bProxy ? UYSCombatTargetComponent::GetLocalPlayer(Avatar) : UYSCombatTargetComponent::Get(Avatar);

	if ( IsValid(CombatTarget) )
	{
		return CombatTarget->GetCurrentTarget();
	}

	// 몬스터의 현재 타겟은 퍼셉션이 들고 있다.
	return UYSAIPerceptionComponent::GetBestTarget(Avatar);
}

AActor* UYSBlueprintFunctionLibrary::FindAttackFacingTarget(const UYSGameplayAbility* Ability)
{
	AActor* Avatar = IsValid(Ability) ? Ability->GetAvatarActorFromActorInfo() : nullptr;

	if ( IsValid(Avatar) == false )
	{
		return nullptr;
	}

	const TSharedPtr<FYSPlaybackContext>& Context = Ability->GetAbilityPlaybackContext();

	if ( Context.IsValid() && IsValid(Context->FacingTarget) )
	{
		return Context->FacingTarget;
	}

	return FindCurrentTarget(Avatar);
}

bool UYSBlueprintFunctionLibrary::GetAttackFacingRotation(const UYSGameplayAbility* Ability, FRotator& OutRotation)
{
	if ( IsValid(Ability) == false || MontageCarriesHit(Ability->GetCurrentMontage()) == false )
	{
		return false;
	}

	const AActor* Avatar = Ability->GetAvatarActorFromActorInfo();
	const AActor* Target = FindAttackFacingTarget(Ability);

	if ( IsValid(Avatar) == false || IsValid(Target) == false )
	{
		return false;
	}

	const FVector ToTarget = ( Target->GetActorLocation() - Avatar->GetActorLocation() ).GetSafeNormal2D();

	if ( ToTarget.IsNearlyZero() )
	{
		return false;
	}

	OutRotation = ToTarget.Rotation();
	return true;
}
