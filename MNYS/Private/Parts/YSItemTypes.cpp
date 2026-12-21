#include "Parts/YSItemTypes.h"

#include "Engine/GameInstance.h"

int32 YSItem::CollectStacks(UGameInstance& GameInstance, TArray<FYSItemStack>& Stacks)
{
	int32 Collected = 0;

	for ( FYSItemStack& Stack : Stacks )
	{
		const FYSItemDefinition* Definition = Stack.Item.GetRow<FYSItemDefinition>(TEXT("CollectStacks"));

		if ( Definition == nullptr )
		{
			UE_LOG(LogTemp, Warning, TEXT("[Item] %s 행을 찾지 못해 그 줄을 버렸다."), *Stack.Item.RowName.ToString());
			Stack.Amount = 0;
			continue;
		}

		const int32 Taken = Definition->Collect(GameInstance, Stack.Item.RowName, Stack.Amount);
		Stack.Amount -= Taken;
		Collected += Taken;
	}

	Stacks.RemoveAll([](const FYSItemStack& Stack) { return Stack.Amount <= 0; });
	return Collected;
}
