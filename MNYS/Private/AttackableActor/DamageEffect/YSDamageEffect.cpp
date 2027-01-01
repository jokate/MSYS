// Fill out your copyright notice in the Description page of Project Settings.


#include "AttackableActor/DamageEffect/YSDamageEffect.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "GenericTeamAgentInterface.h"
#include "NiagaraFunctionLibrary.h"
#include "YSBattleActor.h"
#include "AttackableActor/YSBlockingActor.h"
#include "AttackableActor/YSHitPayload.h"
#include "Character/AttributeSet/YSCharacterAttributeSetBase.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Library/YSBlueprintFunctionLibrary.h"

namespace
{
	/** 맞은 대상 둘레의 살아 있는 적. 가까운 순서이고 맞은 대상은 뺀다. */
	TArray<AActor*> FindEnemiesAround(const FYSDamageEffectContext& Context, float Radius)
	{
		TArray<AActor*> Enemies;
		UWorld* World = IsValid(Context.Target) ? Context.Target->GetWorld() : nullptr;

		if ( IsValid(World) == false || IsValid(Context.Instigator) == false )
		{
			return Enemies;
		}

		const FVector Center = Context.Target->GetActorLocation();
		TArray<FOverlapResult> Overlaps;
		World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Radius));

		for ( const FOverlapResult& Overlap : Overlaps )
		{
			AActor* Enemy = Overlap.GetActor();
			const IYSBattleActor* BattleActor = Cast<IYSBattleActor>(Enemy);

			if ( BattleActor == nullptr || BattleActor->IsDead() || Enemy == Context.Target )
			{
				continue;
			}

			if ( FGenericTeamId::GetAttitude(Context.Instigator, Enemy) == ETeamAttitude::Hostile )
			{
				Enemies.AddUnique(Enemy);
			}
		}

		Enemies.Sort([&Center](const AActor& A, const AActor& B)
		{
			return FVector::DistSquared(A.GetActorLocation(), Center) < FVector::DistSquared(B.GetActorLocation(), Center);
		});

		return Enemies;
	}
}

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

void FYSDamageEffect_Radial::Apply(const FYSDamageEffectContext& Context) const
{
	if ( IsValid(Context.Target) == false )
	{
		return;
	}

	const FVector Center = Context.Target->GetActorLocation();

	if ( IsValid(Effect) )
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(Context.Target, Effect, Center, FRotator::ZeroRotator, FVector(Radius / EffectRadius));
	}

	if ( bIncludeTarget )
	{
		UYSBlueprintFunctionLibrary::ApplyHitToTarget(Context.Source, Context.Instigator, Context.Target, DamageRow, 1.f, Context.HitResult,
			( -Context.HitResult.ImpactNormal ).ToOrientationRotator());
	}

	if ( Radius <= 0.f )
	{
		return;
	}

	for ( AActor* Enemy : FindEnemiesAround(Context, Radius) )
	{
		if ( AYSBlockingActor::FindBlocker(Enemy, Center) != nullptr )
		{
			continue;
		}

		const FVector Direction = ( Enemy->GetActorLocation() - Center ).GetSafeNormal();

		FHitResult Hit;
		Hit.ImpactPoint = Enemy->GetActorLocation();
		Hit.ImpactNormal = -Direction;

		UYSBlueprintFunctionLibrary::ApplyHitToTarget(Context.Source, Context.Instigator, Enemy, DamageRow, 1.f, Hit, Direction.ToOrientationRotator());
	}
}

FYSDamageEffect_Split::FYSDamageEffect_Split()
{
	Config.TransformPolicy.LocationPolicy = FInstancedStruct::Make<FYSLocationPolicy_HitResult>();
	Config.TransformPolicy.RotationPolicy = FInstancedStruct::Make<FYSRotationPolicy_PlaybackTarget>();
}

void FYSDamageEffect_Split::Apply(const FYSDamageEffectContext& Context) const
{
	const TArray<AActor*> Enemies = FindEnemiesAround(Context, SearchRadius);

	if ( Enemies.IsEmpty() || IsValid(Context.Source) == false )
	{
		return;
	}

	FYSSpawnActorConfig SplitConfig = Config;
	SplitConfig.AmmoLoad.Reset();

	for ( int32 Index = 0; Index < Count; ++Index )
	{
		// 적이 장수보다 적으면 가까운 적부터 다시 돈다.
		AActor* Enemy = Enemies[Index % Enemies.Num()];

		FYSHitPayload Payload;
		Payload.Target = Enemy;
		Payload.IgnoredActors.Add(Context.Target);

		const FYSTransformPolicyContext PolicyContext(Context.Source, Enemy, &Context.HitResult);
		UYSBlueprintFunctionLibrary::SpawnByConfig(Context.Source, SplitConfig, PolicyContext, nullptr, nullptr, &Payload);
	}
}

void FYSDamageEffect_HealFromDamage::Apply(const FYSDamageEffectContext& Context) const
{
	UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Context.Instigator);
	const UYSCharacterAttributeSetBase* Attributes = IsValid(ASC) ? ASC->GetSet<UYSCharacterAttributeSetBase>() : nullptr;

	// 날아가는 동안 쓰러졌으면 되살리지 않는다.
	if ( Attributes == nullptr || Attributes->GetHp() <= 0.f || Context.DealtDamage <= 0.f )
	{
		return;
	}

	// 최대 체력은 어트리뷰트 세트가 막는다.
	ASC->ApplyModToAttribute(UYSCharacterAttributeSetBase::GetHpAttribute(), EGameplayModOp::Additive, Context.DealtDamage * Ratio);
}
