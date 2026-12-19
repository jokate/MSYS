#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "YSPartTypes.generated.h"

class UGameplayEffect;
class UTexture2D;

/** 파츠가 들어가는 칸 종류. 대원 한 명의 칸 배치는 개발자 설정 PartSlotLayout 이 정한다. */
UENUM(BlueprintType)
enum class EYSPartSlotKind : uint8
{
	Head,
	Body,
	Legs,
	Feet,
	Weapon,
	WeaponPart,
	Ultimate,
};

/** 파츠 표의 행 하나. 같은 행을 여러 개 주울 수 있다. */
USTRUCT(BlueprintType)
struct MNYS_API FYSPartDefinition : public FTableRowBase
{
	GENERATED_BODY()

public :
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Part")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Part")
	TObjectPtr<UTexture2D> Icon;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Part", meta = (DisplayName = "칸 종류"))
	EYSPartSlotKind SlotKind = EYSPartSlotKind::Head;

	// 끼운 동안 거는 효과. 뺄 때 핸들로 지우므로 지속 시간이 무한이어야 한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Part", meta = (DisplayName = "장착 효과"))
	TSoftClassPtr<UGameplayEffect> Effect;
};

/** 파츠 한 개. 빈 칸이면 PartRow 가 None 이다. */
USTRUCT(BlueprintType)
struct MNYS_API FYSPartItem
{
	GENERATED_BODY()

public :
	UPROPERTY(BlueprintReadOnly, Category = "YS | Part")
	FName PartRow;

	bool IsEmpty() const { return PartRow.IsNone(); }
};

/** 대원 한 명이 낀 파츠. 칸 번호는 PartSlotLayout 번호와 같다. */
USTRUCT(BlueprintType)
struct MNYS_API FYSMemberLoadout
{
	GENERATED_BODY()

public :
	UPROPERTY(BlueprintReadOnly, Category = "YS | Part")
	TArray<FYSPartItem> Slots;
};

/** 파츠 한 개가 있는 자리. Member 가 INDEX_NONE 이면 인벤토리 칸이다. */
USTRUCT(BlueprintType)
struct MNYS_API FYSPartLocation
{
	GENERATED_BODY()

public :
	FYSPartLocation() = default;
	FYSPartLocation(int32 InMember, int32 InIndex) : Member(InMember), Index(InIndex) {}

	UPROPERTY(BlueprintReadWrite, Category = "YS | Part")
	int32 Member = INDEX_NONE;

	UPROPERTY(BlueprintReadWrite, Category = "YS | Part")
	int32 Index = INDEX_NONE;

	bool IsInventory() const { return Member == INDEX_NONE; }
	bool IsSet() const { return Index != INDEX_NONE; }
	bool operator==(const FYSPartLocation& Other) const { return Member == Other.Member && Index == Other.Index; }
};

/** 런 저장에 넣는 파츠 상태. */
USTRUCT()
struct MNYS_API FYSPartSaveState
{
	GENERATED_BODY()

public :
	UPROPERTY()
	TArray<FYSPartItem> Inventory;

	UPROPERTY()
	TArray<FYSMemberLoadout> Loadouts;
};
