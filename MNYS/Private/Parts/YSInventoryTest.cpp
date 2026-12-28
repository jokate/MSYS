#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Parts/YSInventorySubsystem.h"
#include "YSDeveloperSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSInventoryStateTest, "MNYS.Parts.Inventory.State", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FYSInventoryStateTest::RunTest(const FString& Parameters)
{
	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();
	const UDataTable* Parts = Settings->GetPartTable();
	const UDataTable* Materials = Settings->GetMaterialTable();
	const UDataTable* Recipes = Settings->GetRecipeTable();

	if ( TestTrue(TEXT("표 셋에 행이 있다"), Parts && Materials && Recipes && Parts->GetRowNames().Num() > 0 && Materials->GetRowNames().Num() > 0 && Recipes->GetRowNames().Num() > 0) == false )
	{
		return false;
	}

	const FName Material = Materials->GetRowNames()[0];
	const FName Recipe = Recipes->GetRowNames()[0];

	UGameInstance* GameInstance = NewObject<UGameInstance>(GEngine);
	GameInstance->InitializeStandalone();

	UYSInventorySubsystem* Inventory = GameInstance->GetSubsystem<UYSInventorySubsystem>();
	Inventory->ResetForRun(1);
	const int32 Capacity = Inventory->GetFreeInventorySlotCount();

	Inventory->AddToInventory(Parts->GetRowNames()[0]);
	Inventory->AddMaterial(Material, 3);
	Inventory->AddRunRecipe(Recipe);

	TestFalse(TEXT("모자라면 재료를 내지 않는다"), Inventory->SpendMaterials({ { Material, 4 } }));
	TestEqual(TEXT("못 내면 그대로다"), Inventory->GetMaterial(Material), 3);
	TestTrue(TEXT("재료를 낸다"), Inventory->SpendMaterials({ { Material, 1 } }));

	Inventory->AddRunCurrency(100);
	TestFalse(TEXT("모자라면 재화를 내지 않는다"), Inventory->SpendRunCurrency(101));
	TestTrue(TEXT("재화를 낸다"), Inventory->SpendRunCurrency(30));

	const FYSInventorySaveState State = Inventory->CaptureState();
	Inventory->ResetForRun(1);
	TestTrue(TEXT("새 런이면 모두 빈다"), Inventory->GetFreeInventorySlotCount() == Capacity && Inventory->GetMaterials().IsEmpty() && Inventory->GetRunRecipes().IsEmpty() && Inventory->GetRunCurrency() == 0);

	Inventory->RestoreState(State, 1);
	TestEqual(TEXT("파츠를 되살린다"), Inventory->GetFreeInventorySlotCount(), Capacity - 1);
	TestEqual(TEXT("재료를 되살린다"), Inventory->GetMaterial(Material), 2);
	TestEqual(TEXT("재화를 되살린다"), Inventory->GetRunCurrency(), 70);
	TestTrue(TEXT("주운 레시피를 되살린다"), Inventory->GetRunRecipes().Contains(Recipe));

	UWorld* World = GameInstance->GetWorld();
	GameInstance->Shutdown();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
