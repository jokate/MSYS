// Fill out your copyright notice in the Description page of Project Settings.

#include "Character/Components/YSAmmoQueueComponent.h"

#include "YSAbilitySystemComponent.h"
#include "AttackableActor/YSHitPayload.h"
#include "Character/AttributeSet/YSCharacterAttributeSetBase.h"
#include "Engine/DataTable.h"
#include "GameplayEffect.h"

UYSAmmoQueueComponent::UYSAmmoQueueComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

UYSAmmoQueueComponent* UYSAmmoQueueComponent::Get(const AActor* Owner)
{
	return IsValid(Owner) ? Owner->FindComponentByClass<UYSAmmoQueueComponent>() : nullptr;
}

void UYSAmmoQueueComponent::BeginPlay()
{
	Super::BeginPlay();

	Stream.GenerateNewSeed();

	UYSAbilitySystemComponent* ASC = GetOwnerASC();

	if ( IsValid(ASC) == false )
	{
		return;
	}

	const FGameplayAttribute CountAttribute = UYSCharacterAttributeSetBase::GetRangeAttackCountAttribute();
	CountChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(CountAttribute).AddUObject(this, &ThisClass::HandleCountChanged);

	// 스탯이 먼저 들어왔으면 알림이 이미 지나갔다.
	SyncToCount(FMath::FloorToInt(ASC->GetNumericAttribute(CountAttribute)));
}

void UYSAmmoQueueComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if ( UYSAbilitySystemComponent* ASC = GetOwnerASC() )
	{
		ASC->GetGameplayAttributeValueChangeDelegate(UYSCharacterAttributeSetBase::GetRangeAttackCountAttribute()).Remove(CountChangedHandle);
	}

	Super::EndPlay(EndPlayReason);
}

void UYSAmmoQueueComponent::HandleCountChanged(const FOnAttributeChangeData& Data)
{
	SyncToCount(FMath::FloorToInt(Data.NewValue));
}

void UYSAmmoQueueComponent::SyncToCount(int32 Count)
{
	const int32 Wanted = FMath::Max(Count, 0);

	if ( Queue.Num() == Wanted )
	{
		return;
	}

	if ( Queue.Num() > Wanted )
	{
		Queue.RemoveAt(0, Queue.Num() - Wanted);
	}

	while ( Queue.Num() < Wanted )
	{
		FYSAmmoItem Item;

		if ( DrawItem(Item) == false )
		{
			break;
		}

		Queue.Add(Item);
	}

	OnQueueChanged.Broadcast();
}

bool UYSAmmoQueueComponent::TakeNext(FYSHitPayload& OutPayload)
{
	UYSAbilitySystemComponent* ASC = GetOwnerASC();

	if ( IsValid(ASC) == false )
	{
		return false;
	}

	if ( HasInfiniteAmmo() )
	{
		FYSAmmoItem Drawn;

		if ( DrawItem(Drawn) == false )
		{
			return false;
		}

		// 먼저 넣고 앞에서 꺼낸다. 빈 탄창이면 방금 뽑은 것이 나간다.
		Queue.Add(Drawn);
		AppendEffects(Queue[0], OutPayload);
		Queue.RemoveAt(0);
		OnQueueChanged.Broadcast();
		return true;
	}

	if ( Queue.IsEmpty() )
	{
		OutPayload.DamageScale *= EmptyDamageScale;
		return false;
	}

	const FYSAmmoItem Item = Queue[0];
	AppendEffects(Item, OutPayload);

	// 장수를 줄이면 알림이 와서 맨 앞 칸이 빠진다.
	ASC->ApplyModToAttribute(UYSCharacterAttributeSetBase::GetRangeAttackCountAttribute(), EGameplayModOp::Additive, -1.f);
	return true;
}

bool UYSAmmoQueueComponent::LoadDrawn(FName Row, FYSHitPayload& OutPayload)
{
	FYSAmmoItem Item;

	if ( DrawItem(Item, Row) == false )
	{
		UE_LOG(LogTemp, Warning, TEXT("[탄약] %s 의 탄 표에서 %s 을(를) 뽑지 못했다"), *GetNameSafe(GetOwner()), *Row.ToString());
		return false;
	}

	AppendEffects(Item, OutPayload);
	return true;
}

bool UYSAmmoQueueComponent::HasBuff(const TSubclassOf<UGameplayEffect>& Buff) const
{
	const UYSAbilitySystemComponent* ASC = GetOwnerASC();
	return Buff != nullptr && IsValid(ASC) && ASC->GetGameplayEffectCount(Buff, nullptr) > 0;
}

bool UYSAmmoQueueComponent::HasInfiniteAmmo() const
{
	return InfiniteAmmoBuffs.ContainsByPredicate([this](const TSubclassOf<UGameplayEffect>& Buff)
	{
		return HasBuff(Buff);
	});
}

void UYSAmmoQueueComponent::AppendEffects(const FYSAmmoItem& Item, FYSHitPayload& OutPayload) const
{
	if ( IsValid(AmmoTable) == false )
	{
		return;
	}

	const bool bAllEffects = HasBuff(AllEffectsBuff);

	AmmoTable->ForeachRow<FYSAmmoDefinition>(TEXT("AmmoEffects"), [&](const FName& Row, const FYSAmmoDefinition& Definition)
	{
		if ( Definition.Levels.IsEmpty() || ( bAllEffects == false && Row != Item.Row ) )
		{
			return;
		}

		const int32 LevelIndex = FMath::Clamp(Item.Level, 1, Definition.Levels.Num()) - 1;
		OutPayload.Effects.Append(Definition.Levels[LevelIndex].Effects);
	});
}

bool UYSAmmoQueueComponent::DrawItem(FYSAmmoItem& OutItem, FName Row)
{
	OutItem.Row = Row.IsNone() ? DrawRow() : Row;

	if ( FindDefinition(OutItem.Row) == nullptr )
	{
		return false;
	}

	const UYSAbilitySystemComponent* ASC = GetOwnerASC();
	const float Luck = IsValid(ASC) ? ASC->GetNumericAttribute(UYSCharacterAttributeSetBase::GetAmmoLuckAttribute()) : 1.f;
	OutItem.Level = RollLevel(LevelWeights, Luck, Stream);
	return true;
}

FName UYSAmmoQueueComponent::DrawRow()
{
	if ( IsValid(AmmoTable) == false )
	{
		return NAME_None;
	}

	float Total = 0.f;

	AmmoTable->ForeachRow<FYSAmmoDefinition>(TEXT("AmmoDraw"), [&Total](const FName& Row, const FYSAmmoDefinition& Definition)
	{
		Total += FMath::Max(Definition.Weight, 0.f);
	});

	float Roll = Stream.FRand() * Total;
	FName Picked;
	bool bPicked = false;

	AmmoTable->ForeachRow<FYSAmmoDefinition>(TEXT("AmmoDraw"), [&](const FName& Row, const FYSAmmoDefinition& Definition)
	{
		if ( bPicked || Definition.Weight <= 0.f )
		{
			return;
		}

		Picked = Row;
		bPicked = Roll < Definition.Weight;
		Roll -= Definition.Weight;
	});

	return Picked;
}

int32 UYSAmmoQueueComponent::RollLevel(const TArray<float>& Weights, float Luck, FRandomStream& InStream)
{
	TArray<float> Scaled;
	float Total = 0.f;

	for ( int32 Index = 0; Index < Weights.Num(); ++Index )
	{
		const float Weight = FMath::Max(Weights[Index], 0.f) * FMath::Pow(FMath::Max(Luck, 0.f), static_cast<float>(Index));
		Scaled.Add(Weight);
		Total += Weight;
	}

	float Roll = InStream.FRand() * Total;
	int32 Level = 1;

	for ( int32 Index = 0; Index < Scaled.Num(); ++Index )
	{
		if ( Scaled[Index] <= 0.f )
		{
			continue;
		}

		Level = Index + 1;

		if ( Roll < Scaled[Index] )
		{
			break;
		}

		Roll -= Scaled[Index];
	}

	return Level;
}

const FYSAmmoDefinition* UYSAmmoQueueComponent::FindDefinition(FName Row) const
{
	return IsValid(AmmoTable) ? AmmoTable->FindRow<FYSAmmoDefinition>(Row, TEXT("AmmoQueue"), false) : nullptr;
}

UYSAbilitySystemComponent* UYSAmmoQueueComponent::GetOwnerASC() const
{
	return UYSAbilitySystemComponent::Get(GetOwner());
}
