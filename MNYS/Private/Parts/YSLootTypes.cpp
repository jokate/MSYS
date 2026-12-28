#include "Parts/YSLootTypes.h"

#include "Engine/GameInstance.h"
#include "Parts/YSCraftSubsystem.h"
#include "Subsystem/YSRunSubsystem.h"
#include "YSDeveloperSettings.h"

namespace YSLoot
{
	struct FCandidate
	{
		FName Row;
		float Weight = 0.f;
		TOptional<EYSPartGrade> Grade;
	};

	/** 비중이 모두 0 이면 INDEX_NONE. */
	int32 PickWeighted(const TArray<float>& Weights, FRandomStream& Stream)
	{
		float Total = 0.f;

		for ( const float Weight : Weights )
		{
			Total += Weight;
		}

		float Point = Stream.FRand() * Total;
		int32 Picked = INDEX_NONE;

		for ( int32 Index = 0; Index < Weights.Num(); ++Index )
		{
			if ( Weights[Index] <= 0.f )
			{
				continue;
			}

			Picked = Index;

			if ( Point < Weights[Index] )
			{
				break;
			}

			Point -= Weights[Index];
		}

		return Picked;
	}

	TArray<FCandidate> GatherCandidates(const FYSLootRoll& Roll, const FYSLootContext& Context)
	{
		TArray<FCandidate> Candidates;
		const UDataTable* Table = Roll.ItemTable;

		if ( IsValid(Table) == false || Table->GetRowStruct() == nullptr || Table->GetRowStruct()->IsChildOf(FYSItemDefinition::StaticStruct()) == false )
		{
			UE_LOG(LogTemp, Warning, TEXT("[Loot] 아이템 표가 비었거나 행 구조가 FYSItemDefinition 을 잇지 않아 그 줄을 건너뛰었다."));
			return Candidates;
		}

		for ( const TPair<FName, uint8*>& Pair : Table->GetRowMap() )
		{
			const FYSItemDefinition* Definition = reinterpret_cast<const FYSItemDefinition*>(Pair.Value);
			const TOptional<EYSPartGrade> Grade = Definition->GetLootGrade();
			const bool bGradeOpen = Roll.GradeWeights.IsEmpty() || (Grade.IsSet() && Roll.GradeWeights.FindRef(Grade.GetValue()) > 0.f);

			const bool bPriced = Context.bForSale == false || Definition->ShopPrice > 0;

			if ( Definition->LootWeight > 0.f && bGradeOpen && bPriced && Definition->IsLootCandidate(Context, Pair.Key) )
			{
				Candidates.Add({ Pair.Key, Definition->LootWeight, Grade });
			}
		}

		if ( Candidates.IsEmpty() )
		{
			UE_LOG(LogTemp, Warning, TEXT("[Loot] %s 에 뽑을 수 있는 행이 없어 그 줄을 건너뛰었다."), *Table->GetName());
		}

		return Candidates;
	}

	/** 등급을 먼저 고르고 그 등급 안에서 행을 고른다. 후보가 없는 등급의 몫은 남은 등급이 비율대로 나눠 갖는다. */
	int32 PickCandidate(const TArray<FCandidate>& Candidates, const TMap<EYSPartGrade, float>& GradeWeights, FRandomStream& Stream)
	{
		TOptional<EYSPartGrade> PickedGrade;

		if ( GradeWeights.IsEmpty() == false )
		{
			TArray<EYSPartGrade> Grades;
			TArray<float> Shares;

			for ( const FCandidate& Candidate : Candidates )
			{
				if ( Grades.Contains(Candidate.Grade.GetValue()) == false )
				{
					Grades.Add(Candidate.Grade.GetValue());
					Shares.Add(GradeWeights.FindRef(Candidate.Grade.GetValue()));
				}
			}

			PickedGrade = Grades[PickWeighted(Shares, Stream)];
		}

		TArray<float> Weights;

		for ( const FCandidate& Candidate : Candidates )
		{
			const bool bInGrade = PickedGrade.IsSet() == false || Candidate.Grade == PickedGrade;
			Weights.Add(bInGrade ? Candidate.Weight : 0.f);
		}

		return PickWeighted(Weights, Stream);
	}

	void AddOne(TArray<FYSItemStack>& Stacks, const UDataTable* Table, FName Row)
	{
		FYSItemStack* Found = Stacks.FindByPredicate([Table, Row](const FYSItemStack& Stack) { return Stack.Item.DataTable == Table && Stack.Item.RowName == Row; });

		if ( Found )
		{
			++Found->Amount;
			return;
		}

		FYSItemStack& Stack = Stacks.AddDefaulted_GetRef();
		Stack.Item.DataTable = Table;
		Stack.Item.RowName = Row;
	}

	/** 줍기가 행을 찾는 표인가. 새 아이템 종류의 표는 여기에도 적는다. */
	bool IsCollectable(const UDataTable* Table)
	{
		const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();
		return Table == Settings->GetPartTable() || Table == Settings->GetMaterialTable() || Table == Settings->GetRecipeTable() || Table == Settings->GetRunCurrencyTable();
	}
}

FYSLootContext YSItem::MakeLootContext(const UGameInstance& GameInstance, bool bForSale)
{
	FYSLootContext Context;
	Context.bForSale = bForSale;

	if ( const UYSRunSubsystem* Run = GameInstance.GetSubsystem<UYSRunSubsystem>() )
	{
		for ( const FYSRunMember& Member : Run->GetMembers() )
		{
			Context.SquadCharacters.Add(Member.CharacterRow);
		}
	}

	if ( const UYSCraftSubsystem* Craft = GameInstance.GetSubsystem<UYSCraftSubsystem>() )
	{
		Craft->GetKnownRecipes(Context.KnownRecipes);
	}

	return Context;
}

TArray<FYSItemStack> YSItem::RollLoot(const FYSLootDefinition& Loot, const FYSLootContext& Context, FRandomStream& Stream)
{
	TArray<FYSItemStack> Stacks;

	for ( const FYSLootRoll& Roll : Loot.Rolls )
	{
		if ( Stream.FRand() >= Roll.Chance )
		{
			continue;
		}

		TArray<YSLoot::FCandidate> Candidates = YSLoot::GatherCandidates(Roll, Context);
		const int32 Count = Stream.RandRange(Roll.Count.Min, Roll.Count.Max);

		for ( int32 Index = 0; Index < Count && Candidates.IsEmpty() == false; ++Index )
		{
			const int32 Picked = YSLoot::PickCandidate(Candidates, Roll.GradeWeights, Stream);
			YSLoot::AddOne(Stacks, Roll.ItemTable, Candidates[Picked].Row);

			if ( Roll.bAllowDuplicates == false )
			{
				Candidates.RemoveAt(Picked);
			}
		}
	}

	return Stacks;
}

TArray<FYSItemStack> YSItem::RollLootRow(const UGameInstance& GameInstance, FName LootRow)
{
	const UDataTable* Table = GetDefault<UYSDeveloperSettings>()->GetLootTable();
	const FYSLootDefinition* Loot = Table ? Table->FindRow<FYSLootDefinition>(LootRow, TEXT("RollLootRow"), false) : nullptr;

	if ( Loot == nullptr )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Loot] 뽑기 표가 없거나 %s 행이 없어 굴리지 못했다."), *LootRow.ToString());
		return {};
	}

	FRandomStream Stream(FMath::Rand());
	TArray<FYSItemStack> Stacks = RollLoot(*Loot, MakeLootContext(GameInstance, Loot->bForSale), Stream);

	Stacks.RemoveAll([LootRow](const FYSItemStack& Stack)
	{
		if ( YSLoot::IsCollectable(Stack.Item.DataTable) )
		{
			return false;
		}

		UE_LOG(LogTemp, Warning, TEXT("[Loot] %s 행의 %s 표는 개발자 설정의 아이템 표가 아니라 주울 수 없다. 그 줄을 뺐다."), *LootRow.ToString(), *GetNameSafe(Stack.Item.DataTable));
		return true;
	});

	return Stacks;
}
