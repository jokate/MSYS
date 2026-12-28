// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Parts/YSItemTypes.h"
#include "Parts/YSShopTypes.h"
#include "Stage/YSOutpost.h"
#include "YSShopOutpost.generated.h"

/** 매물을 파는 거점. 매물은 런이 갖고, 이 액터는 거점 순번만 안다. 화면은 이 액터의 함수만 부른다. */
UCLASS()
class MNYS_API AYSShopOutpost : public AYSOutpost
{
	GENERATED_BODY()

public :
	TConstArrayView<FYSItemStack> GetStock() const;

	EYSBuyBlock GetBuyBlock(int32 StockIndex) const;

	/** 첫 구매에 거점을 처리해 위협도를 올린다. 산 줄은 빠지므로 돌아온 뒤 순번을 다시 읽는다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Stage")
	bool Buy(int32 StockIndex);
};
