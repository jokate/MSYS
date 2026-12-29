// Fill out your copyright notice in the Description page of Project Settings.


#include "Ability/AbilityComponent/YSPlaybackAction.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"
#include "GameFramework/Character.h"
#include "YSAbilitySystemComponent.h"
#include "Ability/YSGameplayAbility.h"
#include "Ability/Payload/YSAbilityTriggerPayload.h"
#include "Character/Components/YSCombatTargetComponent.h"
#include "Library/YSBlueprintFunctionLibrary.h"

void UYSPlaybackAction_SendGameplayEvent::Execute(const TSharedPtr<FYSPlaybackContext>& Context) const
{
	if ( Context.IsValid() == false || IsValid(Context->OwnerAbility) == false || EventData.IsValid() == false )
	{
		return;
	}

	UAbilitySystemComponent* ASC = Context->OwnerAbility->GetAbilitySystemComponentFromActorInfo();

	if ( IsValid(ASC) == false )
	{
		return;
	}

	FGameplayEventData Payload = EventData.MakeEventData(Context->Instigator, Context->Target);

	// 같은 ASC 에 켜진 다른 어빌리티가 같은 태그를 들으면 그쪽도 실행한다(끊지 않는 배치 중 평타가 분신을 또 낸다). 보낸 어빌리티를 싣는다.
	Payload.ContextHandle = ASC->MakeEffectContext();
	Payload.ContextHandle.SetAbility(Context->OwnerAbility);

	ASC->HandleGameplayEvent(EventData.TargetToTrigger, &Payload);
}

void UYSPlaybackAction_FirstHitTarget::Execute(const TSharedPtr<FYSPlaybackContext>& Context) const
{
	if ( Context.IsValid() == false || IsValid(Context->OwnerAbility) == false )
	{
		return;
	}

	const TSharedPtr<FYSAbilityHitContext>& HitContext = Context->OwnerAbility->GetHitContext();

	if ( HitContext.IsValid() == false )
	{
		return;
	}

	const TArray<AActor*> HitActors = HitContext->GetAllHitActors();

	if ( HitActors.Num() == 0 )
	{
		return;
	}

	Context->Target = HitActors[0];
}

void UYSPlaybackAction_JustAvoidTarget::Execute(const TSharedPtr<FYSPlaybackContext>& Context) const
{
	if ( Context.IsValid() == false )
	{
		return;
	}

	UYSAbilitySystemComponent* ASC = UYSAbilitySystemComponent::Get(Context->Instigator);

	if ( IsValid(ASC) == false )
	{
		return;
	}

	AActor* Attacker = ASC->GetLastJustAvoidInstigator();

	if ( IsValid(Attacker) == false )
	{
		return;
	}

	const UYSCombatTargetComponent* CombatTarget = UYSCombatTargetComponent::Get(Context->Instigator);
	Context->Target = IsValid(CombatTarget) ? CombatTarget->ResolveCounterTarget(Attacker, ASC->WasLastJustAvoidRanged()) : Attacker;
	Context->FacingTarget = Context->Target;
}

void UYSPlaybackAction_CombatTarget::Execute(const TSharedPtr<FYSPlaybackContext>& Context) const
{
	if ( Context.IsValid() == false )
	{
		return;
	}

	UYSCombatTargetComponent* CombatTarget = UYSCombatTargetComponent::Get(Context->Instigator);

	// 분신은 전투 타겟 컴포넌트가 없다. 낸 스킬이 넘겨 준 타겟을 지운다면 분신이 엉뚱한 쪽을 본다.
	if ( IsValid(CombatTarget) == false )
	{
		return;
	}

	Context->Target = CombatTarget->RefreshTarget();
}

void UYSPlaybackAction_ReleaseBuff::Execute(const TSharedPtr<FYSPlaybackContext>& Context) const
{
	if ( Context.IsValid() == false )
	{
		return;
	}

	if ( UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Context->Instigator) )
	{
		ASC->RemoveActiveEffectsWithTags(BuffTags);
	}
}

void UYSPlaybackAction_ApplyEffect::Execute(const TSharedPtr<FYSPlaybackContext>& Context) const
{
	if ( Context.IsValid() == false || Effect == nullptr )
	{
		return;
	}

	UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Context->Instigator);

	if ( IsValid(ASC) == false )
	{
		return;
	}

	ASC->ApplyGameplayEffectToSelf(Effect->GetDefaultObject<UGameplayEffect>(), 1.f, ASC->MakeEffectContext());
}

void UYSPlaybackAction_Launch::Execute(const TSharedPtr<FYSPlaybackContext>& Context) const
{
	ACharacter* Character = Context.IsValid() ? Cast<ACharacter>(Context->Instigator) : nullptr;

	if ( IsValid(Character) == false )
	{
		return;
	}

	Character->LaunchCharacter(FVector(0.f, 0.f, LiftSpeed), false, true);
}

void UYSPlaybackAction_SetAnchor::Execute(const TSharedPtr<FYSPlaybackContext>& Context) const
{
	AActor* Owner = Context.IsValid() ? Context->Instigator.Get() : nullptr;

	if ( IsValid(Owner) == false )
	{
		return;
	}

	FVector Direction = Owner->GetActorForwardVector().GetSafeNormal2D();
	float Distance = NoTargetDistance;

	if ( IsValid(Context->Target) )
	{
		const FVector ToTarget = Context->Target->GetActorLocation() - Owner->GetActorLocation();
		const FVector Flat = ToTarget.GetSafeNormal2D();

		Direction = Flat.IsNearlyZero() ? Direction : Flat;
		Distance = FMath::Min(ToTarget.Size2D(), MaxDistance);
	}

	// 벽 너머나 낭떠러지 밖에 장판을 깔지 않는다.
	const FVector From = Owner->GetActorLocation();
	const FVector Center = UYSBlueprintFunctionLibrary::ClipToNavigation(Owner, From, From + Direction * Distance);

	Context->Anchor = FTransform(Direction.Rotation(), Center);
}

void UYSPlaybackAction_CameraMode::Execute(const TSharedPtr<FYSPlaybackContext>& Context) const
{
	if ( Context.IsValid() == false || IsValid(Context->OwnerAbility) == false )
	{
		return;
	}

	UYSGameplayAbility* Ability = Context->OwnerAbility;
	UYSCameraManageComponent* Camera = UYSCameraManageComponent::Get(Context->Instigator);

	if ( IsValid(Camera) == false )
	{
		return;
	}

	FYSCameraEffectParams ModeParams = Params;
	ModeParams.HoldLocation = Context->Anchor.IsSet() ? Context->Anchor->GetLocation() : Context->Instigator->GetActorLocation();
	Camera->PushCameraMode(Ability, ModeParams, Priority);

	// 어빌리티 객체는 끝나도 남는다. 요청자가 사라지기를 기다리면 카메라가 풀리지 않는다.
	Ability->AddEndCleanup([WeakCamera = TWeakObjectPtr<UYSCameraManageComponent>(Camera), WeakAbility = TWeakObjectPtr<UYSGameplayAbility>(Ability)]()
	{
		if ( WeakCamera.IsValid() && WeakAbility.IsValid() )
		{
			WeakCamera->PopCameraMode(WeakAbility.Get());
		}
	});
}
