#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "YSShopTypes.generated.h"

class UGameInstance;

/** 구매가 막힌 까닭. 화면이 안내 글과 겉모습을 고른다. */
UENUM(BlueprintType)
enum class EYSBuyBlock : uint8
{
	None,
	NotForSale,
	NotEnoughCurrency,
	InventoryFull,
};

namespace YSItem
{
	/** 가격이 비었거나 그사이 알게 된 레시피면 NotForSale. */
	MNYS_API EYSBuyBlock GetBuyBlock(const UGameInstance& GameInstance, const FDataTableRowHandle& Item);

	/** 한 개를 받고 런 재화를 낸다. 막혔으면 아무것도 바꾸지 않고 false. */
	MNYS_API bool BuyOne(UGameInstance& GameInstance, const FDataTableRowHandle& Item);
}
