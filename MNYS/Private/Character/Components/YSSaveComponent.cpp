// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/Components/YSSaveComponent.h"

#include "YSAbilitySystemComponent.h"
#include "Ability/YSGameplayAbility.h"
#include "AttackableActor/YSSaveEcho.h"
#include "Character/Components/YSCombatTargetComponent.h"
#include "General/YSGameplayTag.h"
#include "Library/YSBlueprintFunctionLibrary.h"
#include "TimerManager.h"


bool FYSSavedTechnique::IsValid() const
{
	return AbilityClass != nullptr && PlaybackIndex != INDEX_NONE;
}

void FYSSavedTechnique::Reset()
{
	AbilityClass = nullptr;
	PlaybackIndex = INDEX_NONE;
}

UYSSaveComponent* UYSSaveComponent::Get(AActor* Owner)
{
	return IsValid(Owner) ? Owner->FindComponentByClass<UYSSaveComponent>() : nullptr;
}

UYSSaveComponent::UYSSaveComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UYSSaveComponent::BeginPlay()
{
	Super::BeginPlay();

	if ( UYSAbilitySystemComponent* ASC = GetOwnerASC() )
	{
		ASC->OnGameplayTagStateChanged.AddUniqueDynamic(this, &UYSSaveComponent::HandleTagStateChanged);
		ASC->OnAbilityHit.AddUObject(this, &UYSSaveComponent::HandleAbilityHit);
	}
}

void UYSSaveComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if ( UYSAbilitySystemComponent* ASC = GetOwnerASC() )
	{
		ASC->OnGameplayTagStateChanged.RemoveDynamic(this, &UYSSaveComponent::HandleTagStateChanged);
		ASC->OnAbilityHit.RemoveAll(this);
	}

	EchoQueue.Reset();

	Super::EndPlay(EndPlayReason);
}

void UYSSaveComponent::MarkSavable(const FYSSavedTechnique& Technique)
{
	if ( Technique.IsValid() )
	{
		PendingTechnique = Technique;
	}
}

void UYSSaveComponent::HandleAbilityHit(UYSGameplayAbility* Ability, const TArray<FHitResult>& HitResults)
{
	if ( IsValid(Ability) == false || PendingTechnique.IsValid() == false )
	{
		return;
	}

	if ( Ability->GetClass() != PendingTechnique.AbilityClass || Ability->GetCurrentPlaybackIndex() != PendingTechnique.PlaybackIndex )
	{
		return;
	}

	LastHitTechnique = PendingTechnique;
	PendingTechnique.Reset();
}

const FYSSavedTechnique& UYSSaveComponent::GetTechnique() const
{
	return LastHitTechnique.IsValid() ? LastHitTechnique : DefaultTechnique;
}

AYSSaveEcho* UYSSaveComponent::SpawnEcho(const FYSSavedTechnique& Technique, AActor* Target, const FYSSpawnActorConfig& Config)
{
	AActor* Owner = GetOwner();

	if ( IsValid(Owner) == false || Technique.IsValid() == false )
	{
		return nullptr;
	}

	// 분신은 스폰 안에서 요청을 가져간다. 지연 스폰이면 그때 요청이 비어 있어 지연을 쓰지 않는다.
	FYSSpawnActorConfig InstantConfig = Config;
	InstantConfig.SpawnDelay = 0.f;

	SpawningRequest = FYSEchoRequest(Technique, Target);
	AActor* Echo = UYSBlueprintFunctionLibrary::SpawnByConfig(this, InstantConfig, FYSTransformPolicyContext(Owner, Target), nullptr, nullptr);
	SpawningRequest.Reset();

	return Cast<AYSSaveEcho>(Echo);
}

bool UYSSaveComponent::TakeEchoRequest(FYSEchoRequest& OutRequest)
{
	if ( SpawningRequest.IsSet() == false )
	{
		return false;
	}

	OutRequest = SpawningRequest.GetValue();
	SpawningRequest.Reset();
	return true;
}

void UYSSaveComponent::ReleaseToNearby(const FYSSavedTechnique& Technique)
{
	const UYSCombatTargetComponent* CombatTarget = UYSCombatTargetComponent::Get(GetOwner());

	if ( IsValid(CombatTarget) == false || Technique.IsValid() == false )
	{
		return;
	}

	for ( AActor* Enemy : CombatTarget->GetNearbyEnemies() )
	{
		// 이미 기다리는 적은 기술만 새것으로 바꾼다. 줄이 적 수보다 길어지지 않는다.
		FYSEchoRequest* Queued = EchoQueue.FindByPredicate([Enemy](const FYSEchoRequest& Request)
		{
			return Request.Target == Enemy;
		});

		if ( Queued != nullptr )
		{
			Queued->Technique = Technique;
			continue;
		}

		EchoQueue.Emplace(Technique, Enemy);
	}

	PumpEchoQueue();
}

void UYSSaveComponent::PumpEchoQueue()
{
	const UYSCombatTargetComponent* CombatTarget = UYSCombatTargetComponent::Get(GetOwner());

	if ( IsValid(CombatTarget) == false || EchoQueue.IsEmpty() )
	{
		return;
	}

	// 풀로 돌아가지 않고 파괴된 분신은 알림이 오지 않는다.
	ActiveOverdriveEchoes.RemoveAll([](const TWeakObjectPtr<AYSSaveEcho>& Echo) { return Echo.IsValid() == false; });

	const TArray<AActor*> Nearby = CombatTarget->GetNearbyEnemies();

	while ( EchoQueue.Num() > 0 && ActiveOverdriveEchoes.Num() < MaxOverdriveEchoes )
	{
		const FYSEchoRequest Request = EchoQueue[0];
		EchoQueue.RemoveAt(0);

		// 기다리는 동안 죽거나 멀어진 적은 건너뛴다.
		if ( Nearby.Contains(Request.Target.Get()) == false )
		{
			continue;
		}

		if ( AYSSaveEcho* Echo = SpawnEcho(Request.Technique, Request.Target.Get(), OverdriveSpawnConfig) )
		{
			ActiveOverdriveEchoes.Add(Echo);
		}
	}
}

void UYSSaveComponent::NotifyEchoReturned(AYSSaveEcho* Echo)
{
	UWorld* World = GetWorld();

	if ( ActiveOverdriveEchoes.RemoveSingle(Echo) == 0 || IsValid(World) == false )
	{
		return;
	}

	// 분신이 풀로 들어가는 도중이다. 다음 틱에 꺼내야 되돌리는 중인 분신을 다시 집지 않는다.
	World->GetTimerManager().SetTimerForNextTick(this, &ThisClass::PumpEchoQueue);
}

void UYSSaveComponent::HandleTagStateChanged(const FGameplayTag& Tag, bool bTagExists)
{
	if ( Tag == YSTags::State_Save_TripleEcho && bTagExists == false )
	{
		EchoQueue.Reset();
	}
}

UYSAbilitySystemComponent* UYSSaveComponent::GetOwnerASC() const
{
	return UYSAbilitySystemComponent::Get(GetOwner());
}
