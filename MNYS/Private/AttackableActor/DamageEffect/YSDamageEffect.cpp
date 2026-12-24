// Fill out your copyright notice in the Description page of Project Settings.


#include "AttackableActor/DamageEffect/YSDamageEffect.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "Library/YSBlueprintFunctionLibrary.h"

bool FYSDamageEffectBase::CanApply(const FYSDamageEffectContext& Context) const
{
	if ( RequiredTargetTags.IsEmpty() )
	{
		return true;
	}

	const UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Context.Target);
	return IsValid(TargetASC) && TargetASC->HasAllMatchingGameplayTags(RequiredTargetTags);
}

void FYSDamageEffect_GameplayCue::Apply(const FYSDamageEffectContext& Context) const
{
	UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Context.Target);

	if ( CueTag.IsValid() == false || IsValid(TargetASC) == false )
	{
		return;
	}

	FGameplayCueParameters Parameters;
	Parameters.Instigator = Context.Instigator;
	Parameters.EffectCauser = IsValid(Context.Source) ? Context.Source.Get() : Context.Instigator.Get();
	Parameters.Location = Context.HitResult.ImpactPoint;
	Parameters.Normal = Context.HitResult.ImpactNormal;

	TargetASC->ExecuteGameplayCue(CueTag, Parameters);
}

void FYSDamageEffect_Knockback::Apply(const FYSDamageEffectContext& Context) const
{
	ACharacter* TargetCharacter = Cast<ACharacter>(Context.Target);

	if ( IsValid(TargetCharacter) == false )
	{
		return;
	}
	
	const AActor* Origin = IsValid(Context.Source) ? Context.Source.Get() : Context.Instigator.Get();

	if ( IsValid(Origin) == false )
	{
		return;
	}
	
	FVector Direction = ( bUseImpactNormal )
		? -Context.HitResult.ImpactNormal
		: TargetCharacter->GetActorLocation() - Origin->GetActorLocation();

	Direction.Z = 0.f;

	// 정확히 겹쳐 서 있거나 노멀이 수직인 경우.
	if ( Direction.IsNearlyZero() )
	{
		Direction = Origin->GetActorForwardVector();
		Direction.Z = 0.f;
	}

	const float AppliedLift = UYSBlueprintFunctionLibrary::CanBeLaunched(TargetCharacter) ? Lift : 0.f;
	TargetCharacter->LaunchCharacter(Direction.GetSafeNormal() * Strength + FVector::UpVector * AppliedLift, true, true);
}

void FYSDamageEffect_Pull::Apply(const FYSDamageEffectContext& Context) const
{
	ACharacter* TargetCharacter = Cast<ACharacter>(Context.Target);
	const AActor* Puller = Context.Instigator.Get();

	if ( bToSource )
	{
		Puller = Context.Source.Get();
	}

	if ( IsValid(TargetCharacter) == false || IsValid(Puller) == false )
	{
		return;
	}

	UCharacterMovementComponent* Movement = TargetCharacter->GetCharacterMovement();

	if ( IsValid(Movement) == false )
	{
		return;
	}

	const FVector TargetLocation = TargetCharacter->GetActorLocation();
	FVector ToTarget = TargetLocation - Puller->GetActorLocation();
	ToTarget.Z = 0.f;

	if ( ToTarget.Size() <= StopDistance )
	{
		return;
	}

	const FVector Destination = Puller->GetActorLocation() + ToTarget.GetSafeNormal() * StopDistance;

	TSharedPtr<FRootMotionSource_MoveToForce> MoveTo = MakeShared<FRootMotionSource_MoveToForce>();
	MoveTo->InstanceName = TEXT("YSDamageEffect_Pull");
	MoveTo->AccumulateMode = ERootMotionAccumulateMode::Override;
	MoveTo->Priority = 500;
	MoveTo->Duration = Duration;
	MoveTo->StartLocation = TargetLocation;
	MoveTo->TargetLocation = FVector(Destination.X, Destination.Y, TargetLocation.Z);
	MoveTo->bRestrictSpeedToExpected = true;
	MoveTo->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::SetVelocity;
	MoveTo->FinishVelocityParams.SetVelocity = FVector::ZeroVector;

	Movement->ApplyRootMotionSource(MoveTo);
}

void FYSDamageEffect_ApplyGameplayEffect::Apply(const FYSDamageEffectContext& Context) const
{
	if ( GameplayEffectToTarget == nullptr && GameplayEffectToInstigator == nullptr )
	{
		return;
	}
	
	AActor* Instigator = Context.Instigator;
	if (IsValid(Instigator) == false)
	{
		return;
	}
	
	UAbilitySystemComponent* OwnerASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Instigator);
	
	if ( IsValid(OwnerASC) == false )
	{
		return;
	}
	
	FGameplayEffectContextHandle EffectContextHandle = OwnerASC->MakeEffectContext();
	EffectContextHandle.AddInstigator(Instigator, Instigator);

	if (IsValid(Context.Target) && IsValid(GameplayEffectToTarget))
	{
		UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Context.Target);
		if (IsValid(TargetASC))
		{
			FGameplayEffectSpecHandle SpecHandle = OwnerASC->MakeOutgoingSpec(GameplayEffectToTarget, Level, EffectContextHandle);
			if (SpecHandle.IsValid())
			{
				OwnerASC->ApplyGameplayEffectSpecToTarget(*SpecHandle.Data.Get(), TargetASC);
			}
		}
	}

	if ( IsValid(GameplayEffectToInstigator) == false )
	{
		return;
	}

	FGameplayEffectSpecHandle SelfSpecHandle = OwnerASC->MakeOutgoingSpec(GameplayEffectToInstigator, Level, EffectContextHandle);
	if (SelfSpecHandle.IsValid())
	{
		OwnerASC->ApplyGameplayEffectSpecToSelf(*SelfSpecHandle.Data.Get());
	}
}

void FYSDamageEffect_SpawnActor::Apply(const FYSDamageEffectContext& Context) const
{
	if (IsValid(Context.Source) == false)
	{
		return;
	}

	FYSTransformPolicyContext PolicyContext(Context.Source, Context.Target, &Context.HitResult);
	UYSBlueprintFunctionLibrary::SpawnByConfig(Context.Source, Config, PolicyContext, bAttachToTarget ? Context.Target : nullptr, nullptr);
}
