#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Misc/Optional.h"
#include "YSItemTypes.generated.h"

class UGameInstance;
class UTexture2D;
struct FYSLootContext;
enum class EYSPartGrade : uint8;

/**
 * 주울 수 있는 것의 표 행. 파츠 · 재료 · 레시피 표의 행이 이것을 잇는다.
 * 행이 스스로 어디로 들어갈지 안다. 새 종류는 이 구조체를 잇는 행 하나를 만든다. 줍기는 고치지 않는다.
 */
USTRUCT(BlueprintType)
struct MNYS_API FYSItemDefinition : public FTableRowBase
{
	GENERATED_BODY()

public :
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Item")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Item")
	TObjectPtr<UTexture2D> Icon;

	// 같은 표 안에서 뽑힐 비중. 0 이면 뽑히지 않는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Item", meta = (DisplayName = "뽑기 가중치", ClampMin = "0"))
	float LootWeight = 1.f;

	// 한 개를 사는 데 드는 런 재화. 0 이면 상점에 나오지 않는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Item", meta = (DisplayName = "상점 가격", ClampMin = "0"))
	int32 ShopPrice = 0;

	/** Row 를 Amount 개까지 받고 받은 수를 돌려준다. 인벤토리 칸을 쓰는 종류만 Amount 보다 적게 받는다. */
	virtual int32 Collect(UGameInstance& GameInstance, FName Row, int32 Amount) const { return 0; }

	/** 한 개를 더 받을 자리가 있나. 인벤토리 칸을 쓰는 종류만 재정의한다. */
	virtual bool HasRoom(const UGameInstance& GameInstance) const { return true; }

	/** 이번 런에서 뽑혀도 되면 true. 종류마다 다른 조건은 재정의한 행이 정한다. */
	virtual bool IsLootCandidate(const FYSLootContext& Context, FName Row) const { return true; }

	/** 등급이 없는 종류는 비어 있다. */
	virtual TOptional<EYSPartGrade> GetLootGrade() const { return {}; }
};

/** 런 재화 표의 행. 런 안에서 줍고 상점에서 쓴다. 본부 재화와 다르다. 이름 · 아이콘은 첫 행의 것을 쓴다. */
USTRUCT(BlueprintType)
struct MNYS_API FYSRunCurrencyDefinition : public FYSItemDefinition
{
	GENERATED_BODY()

public :
	virtual int32 Collect(UGameInstance& GameInstance, FName Row, int32 Amount) const override;
};

/** 한 줄 = 아이템 하나와 수. 줍기 대상 하나가 여러 줄을 가질 수 있다. */
USTRUCT(BlueprintType)
struct MNYS_API FYSItemStack
{
	GENERATED_BODY()

public :
	// 파츠 · 재료 · 레시피 · 런 재화 표의 행. 표는 개발자 설정이 가리키는 표여야 받는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Item", meta = (DisplayName = "아이템", RowType = "/Script/MNYS.YSItemDefinition"))
	FDataTableRowHandle Item;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Item", meta = (DisplayName = "수", ClampMin = "1"))
	int32 Amount = 1;
};

namespace YSItem
{
	/**
	 * 줄 순서대로 들어가는 만큼 받는다. 다 받은 줄은 지우고, 덜 받은 줄은 남은 수로 줄인다.
	 * 표에 없는 행의 줄은 경고를 남기고 지운다. 받은 수의 합을 돌려준다.
	 */
	MNYS_API int32 CollectStacks(UGameInstance& GameInstance, TArray<FYSItemStack>& Stacks);
}
