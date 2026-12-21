#pragma once

#include "CoreMinimal.h"
#include "Parts/YSItemTypes.h"
#include "YSCraftTypes.generated.h"

/** 재료 표의 행. 행 이름이 재료 ID 다. 재료 종류를 늘리는 일은 이 표에서 끝난다. 이름 · 아이콘은 부모가 갖는다. */
USTRUCT(BlueprintType)
struct MNYS_API FYSMaterialDefinition : public FYSItemDefinition
{
	GENERATED_BODY()

public :
	/** 제작 서브시스템의 재료에 더한다. 칸을 쓰지 않아 다 받는다. */
	virtual int32 Collect(UGameInstance& GameInstance, FName Row, int32 Amount) const override;

	// 귀환 · 런 클리어 때 남은 재료 한 개가 영수증 재화 몇이 되나. 임시 값이다 (09_ECONOMY §0.3-3 미결).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Craft", meta = (DisplayName = "귀환 환산 재화 (개당)", ClampMin = "0"))
	int32 ReturnCurrency = 1;
};

/** 재료 한 종과 수. 분해로 받는 것 · 레시피가 받는 것 · 저장에 같이 쓴다. */
USTRUCT(BlueprintType)
struct MNYS_API FYSMaterialAmount
{
	GENERATED_BODY()

public :
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Craft", meta = (DisplayName = "재료 표 행"))
	FName Material;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Craft", meta = (DisplayName = "수", ClampMin = "1"))
	int32 Amount = 1;
};

/** 레시피 표의 행. 행 이름이 레시피 ID 이자 해금 ID 다. 「Recipe_」 로 시작한다. 본부에서 사게 하려면 해금 표에도 같은 이름의 행을 둔다. */
USTRUCT(BlueprintType)
struct MNYS_API FYSRecipeDefinition : public FYSItemDefinition
{
	GENERATED_BODY()

public :
	/** 이번 런의 주운 레시피에 Amount 번 적는다. 칸을 쓰지 않아 다 받는다. */
	virtual int32 Collect(UGameInstance& GameInstance, FName Row, int32 Amount) const override;

	// 고정 수치 파츠 한 종이다 (GEMINI Q21).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Craft", meta = (DisplayName = "만드는 파츠 행"))
	FName ResultPart;

	// 여러 종류를 여러 개 받는다. 같은 재료를 두 줄에 적지 않는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Craft", meta = (DisplayName = "재료"))
	TArray<FYSMaterialAmount> Costs;

	// 이미 연 레시피를 주워 귀환하면 영수증 재화 몇이 되나. 임시 값이다 (09_ECONOMY §0.3-6 미결).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Craft", meta = (DisplayName = "중복 환산 재화", ClampMin = "0"))
	int32 DuplicateReturnCurrency = 5;
};

/** 제작이 막힌 까닭. 화면이 안내 글과 겉모습을 고른다. */
UENUM(BlueprintType)
enum class EYSCraftBlock : uint8
{
	None,
	InvalidRecipe,
	UnknownRecipe,
	NotEnoughMaterial,
	InventoryFull,
};

/** 런 저장에 넣는 제작 상태. */
USTRUCT()
struct MNYS_API FYSCraftSaveState
{
	GENERATED_BODY()

public :
	UPROPERTY()
	TArray<FYSMaterialAmount> Materials;

	// 이번 런에서 주운 레시피. 같은 레시피를 두 번 주우면 두 번 적는다.
	UPROPERTY()
	TArray<FName> RunRecipes;
};
