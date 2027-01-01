// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Data/YSAmmoTypes.h"
#include "YSAmmoQueueComponent.generated.h"

class UDataTable;
class UGameplayEffect;
class UYSAbilitySystemComponent;
struct FOnAttributeChangeData;
struct FYSHitPayload;

/** 장전된 탄의 종류와 단계를 순서대로 든다. 장수는 RangeAttackCount 어트리뷰트가 정하고 이 컴포넌트는 따라간다. 그래서 장전은 전부 GE 로 한다. */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class MNYS_API UYSAmmoQueueComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UYSAmmoQueueComponent();
	static UYSAmmoQueueComponent* Get(const AActor* Owner);

	/** 맨 앞 한 발을 쓰고 그 효과를 싣는다. 비었으면 빈 탄창 피해 배율만 싣고 false 다. 탄을 쓰지 않는 버프 중에는 장수가 그대로이고 비지도 않는다. */
	bool TakeNext(FYSHitPayload& OutPayload);

	/** 새로 한 발을 뽑아 싣는다. 장전된 탄은 그대로다. Row 를 주면 종류는 그것으로 하고 단계만 뽑는다. */
	bool LoadDrawn(FName Row, FYSHitPayload& OutPayload);

	const TArray<FYSAmmoItem>& GetQueue() const { return Queue; }
	const FYSAmmoDefinition* FindDefinition(FName Row) const;

	/** 1 부터 센다. Luck 이 1 보다 크면 높은 단계일수록 가중치가 더 커진다. */
	static int32 RollLevel(const TArray<float>& Weights, float Luck, FRandomStream& InStream);

	TMulticastDelegate<void()> OnQueueChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void HandleCountChanged(const FOnAttributeChangeData& Data);
	void SyncToCount(int32 Count);
	bool DrawItem(FYSAmmoItem& OutItem, FName Row = NAME_None);
	FName DrawRow();
	bool HasBuff(const TSubclassOf<UGameplayEffect>& Buff) const;
	bool HasInfiniteAmmo() const;
	void AppendEffects(const FYSAmmoItem& Item, FYSHitPayload& OutPayload) const;
	UYSAbilitySystemComponent* GetOwnerASC() const;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "YS | Ammo", meta = (DisplayName = "탄 표", RequiredAssetDataTags = "RowStructure=/Script/MNYS.YSAmmoDefinition"))
	TObjectPtr<UDataTable> AmmoTable;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Ammo", meta = (DisplayName = "단계별 가중치 (첫 칸이 1단계)"))
	TArray<float> LevelWeights = { 1.f };

	UPROPERTY(EditDefaultsOnly, Category = "YS | Ammo", meta = (DisplayName = "빈 탄창으로 쏠 때 피해 배율", ClampMin = "0"))
	float EmptyDamageScale = 1.f;

	// 이 버프가 걸려 있으면 어떤 탄이든 표의 모든 효과를 싣는다. 비우면 쓰지 않는다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Ammo", meta = (DisplayName = "모든 효과를 싣는 버프"))
	TSubclassOf<UGameplayEffect> AllEffectsBuff;

	// 하나라도 걸려 있으면 쏠 때마다 한 발을 새로 뽑아 뒤에 넣는다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Ammo", meta = (DisplayName = "탄을 쓰지 않는 버프 (하나라도)"))
	TArray<TSubclassOf<UGameplayEffect>> InfiniteAmmoBuffs;

private:
	UPROPERTY()
	TArray<FYSAmmoItem> Queue;

	FRandomStream Stream;
	FDelegateHandle CountChangedHandle;
};
