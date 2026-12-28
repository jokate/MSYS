#pragma once

#include "CoreMinimal.h"
#include "Parts/YSCraftTypes.h"
#include "Parts/YSPartTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "YSCraftSubsystem.generated.h"

class UYSInventorySubsystem;
struct FYSRunReceipt;

/**
 * 분해 · 제작 · 귀환 환산 규칙을 맡는다. 가진 것은 갖지 않는다.
 * 넣고 빼는 일은 모두 인벤토리에 맡긴다. 인벤토리는 이 서브시스템을 모른다.
 */
UCLASS()
class MNYS_API UYSCraftSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public :
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** 해금한 레시피(처음부터 열린 해금 포함) · 이번 런에서 주운 레시피. */
	bool IsRecipeKnown(FName RecipeRow) const;

	/** 아는 레시피를 레시피 표 순서로. */
	void GetKnownRecipes(TArray<FName>& OutRecipes) const;

	/** At 의 파츠를 분해하면 받는 재료. 빈 칸이면 nullptr. 받는 재료가 없는 파츠면 빈 배열. */
	const TArray<FYSMaterialAmount>* GetDismantleYield(const FYSPartLocation& At) const;

	/** 확인 없이 바로 분해한다 (Design 03). 낀 파츠도 분해한다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Craft")
	bool Dismantle(const FYSPartLocation& At);

	EYSCraftBlock GetCraftBlock(FName RecipeRow) const;

	/** 재료를 내고 파츠를 인벤토리에 넣는다. 막혔으면 아무것도 바꾸지 않고 false. */
	UFUNCTION(BlueprintCallable, Category = "YS | Craft")
	bool Craft(FName RecipeRow);

	/**
	 * 런이 끝날 때 영수증을 채운다. 남은 재료와 이미 연 레시피는 재화로 바꾸고, 새 레시피는 해금할 목록에 넣는다.
	 * 환산 규칙은 이 함수 한 곳에 있다. 값은 재료 표 · 레시피 표 행에 있다.
	 */
	void FillReturnReceipt(FYSRunReceipt& Receipt) const;

private :
	UYSInventorySubsystem* GetInventory() const;
};
