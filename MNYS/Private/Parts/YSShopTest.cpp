#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Parts/YSInventorySubsystem.h"
#include "Parts/YSLootTypes.h"
#include "Parts/YSShopTypes.h"
#include "YSDeveloperSettings.h"

namespace YSShopTest
{
	/** 공용이고 가격이 있는 첫 파츠. */
	FName FindPricedPart(const UDataTable& Table)
	{
		for ( const FName& Row : Table.GetRowNames() )
		{
			const FYSPartDefinition* Part = Table.FindRow<FYSPartDefinition>(Row, TEXT("ShopTest"), false);

			if ( Part && Part->OwnerCharacter.IsNone() && Part->ShopPrice > 0 )
			{
				return Row;
			}
		}

		return NAME_None;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSShopStockTest, "MNYS.Parts.Shop.Stock", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FYSShopStockTest::RunTest(const FString& Parameters)
{
	UDataTable* Recipes = NewObject<UDataTable>();
	Recipes->RowStruct = FYSRecipeDefinition::StaticStruct();

	FYSRecipeDefinition Priced;
	Priced.ShopPrice = 10;
	Recipes->AddRow(TEXT("Known"), Priced);
	Recipes->AddRow(TEXT("New"), Priced);
	Recipes->AddRow(TEXT("NoPrice"), FYSRecipeDefinition());

	FYSLootRoll Line;
	Line.ItemTable = Recipes;
	Line.Count = FInt32Interval(3, 3);
	Line.bAllowDuplicates = false;

	FYSLootDefinition Loot;
	Loot.Rolls.Add(Line);

	FYSLootContext Context;
	Context.KnownRecipes.Add(TEXT("Known"));
	FRandomStream Stream(1);

	TestEqual(TEXT("전리품은 세 행이 다 나온다"), YSItem::RollLoot(Loot, Context, Stream).Num(), 3);

	Context.bForSale = true;
	const TArray<FYSItemStack> Stock = YSItem::RollLoot(Loot, Context, Stream);
	TestTrue(TEXT("매물은 가격이 있고 모르는 레시피만 나온다"), Stock.Num() == 1 && Stock[0].Item.RowName == TEXT("New"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSShopBuyTest, "MNYS.Parts.Shop.Buy", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FYSShopBuyTest::RunTest(const FString& Parameters)
{
	const UDataTable* Table = GetDefault<UYSDeveloperSettings>()->GetPartTable();
	const FName Row = Table ? YSShopTest::FindPricedPart(*Table) : NAME_None;

	if ( TestFalse(TEXT("가격이 있는 공용 파츠가 있다"), Row.IsNone()) == false )
	{
		return false;
	}

	UGameInstance* GameInstance = NewObject<UGameInstance>(GEngine);
	GameInstance->InitializeStandalone();

	UYSInventorySubsystem* Inventory = GameInstance->GetSubsystem<UYSInventorySubsystem>();
	Inventory->ResetForRun({ FName() });

	FDataTableRowHandle Item;
	Item.DataTable = Table;
	Item.RowName = Row;

	const int32 Price = Table->FindRow<FYSPartDefinition>(Row, TEXT("ShopTest"))->ShopPrice;
	const int32 Capacity = Inventory->GetFreeInventorySlotCount();

	Inventory->AddRunCurrency(Price - 1);
	TestTrue(TEXT("재화가 모자라면 막힌다"), YSItem::GetBuyBlock(*GameInstance, Item) == EYSBuyBlock::NotEnoughCurrency);
	TestFalse(TEXT("재화가 모자라면 사지 못한다"), YSItem::BuyOne(*GameInstance, Item));
	TestEqual(TEXT("못 사면 인벤토리가 그대로다"), Inventory->GetFreeInventorySlotCount(), Capacity);

	Inventory->AddRunCurrency(1);
	TestTrue(TEXT("재화가 가격만큼 있으면 산다"), YSItem::BuyOne(*GameInstance, Item));
	TestEqual(TEXT("인벤토리 한 칸을 쓴다"), Inventory->GetFreeInventorySlotCount(), Capacity - 1);
	TestEqual(TEXT("가격만큼 빠진다"), Inventory->GetRunCurrency(), 0);

	while ( Inventory->AddToInventory(Row) )
	{
	}

	Inventory->AddRunCurrency(Price);
	TestTrue(TEXT("칸이 없으면 막힌다"), YSItem::GetBuyBlock(*GameInstance, Item) == EYSBuyBlock::InventoryFull);
	TestFalse(TEXT("칸이 없으면 사지 못한다"), YSItem::BuyOne(*GameInstance, Item));
	TestEqual(TEXT("못 사면 재화가 그대로다"), Inventory->GetRunCurrency(), Price);

	UWorld* World = GameInstance->GetWorld();
	GameInstance->Shutdown();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
