// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "StructUtils/InstancedStruct.h"
#include "YSAmmoTypes.generated.h"

class UTexture2D;
struct FYSHitPayload;

/** 단계 하나가 맞았을 때 거는 효과. */
USTRUCT()
struct MNYS_API FYSAmmoLevel
{
	GENERATED_BODY()

public :
	UPROPERTY(EditAnywhere, Category = "YS | Ammo", meta = (DisplayName = "효과", BaseStruct = "/Script/MNYS.YSDamageEffectBase", ExcludeBaseStruct))
	TArray<FInstancedStruct> Effects;
};

/** 탄 표의 행. 탄창을 쓰는 캐릭터마다 표를 하나씩 둔다. */
USTRUCT()
struct MNYS_API FYSAmmoDefinition : public FTableRowBase
{
	GENERATED_BODY()

public :
	UPROPERTY(EditAnywhere, Category = "YS | Ammo", meta = (DisplayName = "표시 이름"))
	FText DisplayName;

	UPROPERTY(EditAnywhere, Category = "YS | Ammo", meta = (DisplayName = "아이콘"))
	TObjectPtr<UTexture2D> Icon;

	UPROPERTY(EditAnywhere, Category = "YS | Ammo", meta = (DisplayName = "뽑기 가중치", ClampMin = "0"))
	float Weight = 1.f;

	// 첫 칸이 1단계다. 뽑은 단계가 칸 수보다 크면 마지막 칸을 쓴다.
	UPROPERTY(EditAnywhere, Category = "YS | Ammo", meta = (DisplayName = "단계별 효과"))
	TArray<FYSAmmoLevel> Levels;
};

/** 탄창에 든 한 발. */
USTRUCT()
struct MNYS_API FYSAmmoItem
{
	GENERATED_BODY()

public :
	UPROPERTY()
	FName Row;

	UPROPERTY()
	int32 Level = 1;
};

/** 스폰하는 액터에 탄을 싣는 방법. FYSSpawnActorConfig 가 하나를 고르고, 비우면 싣지 않는다. */
USTRUCT(BlueprintType)
struct MNYS_API FYSAmmoLoadBase
{
	GENERATED_BODY()

	virtual ~FYSAmmoLoadBase() = default;
	virtual void Load(const AActor* Attacker, FYSHitPayload& OutPayload) const {}
};

/** 맨 앞 한 발을 쓴다. 비었으면 효과 없이 약하게 나간다. */
USTRUCT(BlueprintType, DisplayName = "장전된 탄 쓰기")
struct MNYS_API FYSAmmoLoad_TakeNext : public FYSAmmoLoadBase
{
	GENERATED_BODY()

	virtual void Load(const AActor* Attacker, FYSHitPayload& OutPayload) const override;
};

/** 새로 한 발을 뽑아 싣는다. 장전된 탄은 그대로다. */
USTRUCT(BlueprintType, DisplayName = "새로 뽑아 싣기")
struct MNYS_API FYSAmmoLoad_Draw : public FYSAmmoLoadBase
{
	GENERATED_BODY()

	virtual void Load(const AActor* Attacker, FYSHitPayload& OutPayload) const override;

	// 비우면 종류도 뽑는다. 단계는 늘 뽑는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Ammo", meta = (DisplayName = "정해진 탄 (탄 표의 행)"))
	FName Row;
};
