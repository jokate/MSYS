// Fill out your copyright notice in the Description page of Project Settings.


#include "Data/YSAbilityDataAsset.h"

#include "YSAbilitySystemComponent.h"
#include "Ability/YSGameplayEffectHandler.h"
#include "Character/YSCharacterBase.h"

UYSAbilityDataAsset* UYSAbilityDataAsset::GetDataAssetFromAbilitySystemComponent(UYSAbilitySystemComponent* InASC)
{
	return InASC->GrantAbilityData;
}

TArray<FYSGrantedAbilityData> UYSAbilityDataAsset::GetAllAbilities() const
{
	TArray<FYSGrantedAbilityData> RetVal;
	
	RetVal.Append(BasicAttackAbilities);
	RetVal.Append(AvoidanceAbilities);
	RetVal.Append(SkillAbilities);
	RetVal.Append(AirAttackAbilities);
	RetVal.Add(DeathAbility);
	RetVal.Add(HitAbility);
	
	return RetVal;
}

bool UYSAbilityDataAsset::IsSkillAbility(const UClass* AbilityClass) const
{
	if ( AbilityClass == nullptr )
	{
		return false;
	}

	return SkillAbilities.ContainsByPredicate([AbilityClass](const FYSGrantedAbilityData& Data)
	{
		return Data.AbilityClass.Get() == AbilityClass;
	});
}

#if WITH_EDITOR
void UYSAbilityDataAsset::PostEditChangeChainProperty(struct FPropertyChangedChainEvent& PropertyChangedEvent)
{
	Super::PostEditChangeChainProperty(PropertyChangedEvent);
	FYSGameplayEffectHandler::SyncAllIn(GetClass(), this);
}
#endif

UYSTaggedMontageAsset* UYSTaggedMontageAsset::GetMontageAsset(AActor* InActor)
{
	if ( AYSCharacterBase* YSCharacter = Cast<AYSCharacterBase>(InActor) )
	{
		return YSCharacter->TaggedMontageAsset;
	}
	
	return nullptr;
}

namespace
{
	int32 GetTagDepth(const FGameplayTag& Tag)
	{
		return Tag.GetGameplayTagParents().Num();
	}
}

UAnimMontage* UYSTaggedMontageAsset::ReplaceMontage(AActor* InActor, UAnimMontage* InMontage)
{
	const UYSTaggedMontageAsset* MontageAsset = GetMontageAsset(InActor);

	if ( IsValid(MontageAsset) == false || IsValid(InMontage) == false )
	{
		return InMontage;
	}

	const TSoftObjectPtr<UAnimMontage>* Replacement = MontageAsset->MontageReplacements.Find(TSoftObjectPtr<UAnimMontage>(InMontage));

	if ( Replacement == nullptr || Replacement->IsNull() )
	{
		return InMontage;
	}

	UAnimMontage* Loaded = Replacement->LoadSynchronous();
	return IsValid(Loaded) ? Loaded : InMontage;
}

TSoftObjectPtr<UAnimMontage> UYSTaggedMontageAsset::SelectBest(const FGameplayTagContainer& Query) const
{
	const FYSTaggedMontageEntry* Best = nullptr;
	int32 BestScore = -1;

	for (const FYSTaggedMontageEntry& Entry : MontageEntries)
	{
		if ( Entry.Montage.IsNull() )
			continue;
		
		if ( Query.HasAll(Entry.RequiredTags) == false )
			continue;
		
		int32 Score = 0;
		for (const FGameplayTag& RequiredTag : Entry.RequiredTags)
			Score += GetTagDepth(RequiredTag);

		if ( Score > BestScore )
		{
			BestScore = Score;
			Best = &Entry;
		}
	}

	return Best ? Best->Montage : nullptr;
}
