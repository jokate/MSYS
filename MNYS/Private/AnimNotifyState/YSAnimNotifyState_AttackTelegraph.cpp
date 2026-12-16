// Fill out your copyright notice in the Description page of Project Settings.


#include "AnimNotifyState/YSAnimNotifyState_AttackTelegraph.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Ability/YSGameplayAbility.h"
#include "Ability/AbilityComponent/YSAbilityPlayback.h"
#include "Character/YSCharacterBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "Subsystem/YSCombatEventSubsystem.h"
#include "YSDeveloperSettings.h"

DEFINE_LOG_CATEGORY_STATIC(LogYSTelegraph, Log, All);

namespace
{
	// 몽타주를 튼 어빌리티의 지금 노드를 본다. 판정도 같은 노드에서 시작해야 색과 판정이 맞는다.
	bool IsUnjustableTelegraph(AActor* Owner)
	{
		const UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Owner);

		if ( IsValid(ASC) == false )
		{
			return false;
		}

		UYSGameplayAbility* Ability = Cast<UYSGameplayAbility>(ASC->GetAnimatingAbility());

		if ( IsValid(Ability) == false )
		{
			return false;
		}

		const UYSAbilityPlaybackBase* Node = Ability->GetPlaybackMachine().GetCurrent();
		return Node != nullptr && EnumHasAnyFlags(Node->GetHitTraits(), EYSHitTrait::Unjustable);
	}
}

void UYSAnimNotifyState_AttackTelegraph::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
                                                     float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();

	if ( IsValid(MeshComp) == false || Settings == nullptr )
	{
		return;
	}

	const AYSCharacterBase* Character = Cast<AYSCharacterBase>(MeshComp->GetOwner());
	const UWorld* World = MeshComp->GetWorld();

	if ( IsValid(Character) == false || IsValid(World) == false )
	{
		return;
	}

	const float MinDuration = Settings->AttackTelegraphMinDuration;
	if ( MinDuration > 0.f && TotalDuration + KINDA_SMALL_NUMBER < MinDuration )
	{
		UE_LOG(LogYSTelegraph, Warning, TEXT("[예고] 짧음 몽타주=%s 길이=%.3f 최소=%.3f"), *GetNameSafe(Animation), TotalDuration, MinDuration);
	}

	const bool bUnjustable = IsUnjustableTelegraph(MeshComp->GetOwner());

	FYSActiveTelegraph& Active = ActiveTelegraphs.FindOrAdd(MeshComp);
	Active.Count++;
	Active.BeginTime = World->GetTimeSeconds();

	UE_LOG(LogYSTelegraph, Log, TEXT("[예고] 시작 t=%.3f 대상=%s 몽타주=%s 길이=%.3f 적색=%d"), Active.BeginTime, *GetNameSafe(Character), *GetNameSafe(Animation), TotalDuration, bUnjustable ? 1 : 0);

	if ( Active.Count > 1 )
	{
		return;
	}

	if ( UYSCombatEventSubsystem* CombatEvents = UYSCombatEventSubsystem::Get(MeshComp) )
	{
		CombatEvents->OnAttackTelegraphBegan.Broadcast(MeshComp->GetOwner(), bUnjustable);
	}

	USoundBase* UnjustableSound = bUnjustable ? Settings->AttackTelegraphUnjustableSound.LoadSynchronous() : nullptr;
	if ( IsValid(UnjustableSound) )
	{
		UGameplayStatics::PlaySoundAtLocation(MeshComp, UnjustableSound, Character->GetActorLocation());
	}

	USkeletalMeshComponent* WeaponMesh = Character->WeaponMeshComponent;
	UMaterialInterface* UnjustableMaterial = bUnjustable ? Settings->AttackTelegraphUnjustableGlowMaterial.LoadSynchronous() : nullptr;
	UMaterialInterface* GlowMaterial = IsValid(UnjustableMaterial) ? UnjustableMaterial : Settings->AttackTelegraphGlowMaterial.LoadSynchronous();

	if ( IsValid(WeaponMesh) == false || IsValid(GlowMaterial) == false )
	{
		return;
	}

	Active.SavedOverlay = WeaponMesh->GetOverlayMaterial();
	Active.bGlowing = true;
	WeaponMesh->SetOverlayMaterial(GlowMaterial);
}

void UYSAnimNotifyState_AttackTelegraph::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
                                                   const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);

	if ( IsValid(MeshComp) == false )
	{
		return;
	}

	FYSActiveTelegraph* Active = ActiveTelegraphs.Find(MeshComp);

	if ( Active == nullptr )
	{
		return;
	}

	Active->Count--;
	if ( Active->Count > 0 )
	{
		return;
	}

	const FYSActiveTelegraph Ended = *Active;
	ActiveTelegraphs.Remove(MeshComp);

	if ( UYSCombatEventSubsystem* CombatEvents = UYSCombatEventSubsystem::Get(MeshComp) )
	{
		CombatEvents->OnAttackTelegraphEnded.Broadcast(MeshComp->GetOwner());
	}

	const AYSCharacterBase* Character = Cast<AYSCharacterBase>(MeshComp->GetOwner());
	const UWorld* World = MeshComp->GetWorld();

	if ( IsValid(Character) == false || IsValid(World) == false )
	{
		return;
	}

	const float Now = World->GetTimeSeconds();
	UE_LOG(LogYSTelegraph, Log, TEXT("[예고] 끝 t=%.3f 대상=%s 몽타주=%s 지속=%.3f"), Now, *GetNameSafe(Character), *GetNameSafe(Animation), Now - Ended.BeginTime);

	if ( Ended.bGlowing == false || IsValid(Character->WeaponMeshComponent) == false )
	{
		return;
	}

	Character->WeaponMeshComponent->SetOverlayMaterial(Ended.SavedOverlay.Get());
}
