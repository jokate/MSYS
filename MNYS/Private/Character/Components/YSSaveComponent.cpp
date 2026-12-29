// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/Components/YSSaveComponent.h"

#include "YSAbilitySystemComponent.h"
#include "Ability/YSGameplayAbility.h"
#include "AttackableActor/YSSaveEcho.h"
#include "Character/Components/YSCombatTargetComponent.h"
#include "Library/YSBlueprintFunctionLibrary.h"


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
		ASC->OnAbilityHit.AddUObject(this, &UYSSaveComponent::HandleAbilityHit);
	}
}

void UYSSaveComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if ( UYSAbilitySystemComponent* ASC = GetOwnerASC() )
	{
		ASC->OnAbilityHit.RemoveAll(this);
	}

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

void UYSSaveComponent::ExecuteTripleEcho(const FYSSavedTechnique& Technique)
{
	const UYSCombatTargetComponent* CombatTarget = UYSCombatTargetComponent::Get(GetOwner());
	SpawnEcho(Technique, IsValid(CombatTarget) ? CombatTarget->GetCurrentTarget() : nullptr, TripleEchoSpawnConfig);
}

UYSAbilitySystemComponent* UYSSaveComponent::GetOwnerASC() const
{
	return UYSAbilitySystemComponent::Get(GetOwner());
}
