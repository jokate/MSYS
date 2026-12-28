// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/DataTable.h"
#include "Kismet/GameplayStatics.h"
#include "Subsystem/YSRunSaveData.h"
#include "YSDeveloperSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSRunSaveLootTest, "MNYS.Run.Save.Loot", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FYSRunSaveLootTest::RunTest(const FString& Parameters)
{
	const UDataTable* Materials = GetDefault<UYSDeveloperSettings>()->GetMaterialTable();

	if ( TestNotNull(TEXT("재료 표가 있다"), Materials) == false || TestTrue(TEXT("재료 표에 행이 있다"), Materials->GetRowNames().Num() > 0) == false )
	{
		return false;
	}

	UYSRunSaveData* Saved = NewObject<UYSRunSaveData>();
	FYSZoneState& Zone = Saved->ZoneStates.Add(3);
	Zone.bCleared = true;
	Zone.Loot.Location = FVector(100.f, 200.f, 300.f);

	FYSItemStack& Stack = Zone.Loot.Items.AddDefaulted_GetRef();
	Stack.Item.DataTable = Materials;
	Stack.Item.RowName = Materials->GetRowNames()[0];
	Stack.Amount = 4;

	FYSOutpostPlacement& Outpost = Saved->StagePlans.AddDefaulted_GetRef().Outposts.AddDefaulted_GetRef();
	Outpost.bCompleted = true;
	Outpost.Stock.Add(Stack);

	TArray<uint8> Bytes;
	TestTrue(TEXT("저장한다"), UGameplayStatics::SaveGameToMemory(Saved, Bytes));

	const UYSRunSaveData* Loaded = Cast<UYSRunSaveData>(UGameplayStatics::LoadGameFromMemory(Bytes));
	const FYSZoneState* LoadedZone = Loaded ? Loaded->ZoneStates.Find(3) : nullptr;

	if ( TestTrue(TEXT("구역과 전리품 한 줄을 되살린다"), LoadedZone != nullptr && LoadedZone->Loot.Items.Num() == 1) == false )
	{
		return false;
	}

	const FYSItemStack& LoadedStack = LoadedZone->Loot.Items[0];
	TestTrue(TEXT("아이템 표가 같다"), LoadedStack.Item.DataTable == Materials);
	TestEqual(TEXT("행이 같다"), LoadedStack.Item.RowName, Stack.Item.RowName);
	TestEqual(TEXT("수가 같다"), LoadedStack.Amount, 4);
	TestEqual(TEXT("상자 자리가 같다"), LoadedZone->Loot.Location, Zone.Loot.Location);

	if ( TestTrue(TEXT("거점 하나를 되살린다"), Loaded->StagePlans.Num() == 1 && Loaded->StagePlans[0].Outposts.Num() == 1) == false )
	{
		return false;
	}

	const FYSOutpostPlacement& LoadedOutpost = Loaded->StagePlans[0].Outposts[0];
	TestTrue(TEXT("처리한 거점에 매물이 남아 있다"), LoadedOutpost.bCompleted && LoadedOutpost.Stock.Num() == 1);
	TestTrue(TEXT("매물의 행이 같다"), LoadedOutpost.Stock.Num() == 1 && LoadedOutpost.Stock[0].Item == Stack.Item);
	return true;
}

#endif
