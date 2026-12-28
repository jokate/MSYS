#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/DataTable.h"
#include "Parts/YSLootTypes.h"

namespace YSLootTest
{
	constexpr int32 LootSeedCount = 500;

	UDataTable* MakePartTable()
	{
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = FYSPartDefinition::StaticStruct();

		const auto Add = [Table](FName Row, EYSPartGrade Grade, FName OwnerCharacter, float LootWeight)
		{
			FYSPartDefinition Part;
			Part.Grade = Grade;
			Part.OwnerCharacter = OwnerCharacter;
			Part.LootWeight = LootWeight;
			Table->AddRow(Row, Part);
		};

		Add(TEXT("CommonShared"), EYSPartGrade::Common, NAME_None, 1.f);
		Add(TEXT("RareInSquad"), EYSPartGrade::Rare, TEXT("InSquad"), 1.f);
		Add(TEXT("RareNotInSquad"), EYSPartGrade::Rare, TEXT("NotInSquad"), 1.f);
		Add(TEXT("CommonOff"), EYSPartGrade::Common, NAME_None, 0.f);
		return Table;
	}

	FYSLootDefinition MakeLoot(UDataTable* Table, int32 MinCount, int32 MaxCount)
	{
		FYSLootRoll Line;
		Line.ItemTable = Table;
		Line.Count = FInt32Interval(MinCount, MaxCount);

		FYSLootDefinition Loot;
		Loot.Rolls.Add(Line);
		return Loot;
	}

	TArray<FYSItemStack> Roll(const FYSLootDefinition& Loot, int32 Seed)
	{
		FYSLootContext Context;
		Context.SquadCharacters.Add(TEXT("InSquad"));
		FRandomStream Stream(Seed);
		return YSItem::RollLoot(Loot, Context, Stream);
	}

	int32 CountRow(const TArray<FYSItemStack>& Stacks, FName Row)
	{
		const FYSItemStack* Found = Stacks.FindByPredicate([Row](const FYSItemStack& Stack) { return Stack.Item.RowName == Row; });
		return Found ? Found->Amount : 0;
	}

	int32 CountAll(const TArray<FYSItemStack>& Stacks)
	{
		int32 Total = 0;

		for ( const FYSItemStack& Stack : Stacks )
		{
			Total += Stack.Amount;
		}

		return Total;
	}

	bool IsSame(const TArray<FYSItemStack>& A, const TArray<FYSItemStack>& B)
	{
		if ( A.Num() != B.Num() )
		{
			return false;
		}

		for ( int32 Index = 0; Index < A.Num(); ++Index )
		{
			if ( A[Index].Item != B[Index].Item || A[Index].Amount != B[Index].Amount )
			{
				return false;
			}
		}

		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSLootRollTest, "MNYS.Parts.Loot.Roll", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FYSLootRollTest::RunTest(const FString& Parameters)
{
	using namespace YSLootTest;

	UDataTable* Parts = MakePartTable();
	const FYSLootDefinition Basic = MakeLoot(Parts, 2, 4);

	FYSLootDefinition Never = Basic;
	Never.Rolls[0].Chance = 0.f;

	FYSLootDefinition Unique = MakeLoot(Parts, 5, 5);
	Unique.Rolls[0].bAllowDuplicates = false;

	FYSLootDefinition RareOnly = Basic;
	RareOnly.Rolls[0].GradeWeights.Add(EYSPartGrade::Rare, 1.f);

	FYSLootDefinition EmptyGrade = Basic;
	EmptyGrade.Rolls[0].GradeWeights.Add(EYSPartGrade::Common, 1.f);
	EmptyGrade.Rolls[0].GradeWeights.Add(EYSPartGrade::Legendary, 1.f);

	TSet<int32> Counts;
	int32 Different = 0;
	int32 Ineligible = 0;
	int32 Appeared = 0;
	int32 BadUnique = 0;
	int32 BadRare = 0;
	int32 BadEmptyGrade = 0;

	for ( int32 Seed = 0; Seed < LootSeedCount; ++Seed )
	{
		const TArray<FYSItemStack> Stacks = Roll(Basic, Seed);
		Counts.Add(CountAll(Stacks));
		Different += IsSame(Stacks, Roll(Basic, Seed)) == false;
		Ineligible += CountRow(Stacks, TEXT("RareNotInSquad")) + CountRow(Stacks, TEXT("CommonOff"));
		Appeared += Roll(Never, Seed).Num();

		const TArray<FYSItemStack> UniqueStacks = Roll(Unique, Seed);
		BadUnique += UniqueStacks.Num() != 2 || CountAll(UniqueStacks) != 2;

		const TArray<FYSItemStack> RareStacks = Roll(RareOnly, Seed);
		BadRare += RareStacks.IsEmpty() || CountRow(RareStacks, TEXT("RareInSquad")) != CountAll(RareStacks);

		const TArray<FYSItemStack> EmptyGradeStacks = Roll(EmptyGrade, Seed);
		const int32 EmptyGradeCount = CountAll(EmptyGradeStacks);
		BadEmptyGrade += EmptyGradeCount < 2 || CountRow(EmptyGradeStacks, TEXT("CommonShared")) != EmptyGradeCount;
	}

	TestEqual(TEXT("같은 시드는 같은 결과를 낸다"), Different, 0);
	TestTrue(TEXT("뽑는 횟수가 2, 3, 4 로만 갈린다"), Counts.Num() == 3 && Counts.Contains(2) && Counts.Contains(3) && Counts.Contains(4));
	TestEqual(TEXT("스쿼드에 없는 캐릭터의 파츠와 가중치 0 인 행은 나오지 않는다"), Ineligible, 0);
	TestEqual(TEXT("확률 0 이면 나오지 않는다"), Appeared, 0);
	TestEqual(TEXT("중복을 끄면 후보 수만큼만 하나씩 나온다"), BadUnique, 0);
	TestEqual(TEXT("비중을 적은 등급만 나온다"), BadRare, 0);
	TestEqual(TEXT("후보가 없는 등급의 몫은 남은 등급이 갖는다"), BadEmptyGrade, 0);

	AddExpectedError(TEXT("아이템 표가 비었거나"), EAutomationExpectedErrorFlags::Contains, 0);
	TestEqual(TEXT("아이템 표가 없는 줄은 건너뛴다"), Roll(MakeLoot(nullptr, 1, 1), 1).Num(), 0);
	return true;
}

#endif
