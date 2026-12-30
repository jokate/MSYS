#include "Parts/YSInventorySubsystem.h"

#include "Ability/YSGameplayAbility.h"
#include "Algo/Count.h"
#include "Engine/GameInstance.h"
#include "GameplayEffect.h"
#include "Parts/YSLootTypes.h"
#include "YSDeveloperSettings.h"
#include "Engine/DataTable.h"

void UYSInventorySubsystem::ResetForRun(const TArray<FName>& Characters)
{
	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();

	PartSlots.Reset();
	PartSlots.SetNum(FMath::Max(Settings->PartInventoryCapacity, 1));

	Materials.Reset();
	RunRecipes.Reset();
	RunCurrency = 0;

	MemberCharacters = Characters;
	Loadouts.Reset();
	Loadouts.SetNum(MemberCharacters.Num());

	for ( FYSMemberLoadout& Loadout : Loadouts )
	{
		Loadout.Slots.SetNum(Settings->PartSlotLayout.Num());
	}

	OnInventoryChanged.Broadcast();
}

FYSInventorySaveState UYSInventorySubsystem::CaptureState() const
{
	FYSInventorySaveState State;
	State.PartSlots = PartSlots;
	State.Loadouts = Loadouts;
	State.RunRecipes = RunRecipes;
	State.RunCurrency = RunCurrency;

	for ( const TPair<FName, int32>& Pair : Materials )
	{
		State.Materials.Add({ Pair.Key, Pair.Value });
	}

	return State;
}

void UYSInventorySubsystem::RestoreState(const FYSInventorySaveState& State, const TArray<FName>& Characters)
{
	// 저장한 뒤 칸 배치나 인벤토리 칸 수를 바꿨을 수 있다. 지금 모양으로 비우고 맞는 자리만 옮긴다.
	ResetForRun(Characters);

	TArray<FName> Homeless;

	for ( int32 Index = 0; Index < State.PartSlots.Num(); ++Index )
	{
		const FYSPartItem& Saved = State.PartSlots[Index];

		if ( Saved.IsEmpty() || FindDefinition(Saved.PartRow) == nullptr )
		{
			continue;
		}

		if ( PartSlots.IsValidIndex(Index) )
		{
			PartSlots[Index] = Saved;
		}
		else
		{
			Homeless.Add(Saved.PartRow);
		}
	}

	for ( int32 Member = 0; Member < State.Loadouts.Num(); ++Member )
	{
		const TArray<FYSPartItem>& Saved = State.Loadouts[Member].Slots;

		for ( int32 Slot = 0; Slot < Saved.Num(); ++Slot )
		{
			const FYSPartLocation At(Member, Slot);
			FYSPartItem* Target = GetMutableItem(At);

			if ( Saved[Slot].IsEmpty() || FindDefinition(Saved[Slot].PartRow) == nullptr )
			{
				continue;
			}

			if ( Target && CanPlace(Saved[Slot], At) )
			{
				*Target = Saved[Slot];
			}
			else
			{
				Homeless.Add(Saved[Slot].PartRow);
			}
		}
	}

	// 자리를 잃은 파츠는 인벤토리 빈 칸으로 보낸다. 빈 칸도 없으면 버리고 로그를 남긴다.
	// 이어 하는 중이라 저장 알림(OnInventoryEdited)은 내지 않는다.
	for ( const FName& Row : Homeless )
	{
		UE_CLOG(PlaceInInventory(Row) == false, LogTemp, Warning, TEXT("[Part] 이어 하기 — %s 이 들어갈 칸이 없어 버렸다."), *Row.ToString());
	}

	// 저장한 뒤 재료 표 · 레시피 표에서 빠진 행은 버린다.
	for ( const FYSMaterialAmount& Saved : State.Materials )
	{
		if ( Saved.Amount > 0 && FindMaterial(Saved.Material) )
		{
			Materials.FindOrAdd(Saved.Material) += Saved.Amount;
		}
	}

	RunRecipes = State.RunRecipes.FilterByPredicate([this](const FName& Row) { return FindRecipe(Row) != nullptr; });
	RunCurrency = State.RunCurrency;

	OnInventoryChanged.Broadcast();
}

bool UYSInventorySubsystem::AddToInventory(FName PartRow)
{
	if ( PlaceInInventory(PartRow) == false )
	{
		return false;
	}

	NotifyEdited();
	return true;
}

bool UYSInventorySubsystem::PlaceInInventory(FName PartRow)
{
	if ( FindDefinition(PartRow) == nullptr )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Part] 파츠 표에 %s 행이 없어 넣지 않았다."), *PartRow.ToString());
		return false;
	}

	FYSPartItem* Empty = PartSlots.FindByPredicate([](const FYSPartItem& Item) { return Item.IsEmpty(); });

	if ( Empty == nullptr )
	{
		return false;
	}

	Empty->PartRow = PartRow;
	return true;
}

void UYSInventorySubsystem::NotifyEdited()
{
	OnInventoryChanged.Broadcast();
	OnInventoryEdited.Broadcast();
}

bool UYSInventorySubsystem::MovePart(const FYSPartLocation& From, const FYSPartLocation& To)
{
	if ( CanMove(From, To) == false )
	{
		return false;
	}

	Swap(*GetMutableItem(From), *GetMutableItem(To));

	// 스탯을 먼저 다시 건다. 그 뒤 저장 알림이 바뀐 최대 체력으로 비율을 적는다.
	if ( From.IsInventory() == false )
	{
		OnMemberPartsChanged.Broadcast(From.Member);
	}

	if ( To.IsInventory() == false && To.Member != From.Member )
	{
		OnMemberPartsChanged.Broadcast(To.Member);
	}

	NotifyEdited();
	return true;
}

bool UYSInventorySubsystem::CanMove(const FYSPartLocation& From, const FYSPartLocation& To) const
{
	const FYSPartItem* Source = GetItem(From);
	const FYSPartItem* Target = GetItem(To);

	if ( Source == nullptr || Target == nullptr || Source == Target || Source->IsEmpty() )
	{
		return false;
	}

	// 맞바꾸므로 두 방향이 다 맞아야 한다. 투구를 무기 칸에 놓으면 무기가 투구 칸으로 가지 못한다.
	return CanPlace(*Source, To) && CanPlace(*Target, From);
}

FYSPartLocation UYSInventorySubsystem::FindQuickTarget(const FYSPartLocation& From, int32 Member) const
{
	const FYSPartItem* Item = GetItem(From);

	if ( Item == nullptr || Item->IsEmpty() )
	{
		return FYSPartLocation();
	}

	if ( From.IsInventory() == false )
	{
		const int32 Empty = PartSlots.IndexOfByPredicate([](const FYSPartItem& Slot) { return Slot.IsEmpty(); });
		return Empty == INDEX_NONE ? FYSPartLocation() : FYSPartLocation(INDEX_NONE, Empty);
	}

	return FindMemberSlot(From, Member);
}

FYSPartLocation UYSInventorySubsystem::FindMemberSlot(const FYSPartLocation& From, int32 Member) const
{
	const FYSPartItem* Item = GetItem(From);

	if ( Item == nullptr || Item->IsEmpty() )
	{
		return FYSPartLocation();
	}

	if ( Loadouts.IsValidIndex(Member) == false )
	{
		return FYSPartLocation();
	}

	// 칸 배치 순서대로 본다. 무기 파츠 칸이 둘이면 앞 칸부터 채우고, 둘 다 차 있으면 앞 칸과 바꾼다.
	int32 FirstFit = INDEX_NONE;

	for ( int32 Slot = 0; Slot < Loadouts[Member].Slots.Num(); ++Slot )
	{
		const FYSPartLocation At(Member, Slot);

		// 맞바꾸므로 그 칸의 파츠가 From 으로 돌아갈 수 있어야 한다.
		if ( CanMove(From, At) == false )
		{
			continue;
		}

		if ( Loadouts[Member].Slots[Slot].IsEmpty() )
		{
			return At;
		}

		FirstFit = FirstFit == INDEX_NONE ? Slot : FirstFit;
	}

	return FirstFit == INDEX_NONE ? FYSPartLocation() : FYSPartLocation(Member, FirstFit);
}

bool UYSInventorySubsystem::DiscardPart(const FYSPartLocation& At)
{
	FName Discarded;
	return TakePart(At, Discarded);
}

bool UYSInventorySubsystem::TakePart(const FYSPartLocation& At, FName& OutPartRow)
{
	FYSPartItem* Item = GetMutableItem(At);

	if ( Item == nullptr || Item->IsEmpty() )
	{
		return false;
	}

	OutPartRow = Item->PartRow;
	*Item = FYSPartItem();

	if ( At.IsInventory() == false )
	{
		OnMemberPartsChanged.Broadcast(At.Member);
	}

	NotifyEdited();
	return true;
}

int32 UYSInventorySubsystem::GetFreeInventorySlotCount() const
{
	return Algo::CountIf(PartSlots, [](const FYSPartItem& Item) { return Item.IsEmpty(); });
}

bool UYSInventorySubsystem::AddMaterial(FName Material, int32 Amount)
{
	if ( Amount <= 0 || FindMaterial(Material) == nullptr )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Inventory] 재료 표에 %s 행이 없거나 수가 %d 라 받지 않았다."), *Material.ToString(), Amount);
		return false;
	}

	Materials.FindOrAdd(Material) += Amount;
	NotifyEdited();
	return true;
}

void UYSInventorySubsystem::AddMaterials(const TArray<FYSMaterialAmount>& Amounts)
{
	for ( const FYSMaterialAmount& Each : Amounts )
	{
		Materials.FindOrAdd(Each.Material) += Each.Amount;
	}

	NotifyEdited();
}

bool UYSInventorySubsystem::HasMaterials(const TArray<FYSMaterialAmount>& Amounts) const
{
	return Amounts.ContainsByPredicate([this](const FYSMaterialAmount& Cost) { return GetMaterial(Cost.Material) < Cost.Amount; }) == false;
}

bool UYSInventorySubsystem::SpendMaterials(const TArray<FYSMaterialAmount>& Amounts)
{
	if ( HasMaterials(Amounts) == false )
	{
		return false;
	}

	for ( const FYSMaterialAmount& Each : Amounts )
	{
		int32& Count = Materials.FindOrAdd(Each.Material);
		Count -= Each.Amount;

		// 0 이 된 재료는 지운다.
		if ( Count <= 0 )
		{
			Materials.Remove(Each.Material);
		}
	}

	NotifyEdited();
	return true;
}

bool UYSInventorySubsystem::AddRunCurrency(int32 Amount)
{
	if ( Amount <= 0 )
	{
		return false;
	}

	RunCurrency += Amount;
	NotifyEdited();
	return true;
}

bool UYSInventorySubsystem::SpendRunCurrency(int32 Amount)
{
	if ( Amount < 0 || RunCurrency < Amount )
	{
		return false;
	}

	RunCurrency -= Amount;
	NotifyEdited();
	return true;
}

bool UYSInventorySubsystem::AddRunRecipe(FName RecipeRow)
{
	if ( FindRecipe(RecipeRow) == nullptr )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Inventory] 레시피 표에 %s 행이 없어 줍지 않았다."), *RecipeRow.ToString());
		return false;
	}

	RunRecipes.Add(RecipeRow);
	NotifyEdited();
	return true;
}

int32 FYSPartDefinition::Collect(UGameInstance& GameInstance, FName Row, int32 Amount) const
{
	UYSInventorySubsystem* Inventory = GameInstance.GetSubsystem<UYSInventorySubsystem>();
	int32 Collected = 0;

	// 한 개씩 넣는다. 칸이 다 차면 멈추고 남은 수는 대상에 남는다.
	while ( Inventory && Collected < Amount && Inventory->AddToInventory(Row) )
	{
		++Collected;
	}

	return Collected;
}

int32 FYSMaterialDefinition::Collect(UGameInstance& GameInstance, FName Row, int32 Amount) const
{
	UYSInventorySubsystem* Inventory = GameInstance.GetSubsystem<UYSInventorySubsystem>();
	return Inventory && Inventory->AddMaterial(Row, Amount) ? Amount : 0;
}

int32 FYSRunCurrencyDefinition::Collect(UGameInstance& GameInstance, FName Row, int32 Amount) const
{
	UYSInventorySubsystem* Inventory = GameInstance.GetSubsystem<UYSInventorySubsystem>();
	return Inventory && Inventory->AddRunCurrency(Amount) ? Amount : 0;
}

int32 FYSRecipeDefinition::Collect(UGameInstance& GameInstance, FName Row, int32 Amount) const
{
	UYSInventorySubsystem* Inventory = GameInstance.GetSubsystem<UYSInventorySubsystem>();
	int32 Collected = 0;

	while ( Inventory && Collected < Amount && Inventory->AddRunRecipe(Row) )
	{
		++Collected;
	}

	return Collected;
}

bool FYSPartDefinition::HasRoom(const UGameInstance& GameInstance) const
{
	const UYSInventorySubsystem* Inventory = GameInstance.GetSubsystem<UYSInventorySubsystem>();
	return Inventory && Inventory->GetFreeInventorySlotCount() > 0;
}

bool FYSPartDefinition::IsLootCandidate(const FYSLootContext& Context, FName Row) const
{
	return OwnerCharacter.IsNone() || Context.SquadCharacters.Contains(OwnerCharacter);
}

void UYSInventorySubsystem::GetMemberEffects(int32 Member, TArray<TSubclassOf<UGameplayEffect>>& OutEffects) const
{
	if ( Loadouts.IsValidIndex(Member) == false )
	{
		return;
	}

	for ( const FYSPartItem& Item : Loadouts[Member].Slots )
	{
		const FYSPartDefinition* Definition = FindDefinition(Item.PartRow);

		if ( Definition && Definition->Effect.IsNull() == false )
		{
			OutEffects.Add(Definition->Effect.LoadSynchronous());
		}
	}
}

void UYSInventorySubsystem::GetMemberAbilityOverrides(int32 Member, TMap<FGameplayTag, TSubclassOf<UYSGameplayAbility>>& OutOverrides) const
{
	if ( Loadouts.IsValidIndex(Member) == false )
	{
		return;
	}

	for ( const FYSPartItem& Item : Loadouts[Member].Slots )
	{
		const FYSPartDefinition* Definition = FindDefinition(Item.PartRow);

		if ( Definition == nullptr )
		{
			continue;
		}

		for ( const TPair<FGameplayTag, TSoftClassPtr<UYSGameplayAbility>>& Override : Definition->AbilityOverrides )
		{
			if ( Override.Value.IsNull() == false )
			{
				OutOverrides.Add(Override.Key, Override.Value.LoadSynchronous());
			}
		}
	}
}

bool UYSInventorySubsystem::CanPlace(const FYSPartItem& Item, const FYSPartLocation& At) const
{
	if ( GetItem(At) == nullptr )
	{
		return false;
	}

	if ( Item.IsEmpty() || At.IsInventory() )
	{
		return true;
	}

	const FYSPartDefinition* Definition = FindDefinition(Item.PartRow);
	const TArray<EYSPartSlotKind>& Layout = GetDefault<UYSDeveloperSettings>()->PartSlotLayout;

	if ( Definition == nullptr || Layout.IsValidIndex(At.Index) == false || Layout[At.Index] != Definition->SlotKind )
	{
		return false;
	}

	return Definition->IsUsableBy(MemberCharacters[At.Member]);
}

const FYSPartItem* UYSInventorySubsystem::GetItem(const FYSPartLocation& At) const
{
	if ( At.IsInventory() )
	{
		return PartSlots.IsValidIndex(At.Index) ? &PartSlots[At.Index] : nullptr;
	}

	if ( Loadouts.IsValidIndex(At.Member) == false || Loadouts[At.Member].Slots.IsValidIndex(At.Index) == false )
	{
		return nullptr;
	}

	return &Loadouts[At.Member].Slots[At.Index];
}

FYSPartItem* UYSInventorySubsystem::GetMutableItem(const FYSPartLocation& At)
{
	return const_cast<FYSPartItem*>(GetItem(At));
}

const FYSPartDefinition* UYSInventorySubsystem::FindDefinition(FName PartRow) const
{
	const UDataTable* Table = GetDefault<UYSDeveloperSettings>()->GetPartTable();

	if ( Table == nullptr || PartRow.IsNone() )
	{
		return nullptr;
	}

	return Table->FindRow<FYSPartDefinition>(PartRow, TEXT("Part"), false);
}

const FYSMaterialDefinition* UYSInventorySubsystem::FindMaterial(FName Material) const
{
	const UDataTable* Table = GetDefault<UYSDeveloperSettings>()->GetMaterialTable();
	return Table && Material.IsNone() == false ? Table->FindRow<FYSMaterialDefinition>(Material, TEXT("Material"), false) : nullptr;
}

const FYSRecipeDefinition* UYSInventorySubsystem::FindRecipe(FName RecipeRow) const
{
	const UDataTable* Table = GetDefault<UYSDeveloperSettings>()->GetRecipeTable();
	return Table && RecipeRow.IsNone() == false ? Table->FindRow<FYSRecipeDefinition>(RecipeRow, TEXT("Recipe"), false) : nullptr;
}
