// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/EQS/Test/YSEnvQueryTest_HasGameplayEffect.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "EnvironmentQuery/Items/EnvQueryItemType_ActorBase.h"
#include "GameplayEffect.h"

#define LOCTEXT_NAMESPACE "YSEnvQueryTest_HasGameplayEffect"

UYSEnvQueryTest_HasGameplayEffect::UYSEnvQueryTest_HasGameplayEffect()
{
	Cost = EEnvTestCost::Low;
	ValidItemType = UEnvQueryItemType_ActorBase::StaticClass();
	SetWorkOnFloatValues(false);
}

void UYSEnvQueryTest_HasGameplayEffect::RunTest(FEnvQueryInstance& QueryInstance) const
{
	UObject* QueryOwner = QueryInstance.Owner.Get();

	if ( QueryOwner == nullptr || GameplayEffect == nullptr )
	{
		return;
	}

	BoolValue.BindData(QueryOwner, QueryInstance.QueryID);
	const bool bWantsEffect = BoolValue.GetValue();

	FGameplayEffectQuery Query;
	Query.EffectDefinition = GameplayEffect;

	for ( FEnvQueryInstance::ItemIterator It(this, QueryInstance); It; ++It )
	{
		AActor* ItemActor = GetItemActor(QueryInstance, It.GetIndex());
		const UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(ItemActor);
		const bool bHasEffect = IsValid(ASC) && ASC->GetActiveEffects(Query).Num() > 0;

		It.SetScore(TestPurpose, FilterType, bHasEffect, bWantsEffect);
	}
}

FText UYSEnvQueryTest_HasGameplayEffect::GetDescriptionTitle() const
{
	return FText::Format(LOCTEXT("HasEffectTitle", "{0}: {1}"), Super::GetDescriptionTitle(),
		FText::FromString(GetNameSafe(GameplayEffect.Get())));
}

#undef LOCTEXT_NAMESPACE
