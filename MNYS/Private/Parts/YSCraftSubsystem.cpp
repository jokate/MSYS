#include "Parts/YSCraftSubsystem.h"

#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "General/YSStruct.h"
#include "Parts/YSPartSubsystem.h"
#include "Subsystem/YSMetaSubsystem.h"
#include "YSDeveloperSettings.h"

void UYSCraftSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// 분해 · 제작이 파츠 서브시스템을, 아는 레시피 · 환산이 메타 서브시스템을 읽는다.
	Collection.InitializeDependency<UYSPartSubsystem>();
	Collection.InitializeDependency<UYSMetaSubsystem>();
}

UYSPartSubsystem* UYSCraftSubsystem::GetParts() const
{
	return GetGameInstance()->GetSubsystem<UYSPartSubsystem>();
}

void UYSCraftSubsystem::ResetForRun()
{
	Materials.Reset();
	RunRecipes.Reset();
	OnCraftChanged.Broadcast();
}

FYSCraftSaveState UYSCraftSubsystem::CaptureState() const
{
	FYSCraftSaveState State;

	for ( const TPair<FName, int32>& Pair : Materials )
	{
		State.Materials.Add({ Pair.Key, Pair.Value });
	}

	State.RunRecipes = RunRecipes;
	return State;
}

void UYSCraftSubsystem::RestoreState(const FYSCraftSaveState& State)
{
	Materials.Reset();

	// 저장한 뒤 재료 표 · 레시피 표에서 빠진 행은 버린다.
	for ( const FYSMaterialAmount& Saved : State.Materials )
	{
		if ( Saved.Amount > 0 && FindMaterial(Saved.Material) )
		{
			Materials.FindOrAdd(Saved.Material) += Saved.Amount;
		}
	}

	RunRecipes = State.RunRecipes.FilterByPredicate([this](const FName& Row) { return FindRecipe(Row) != nullptr; });

	// 이어 하는 중이라 저장 알림(OnCraftEdited)은 내지 않는다.
	OnCraftChanged.Broadcast();
}

bool UYSCraftSubsystem::AddMaterial(FName Material, int32 Amount)
{
	if ( Amount <= 0 || FindMaterial(Material) == nullptr )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Craft] 재료 표에 %s 행이 없거나 수가 %d 라 받지 않았다."), *Material.ToString(), Amount);
		return false;
	}

	Materials.FindOrAdd(Material) += Amount;
	NotifyEdited();
	return true;
}

bool UYSCraftSubsystem::AddRunRecipe(FName RecipeRow)
{
	if ( FindRecipe(RecipeRow) == nullptr )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Craft] 레시피 표에 %s 행이 없어 줍지 않았다."), *RecipeRow.ToString());
		return false;
	}

	RunRecipes.Add(RecipeRow);
	NotifyEdited();
	return true;
}

bool UYSCraftSubsystem::IsRecipeKnown(FName RecipeRow) const
{
	if ( RunRecipes.Contains(RecipeRow) )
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
	const UYSPartSubsystem* Parts = GetParts();
	const FYSPartItem* Item = Parts ? Parts->GetItem(At) : nullptr;
	const FYSPartDefinition* Definition = Item ? Parts->FindDefinition(Item->PartRow) : nullptr;

	return Definition ? &Definition->DismantleMaterials : nullptr;
}

bool UYSCraftSubsystem::Dismantle(const FYSPartLocation& At)
{
	UYSPartSubsystem* Parts = GetParts();
	const TArray<FYSMaterialAmount>* Yield = GetDismantleYield(At);

	if ( Parts == nullptr || Yield == nullptr )
	{
		return false;
	}

	// 빼면 파츠 행을 다시 읽을 수 없다. 받을 재료를 먼저 옮겨 둔다.
	const TArray<FYSMaterialAmount> Gained = *Yield;
	FName PartRow;

	if ( Parts->TakePart(At, PartRow) == false )
	{
		return false;
	}

	ApplyMaterials(Gained, 1);
	UE_LOG(LogTemp, Log, TEXT("[Craft] %s 분해 — 재료 %d종"), *PartRow.ToString(), Gained.Num());
	NotifyEdited();
	return true;
}

EYSCraftBlock UYSCraftSubsystem::GetCraftBlock(FName RecipeRow) const
{
	const UYSPartSubsystem* Parts = GetParts();
	const FYSRecipeDefinition* Recipe = FindRecipe(RecipeRow);

	if ( Parts == nullptr || Recipe == nullptr || Parts->FindDefinition(Recipe->ResultPart) == nullptr )
	{
		return EYSCraftBlock::InvalidRecipe;
	}

	if ( Recipe->Costs.ContainsByPredicate([this](const FYSMaterialAmount& Cost) { return FindMaterial(Cost.Material) == nullptr; }) )
	{
		return EYSCraftBlock::InvalidRecipe;
	}

	if ( IsRecipeKnown(RecipeRow) == false )
	{
		return EYSCraftBlock::UnknownRecipe;
	}

	if ( HasMaterials(Recipe->Costs) == false )
	{
		return EYSCraftBlock::NotEnoughMaterial;
	}

	// 칸이 없으면 버리기 · 분해로 비운 뒤 만든다.
	return Parts->GetFreeInventorySlotCount() > 0 ? EYSCraftBlock::None : EYSCraftBlock::InventoryFull;
}

bool UYSCraftSubsystem::Craft(FName RecipeRow)
{
	if ( GetCraftBlock(RecipeRow) != EYSCraftBlock::None )
	{
		return false;
	}

	const FYSRecipeDefinition* Recipe = FindRecipe(RecipeRow);

	// 파츠를 먼저 넣는다. 못 넣으면 재료를 건드리지 않은 채 끝난다.
	if ( GetParts()->AddToInventory(Recipe->ResultPart) == false )
	{
		return false;
	}

	ApplyMaterials(Recipe->Costs, -1);
	UE_LOG(LogTemp, Log, TEXT("[Craft] %s 제작 — %s"), *RecipeRow.ToString(), *Recipe->ResultPart.ToString());
	NotifyEdited();
	return true;
}

void UYSCraftSubsystem::FillReturnReceipt(FYSRunReceipt& Receipt) const
{
	const UYSMetaSubsystem* Meta = GetGameInstance()->GetSubsystem<UYSMetaSubsystem>();
	int32 MaterialCurrency = 0;
	int32 RecipeCurrency = 0;

	// 남은 재료는 개당 「귀환 환산 재화」로 바꾼다. 임시 규칙이다 (09_ECONOMY §0.3-3).
	for ( const TPair<FName, int32>& Pair : Materials )
	{
		const FYSMaterialDefinition* Material = FindMaterial(Pair.Key);
		MaterialCurrency += Material ? Material->ReturnCurrency * Pair.Value : 0;
	}

	// 이미 연 레시피는 「중복 환산 재화」로 바꾼다. 이번 런에 같은 새 레시피를 두 번 주웠으면 두 번째부터 이미 연 것으로 친다.
	TSet<FName> NewRecipes;

	for ( const FName& Row : RunRecipes )
	{
		const FYSRecipeDefinition* Recipe = FindRecipe(Row);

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

bool UYSCraftSubsystem::HasMaterials(const TArray<FYSMaterialAmount>& Amounts) const
{
	return Amounts.ContainsByPredicate([this](const FYSMaterialAmount& Cost) { return GetMaterial(Cost.Material) < Cost.Amount; }) == false;
}

void UYSCraftSubsystem::ApplyMaterials(const TArray<FYSMaterialAmount>& Amounts, int32 Sign)
{
	for ( const FYSMaterialAmount& Each : Amounts )
	{
		int32& Count = Materials.FindOrAdd(Each.Material);
		Count += Each.Amount * Sign;

		if ( Count <= 0 )
		{
			Materials.Remove(Each.Material);
		}
	}
}

void UYSCraftSubsystem::NotifyEdited()
{
	OnCraftChanged.Broadcast();
	OnCraftEdited.Broadcast();
}

const FYSRecipeDefinition* UYSCraftSubsystem::FindRecipe(FName RecipeRow) const
{
	const UDataTable* Table = GetDefault<UYSDeveloperSettings>()->GetRecipeTable();
	return Table && RecipeRow.IsNone() == false ? Table->FindRow<FYSRecipeDefinition>(RecipeRow, TEXT("Recipe"), false) : nullptr;
}

const FYSMaterialDefinition* UYSCraftSubsystem::FindMaterial(FName Material) const
{
	const UDataTable* Table = GetDefault<UYSDeveloperSettings>()->GetMaterialTable();
	return Table && Material.IsNone() == false ? Table->FindRow<FYSMaterialDefinition>(Material, TEXT("Material"), false) : nullptr;
}

int32 FYSMaterialDefinition::Collect(UGameInstance& GameInstance, FName Row, int32 Amount) const
{
	UYSCraftSubsystem* Craft = GameInstance.GetSubsystem<UYSCraftSubsystem>();
	return Craft && Craft->AddMaterial(Row, Amount) ? Amount : 0;
}

int32 FYSRecipeDefinition::Collect(UGameInstance& GameInstance, FName Row, int32 Amount) const
{
	UYSCraftSubsystem* Craft = GameInstance.GetSubsystem<UYSCraftSubsystem>();
	int32 Collected = 0;

	while ( Craft && Collected < Amount && Craft->AddRunRecipe(Row) )
	{
		++Collected;
	}

	return Collected;
}
