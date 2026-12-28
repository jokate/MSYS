#include "Parts/YSShopTypes.h"

#include "Engine/GameInstance.h"
#include "Parts/YSInventorySubsystem.h"
#include "Parts/YSLootTypes.h"

EYSBuyBlock YSItem::GetBuyBlock(const UGameInstance& GameInstance, const FDataTableRowHandle& Item)
{
	const FYSItemDefinition* Definition = Item.GetRow<FYSItemDefinition>(TEXT("GetBuyBlock"));
	const UYSInventorySubsystem* Inventory = GameInstance.GetSubsystem<UYSInventorySubsystem>();

	if ( Definition == nullptr || Inventory == nullptr || Definition->ShopPrice <= 0 )
	{
		return EYSBuyBlock::NotForSale;
	}

	// 매물을 뽑은 뒤에 상자에서 같은 레시피를 받았을 수 있다. 뽑을 때와 같은 규칙으로 다시 본다.
	if ( Definition->IsLootCandidate(MakeLootContext(GameInstance, true), Item.RowName) == false )
	{
		return EYSBuyBlock::NotForSale;
	}

	if ( Inventory->GetRunCurrency() < Definition->ShopPrice )
	{
		return EYSBuyBlock::NotEnoughCurrency;
	}

	return Definition->HasRoom(GameInstance) ? EYSBuyBlock::None : EYSBuyBlock::InventoryFull;
}

bool YSItem::BuyOne(UGameInstance& GameInstance, const FDataTableRowHandle& Item)
{
	if ( GetBuyBlock(GameInstance, Item) != EYSBuyBlock::None )
	{
		return false;
	}

	const FYSItemDefinition* Definition = Item.GetRow<FYSItemDefinition>(TEXT("BuyOne"));

	// 아이템을 먼저 넣는다. 못 넣으면 재화를 건드리지 않은 채 끝난다.
	if ( Definition->Collect(GameInstance, Item.RowName, 1) == 0 )
	{
		return false;
	}

	return GameInstance.GetSubsystem<UYSInventorySubsystem>()->SpendRunCurrency(Definition->ShopPrice);
}
