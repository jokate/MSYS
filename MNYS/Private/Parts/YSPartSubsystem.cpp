#include "Parts/YSPartSubsystem.h"

#include "Algo/Count.h"
#include "Engine/GameInstance.h"
#include "GameplayEffect.h"
#include "Parts/YSLootTypes.h"
#include "YSDeveloperSettings.h"
#include "Engine/DataTable.h"

void UYSPartSubsystem::ResetForRun(int32 MemberCount)
{
	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();

	Inventory.Reset();
	Inventory.SetNum(FMath::Max(Settings->PartInventoryCapacity, 1));

	Loadouts.Reset();
	Loadouts.SetNum(FMath::Max(MemberCount, 0));

	for ( FYSMemberLoadout& Loadout : Loadouts )
	{
		Loadout.Slots.SetNum(Settings->PartSlotLayout.Num());
	}

	OnPartsChanged.Broadcast();
}

FYSPartSaveState UYSPartSubsystem::CaptureState() const
{
	FYSPartSaveState State;
	State.Inventory = Inventory;
	State.Loadouts = Loadouts;
	return State;
}

void UYSPartSubsystem::RestoreState(const FYSPartSaveState& State, int32 MemberCount)
{
	// 저장한 뒤 칸 배치나 인벤토리 칸 수를 바꿨을 수 있다. 지금 모양으로 비우고 맞는 자리만 옮긴다.
	ResetForRun(MemberCount);

	TArray<FName> Homeless;

	for ( int32 Index = 0; Index < State.Inventory.Num(); ++Index )
	{
		const FYSPartItem& Saved = State.Inventory[Index];

		if ( Saved.IsEmpty() || FindDefinition(Saved.PartRow) == nullptr )
		{
			continue;
		}

		if ( Inventory.IsValidIndex(Index) )
		{
			Inventory[Index] = Saved;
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
	// 이어 하는 중이라 저장 알림(OnPartsEdited)은 내지 않는다.
	for ( const FName& Row : Homeless )
	{
		UE_CLOG(PlaceInInventory(Row) == false, LogTemp, Warning, TEXT("[Part] 이어 하기 — %s 이 들어갈 칸이 없어 버렸다."), *Row.ToString());
	}

	OnPartsChanged.Broadcast();
}

bool UYSPartSubsystem::AddToInventory(FName PartRow)
{
	if ( PlaceInInventory(PartRow) == false )
	{
		return false;
	}

	NotifyEdited();
	return true;
}

bool UYSPartSubsystem::PlaceInInventory(FName PartRow)
{
	if ( FindDefinition(PartRow) == nullptr )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Part] 파츠 표에 %s 행이 없어 넣지 않았다."), *PartRow.ToString());
		return false;
	}

	FYSPartItem* Empty = Inventory.FindByPredicate([](const FYSPartItem& Item) { return Item.IsEmpty(); });

	if ( Empty == nullptr )
	{
		return false;
	}

	Empty->PartRow = PartRow;
	return true;
}

void UYSPartSubsystem::NotifyEdited()
{
	OnPartsChanged.Broadcast();
	OnPartsEdited.Broadcast();
}

bool UYSPartSubsystem::MovePart(const FYSPartLocation& From, const FYSPartLocation& To)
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

bool UYSPartSubsystem::CanMove(const FYSPartLocation& From, const FYSPartLocation& To) const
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

FYSPartLocation UYSPartSubsystem::FindQuickTarget(const FYSPartLocation& From, int32 Member) const
{
	const FYSPartItem* Item = GetItem(From);

	if ( Item == nullptr || Item->IsEmpty() )
	{
		return FYSPartLocation();
	}

	if ( From.IsInventory() == false )
	{
		const int32 Empty = Inventory.IndexOfByPredicate([](const FYSPartItem& Slot) { return Slot.IsEmpty(); });
		return Empty == INDEX_NONE ? FYSPartLocation() : FYSPartLocation(INDEX_NONE, Empty);
	}

	return FindMemberSlot(From, Member);
}

FYSPartLocation UYSPartSubsystem::FindMemberSlot(const FYSPartLocation& From, int32 Member) const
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

bool UYSPartSubsystem::DiscardPart(const FYSPartLocation& At)
{
	FName Discarded;
	return TakePart(At, Discarded);
}

bool UYSPartSubsystem::TakePart(const FYSPartLocation& At, FName& OutPartRow)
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

int32 UYSPartSubsystem::GetFreeInventorySlotCount() const
{
	return Algo::CountIf(Inventory, [](const FYSPartItem& Item) { return Item.IsEmpty(); });
}

int32 FYSPartDefinition::Collect(UGameInstance& GameInstance, FName Row, int32 Amount) const
{
	UYSPartSubsystem* Parts = GameInstance.GetSubsystem<UYSPartSubsystem>();
	int32 Collected = 0;

	// 한 개씩 넣는다. 칸이 다 차면 멈추고 남은 수는 대상에 남는다.
	while ( Parts && Collected < Amount && Parts->AddToInventory(Row) )
	{
		++Collected;
	}

	return Collected;
}

bool FYSPartDefinition::IsLootCandidate(const FYSLootContext& Context, FName Row) const
{
	return OwnerCharacter.IsNone() || Context.SquadCharacters.Contains(OwnerCharacter);
}

void UYSPartSubsystem::GetMemberEffects(int32 Member, TArray<TSubclassOf<UGameplayEffect>>& OutEffects) const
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

bool UYSPartSubsystem::CanPlace(const FYSPartItem& Item, const FYSPartLocation& At) const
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

	return Definition && Layout.IsValidIndex(At.Index) && Layout[At.Index] == Definition->SlotKind;
}

const FYSPartItem* UYSPartSubsystem::GetItem(const FYSPartLocation& At) const
{
	if ( At.IsInventory() )
	{
		return Inventory.IsValidIndex(At.Index) ? &Inventory[At.Index] : nullptr;
	}

	if ( Loadouts.IsValidIndex(At.Member) == false || Loadouts[At.Member].Slots.IsValidIndex(At.Index) == false )
	{
		return nullptr;
	}

	return &Loadouts[At.Member].Slots[At.Index];
}

FYSPartItem* UYSPartSubsystem::GetMutableItem(const FYSPartLocation& At)
{
	return const_cast<FYSPartItem*>(GetItem(At));
}

const FYSPartDefinition* UYSPartSubsystem::FindDefinition(FName PartRow) const
{
	const UDataTable* Table = GetDefault<UYSDeveloperSettings>()->GetPartTable();

	if ( Table == nullptr || PartRow.IsNone() )
	{
		return nullptr;
	}

	return Table->FindRow<FYSPartDefinition>(PartRow, TEXT("Part"), false);
}
