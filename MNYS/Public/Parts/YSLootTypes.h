#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Math/Interval.h"
#include "Parts/YSItemTypes.h"
#include "Parts/YSPartTypes.h"
#include "YSLootTypes.generated.h"

class UGameInstance;

/** 표 하나에서 뽑는 한 줄. */
USTRUCT(BlueprintType)
struct MNYS_API FYSLootRoll
{
	GENERATED_BODY()

public :
	// 개발자 설정의 파츠 · 재료 · 레시피 표 중 하나여야 한다. 줍기가 행 이름만 받아 그 표에서 다시 찾는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Loot", meta = (DisplayName = "아이템 표"))
	TObjectPtr<UDataTable> ItemTable;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Loot", meta = (DisplayName = "나올 확률", ClampMin = "0", ClampMax = "1"))
	float Chance = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Loot", meta = (DisplayName = "뽑는 횟수"))
	FInt32Interval Count = FInt32Interval(1, 1);

	// 비우면 등급을 보지 않는다. 적으면 여기 있는 등급만 나온다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Loot", meta = (DisplayName = "등급 비중"))
	TMap<EYSPartGrade, float> GradeWeights;

	// 끄면 이 줄에서 같은 행을 두 번 뽑지 않는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Loot", meta = (DisplayName = "중복 허용"))
	bool bAllowDuplicates = true;
};

/** 뽑기 표의 행. 줄마다 따로 굴린다. */
USTRUCT(BlueprintType)
struct MNYS_API FYSLootDefinition : public FTableRowBase
{
	GENERATED_BODY()

public :
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Loot", meta = (DisplayName = "뽑는 줄"))
	TArray<FYSLootRoll> Rolls;

	// 켜면 상점 가격이 있는 것만 나오고, 이미 아는 레시피는 나오지 않는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Loot", meta = (DisplayName = "상점 매물"))
	bool bForSale = false;
};

/** 후보를 거를 때 보는 런 상태. */
struct MNYS_API FYSLootContext
{
	// 출격 스쿼드의 캐릭터 표 행 이름.
	TArray<FName> SquadCharacters;

	TArray<FName> KnownRecipes;

	// 상점에 내놓을 것을 고르는 중이다.
	bool bForSale = false;
};

namespace YSItem
{
	/** 지금 런의 스쿼드와 아는 레시피로 채운다. */
	MNYS_API FYSLootContext MakeLootContext(const UGameInstance& GameInstance, bool bForSale);

	/** 같은 행은 한 줄로 합친다. 같은 Stream 상태면 같은 결과가 나온다. */
	MNYS_API TArray<FYSItemStack> RollLoot(const FYSLootDefinition& Loot, const FYSLootContext& Context, FRandomStream& Stream);

	/** 뽑기 표의 행을 지금 런의 스쿼드로 굴린다. 행이 없으면 빈 배열이다. */
	MNYS_API TArray<FYSItemStack> RollLootRow(const UGameInstance& GameInstance, FName LootRow);
}
