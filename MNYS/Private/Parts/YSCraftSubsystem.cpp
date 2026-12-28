#include "Parts/YSCraftSubsystem.h"

#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "General/YSStruct.h"
#include "Parts/YSInventorySubsystem.h"
#include "Parts/YSLootTypes.h"
#include "Subsystem/YSMetaSubsystem.h"
#include "YSDeveloperSettings.h"

void UYSCraftSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// 분해 · 제작이 인벤토리를, 아는 레시피 · 환산이 메타 서브시스템을 읽는다.
	Collection.InitializeDependency<UYSInventorySubsystem>();
	Collection.InitializeDependency<UYSMetaSubsystem>();
}

UYSInventorySubsystem* UYSCraftSubsystem::GetInventory() const
{
	return GetGameInstance()->GetSubsystem<UYSInventorySubsystem>();
}

bool UYSCraftSubsystem::IsRecipeKnown(FName RecipeRow) const
{
	if ( GetInventory()->GetRunRecipes().Contains(RecipeRow) )
	{
		return true;
	}

	// 해금 ID 는 레시피 행 이름을 그대로 쓴다. 시작 레시피는 「처음부터 열린 해금」에 넣는다.
	const UYSMetaSubsystem* Meta = GetGameInstance()->GetSubsystem<UYSMetaSubsystem>();
	return Meta && Meta->IsUnlocked(RecipeRow);
}

void UYSCraftSubsystem::GetKnownRecipes(TArray<FName>& OutRecipes) const
{
	const UDataTable* Table = GetDefault<UYSDeveloperSettings>()->GetRecipeTable();

	if ( Table == nullptr )
	{
		return;
	}

	for ( const FName& Row : Table->GetRowNames() )
	{
		if ( IsRecipeKnown(Row) )
		{
			OutRecipes.Add(Row);
		}
	}
}

const TArray<FYSMaterialAmount>* UYSCraftSubsystem::GetDismantleYield(const FYSPartLocation& At) const
{
	const UYSInventorySubsystem* Inventory = GetInventory();
	const FYSPartItem* Item = Inventory ? Inventory->GetItem(At) : nullptr;
	const FYSPartDefinition* Definition = Item ? Inventory->FindDefinition(Item->PartRow) : nullptr;

	return Definition ? &Definition->DismantleMaterials : nullptr;
}

bool UYSCraftSubsystem::Dismantle(const FYSPartLocation& At)
{
	UYSInventorySubsystem* Inventory = GetInventory();
	const TArray<FYSMaterialAmount>* Yield = GetDismantleYield(At);

	if ( Inventory == nullptr || Yield == nullptr )
	{
		return false;
	}

	// 빼면 파츠 행을 다시 읽을 수 없다. 받을 재료를 먼저 옮겨 둔다.
	const TArray<FYSMaterialAmount> Gained = *Yield;
	FName PartRow;

	if ( Inventory->TakePart(At, PartRow) == false )
	{
		return false;
	}

	Inventory->AddMaterials(Gained);
	UE_LOG(LogTemp, Log, TEXT("[Craft] %s 분해 — 재료 %d종"), *PartRow.ToString(), Gained.Num());
	return true;
}

EYSCraftBlock UYSCraftSubsystem::GetCraftBlock(FName RecipeRow) const
{
	const UYSInventorySubsystem* Inventory = GetInventory();
	const FYSRecipeDefinition* Recipe = Inventory ? Inventory->FindRecipe(RecipeRow) : nullptr;

	if ( Inventory == nullptr || Recipe == nullptr || Inventory->FindDefinition(Recipe->ResultPart) == nullptr )
	{
		return EYSCraftBlock::InvalidRecipe;
	}

	if ( Recipe->Costs.ContainsByPredicate([Inventory](const FYSMaterialAmount& Cost) { return Inventory->FindMaterial(Cost.Material) == nullptr; }) )
	{
		return EYSCraftBlock::InvalidRecipe;
	}

	if ( IsRecipeKnown(RecipeRow) == false )
	{
		return EYSCraftBlock::UnknownRecipe;
	}

	if ( Inventory->HasMaterials(Recipe->Costs) == false )
	{
		return EYSCraftBlock::NotEnoughMaterial;
	}

	// 칸이 없으면 버리기 · 분해로 비운 뒤 만든다.
	return Inventory->GetFreeInventorySlotCount() > 0 ? EYSCraftBlock::None : EYSCraftBlock::InventoryFull;
}

bool FYSRecipeDefinition::IsLootCandidate(const FYSLootContext& Context, FName Row) const
{
	return Context.bForSale == false || Context.KnownRecipes.Contains(Row) == false;
}

bool UYSCraftSubsystem::Craft(FName RecipeRow)
{
	if ( GetCraftBlock(RecipeRow) != EYSCraftBlock::None )
	{
		return false;
	}

	UYSInventorySubsystem* Inventory = GetInventory();
	const FYSRecipeDefinition* Recipe = Inventory->FindRecipe(RecipeRow);

	// 파츠를 먼저 넣는다. 못 넣으면 재료를 건드리지 않은 채 끝난다.
	if ( Inventory->AddToInventory(Recipe->ResultPart) == false )
	{
		return false;
	}

	Inventory->SpendMaterials(Recipe->Costs);
	UE_LOG(LogTemp, Log, TEXT("[Craft] %s 제작 — %s"), *RecipeRow.ToString(), *Recipe->ResultPart.ToString());
	return true;
}

void UYSCraftSubsystem::FillReturnReceipt(FYSRunReceipt& Receipt) const
{
	const UYSMetaSubsystem* Meta = GetGameInstance()->GetSubsystem<UYSMetaSubsystem>();
	const UYSInventorySubsystem* Inventory = GetInventory();
	int32 MaterialCurrency = 0;
	int32 RecipeCurrency = 0;

	// 남은 재료는 개당 「귀환 환산 재화」로 바꾼다. 임시 규칙이다 (09_ECONOMY §0.3-3).
	for ( const TPair<FName, int32>& Pair : Inventory->GetMaterials() )
	{
		const FYSMaterialDefinition* Material = Inventory->FindMaterial(Pair.Key);
		MaterialCurrency += Material ? Material->ReturnCurrency * Pair.Value : 0;
	}

	// 이미 연 레시피는 「중복 환산 재화」로 바꾼다. 이번 런에 같은 새 레시피를 두 번 주웠으면 두 번째부터 이미 연 것으로 친다.
	TSet<FName> NewRecipes;

	for ( const FName& Row : Inventory->GetRunRecipes() )
	{
		const FYSRecipeDefinition* Recipe = Inventory->FindRecipe(Row);

		if ( Recipe == nullptr )
		{
			continue;
		}

		bool bPickedTwice = false;

		if ( Meta && Meta->IsUnlocked(Row) == false )
		{
			NewRecipes.Add(Row, &bPickedTwice);

			if ( bPickedTwice == false )
			{
				Receipt.Recipes.Add(Row);
				continue;
			}
		}

		RecipeCurrency += Recipe->DuplicateReturnCurrency;
	}

	Receipt.Currency += MaterialCurrency + RecipeCurrency;
	UE_LOG(LogTemp, Log, TEXT("[Craft] 귀환 환산 — 재료 +%d · 이미 연 레시피 +%d · 새 레시피 %d개"), MaterialCurrency, RecipeCurrency, Receipt.Recipes.Num());
}
