// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Parts/YSItemTypes.h"
#include "YSInteractionAction.generated.h"

class AYSPlayerController;
class UGameplayEffect;
class UYSPopupWidget;

/**
 * 상호작용 대상이 눌렸을 때 하는 일. 새 상호작용은 이 구조체를 하나 더 만든다.
 * 대상마다 제 값을 갖는다. 남은 상태가 있는 행동은 Execute 에서 제 칸을 고친다.
 */
USTRUCT()
struct MNYS_API FYSInteractionAction
{
	GENERATED_BODY()

public :
	virtual ~FYSInteractionAction() = default;

	/** 했으면 true. true 일 때만 상호작용 컴포넌트가 「한 뒤 연출」을 튼다. */
	virtual bool Execute(AYSPlayerController& Controller, AActor* Target) { return false; }

	/** 누르면 할 일이 상태에 따라 바뀌는 행동은 덮어써 지금 상태의 안내를 고른다. */
	virtual FText GetPrompt(const AYSPlayerController& Controller, const FText& Prompt) const { return Prompt; }

};

/** 본부에서 고른 편성으로 런을 시작한다. */
USTRUCT(meta = (DisplayName = "출격"))
struct MNYS_API FYSInteractionAction_Sortie : public FYSInteractionAction
{
	GENERATED_BODY()

public :
	virtual bool Execute(AYSPlayerController& Controller, AActor* Target) override;
};

/** 본부에서 저장해 둔 런을 이어 한다. 저장한 런이 없으면 프롬프트를 띄우지 않는다. */
USTRUCT(meta = (DisplayName = "런 이어 하기"))
struct MNYS_API FYSInteractionAction_ResumeRun : public FYSInteractionAction
{
	GENERATED_BODY()

public :
	virtual bool Execute(AYSPlayerController& Controller, AActor* Target) override;
	virtual FText GetPrompt(const AYSPlayerController& Controller, const FText& Prompt) const override;
};

/** 대원 한 명을 출격 편성에 넣거나 뺀다. */
USTRUCT(meta = (DisplayName = "편성 넣기 · 빼기"))
struct MNYS_API FYSInteractionAction_ToggleRosterMember : public FYSInteractionAction
{
	GENERATED_BODY()

public :
	virtual bool Execute(AYSPlayerController& Controller, AActor* Target) override;
	virtual FText GetPrompt(const AYSPlayerController& Controller, const FText& Prompt) const override;

	UPROPERTY(EditAnywhere, Category = "YS | Interaction", meta = (DisplayName = "캐릭터 표 행"))
	FName CharacterRow;

	// 대상의 프롬프트는 넣을 때 안내로 쓰고, 이미 편성에 있으면 이 글을 띄운다.
	UPROPERTY(EditAnywhere, Category = "YS | Interaction", meta = (DisplayName = "편성에 있을 때 프롬프트"))
	FText RemovePrompt;
};

/** 보스를 깬 뒤 다음 스테이지로 간다. 선택 대기가 아니면 아무것도 하지 않는다. */
USTRUCT(meta = (DisplayName = "런 계속"))
struct MNYS_API FYSInteractionAction_ContinueRun : public FYSInteractionAction
{
	GENERATED_BODY()

public :
	virtual bool Execute(AYSPlayerController& Controller, AActor* Target) override;
	virtual FText GetPrompt(const AYSPlayerController& Controller, const FText& Prompt) const override;
};

/**
 * 대상에 든 아이템을 들어가는 만큼 받는다. 파츠 · 재료 · 레시피를 다 이것으로 줍는다.
 * 남은 줄은 이 칸에 남고, 다 받으면 대상을 치운다.
 */
USTRUCT(meta = (DisplayName = "아이템 줍기"))
struct MNYS_API FYSInteractionAction_PickUpItem : public FYSInteractionAction
{
	GENERATED_BODY()

public :
	virtual bool Execute(AYSPlayerController& Controller, AActor* Target) override;
	virtual FText GetPrompt(const AYSPlayerController& Controller, const FText& Prompt) const override;

	// 레벨에 놓은 값이 시작 값이다. 주울 때마다 줄어든다. 대상 하나가 여러 줄을 가질 수 있다(상자).
	UPROPERTY(EditAnywhere, Category = "YS | Interaction", meta = (DisplayName = "아이템"))
	TArray<FYSItemStack> Items;
};

/** 보스를 깬 뒤 본부로 귀환해 영수증을 확정한다. 선택 대기가 아니면 아무것도 하지 않는다. */
USTRUCT(meta = (DisplayName = "귀환"))
struct MNYS_API FYSInteractionAction_ReturnFromRun : public FYSInteractionAction
{
	GENERATED_BODY()

public :
	virtual bool Execute(AYSPlayerController& Controller, AActor* Target) override;
	virtual FText GetPrompt(const AYSPlayerController& Controller, const FText& Prompt) const override;
};

/** 본부에서 미정산 영수증을 재화로 바꾼다. */
USTRUCT(meta = (DisplayName = "정산"))
struct MNYS_API FYSInteractionAction_RequestSettlement : public FYSInteractionAction
{
	GENERATED_BODY()

public :
	virtual bool Execute(AYSPlayerController& Controller, AActor* Target) override;
};

/** 본부에서 재화로 해금 하나를 산다. */
USTRUCT(meta = (DisplayName = "해금 구매"))
struct MNYS_API FYSInteractionAction_PurchaseUnlock : public FYSInteractionAction
{
	GENERATED_BODY()

public :
	virtual bool Execute(AYSPlayerController& Controller, AActor* Target) override;

	UPROPERTY(EditAnywhere, Category = "YS | Interaction", meta = (DisplayName = "해금 표 행"))
	FName UnlockId;
};

/** 거점에서 런 동안의 효과를 받고 거점을 처리한다. 기초 체력 제단 같은 이벤트 거점이 쓴다. */
USTRUCT(meta = (DisplayName = "런 효과 받기"))
struct MNYS_API FYSInteractionAction_GrantRunEffect : public FYSInteractionAction
{
	GENERATED_BODY()

public :
	virtual bool Execute(AYSPlayerController& Controller, AActor* Target) override;

	// 무한 지속 GE. 런 동안 적어 두고 스테이지마다 새로 생기는 대원에게 다시 건다.
	UPROPERTY(EditAnywhere, Category = "YS | Interaction", meta = (DisplayName = "런 동안 효과"))
	TSoftClassPtr<UGameplayEffect> RunEffect;

	// 받는 순간 살아 있는 대원에게 한 번만 건다. 회복처럼 적어 둘 필요가 없는 효과다.
	UPROPERTY(EditAnywhere, Category = "YS | Interaction", meta = (DisplayName = "받는 순간 효과"))
	TSubclassOf<UGameplayEffect> InstantEffect;
};

/** 정화한 구역의 전리품을 들어가는 만큼 받는다. 전리품 상자에만 쓴다. */
USTRUCT(meta = (DisplayName = "구역 전리품 받기"))
struct MNYS_API FYSInteractionAction_CollectZoneLoot : public FYSInteractionAction
{
	GENERATED_BODY()

public :
	virtual bool Execute(AYSPlayerController& Controller, AActor* Target) override;
};

/** 팝업을 연다. 여는 조건은 팝업이 갖는다. */
USTRUCT(meta = (DisplayName = "팝업 열기"))
struct MNYS_API FYSInteractionAction_OpenPopup : public FYSInteractionAction
{
	GENERATED_BODY()

public :
	virtual bool Execute(AYSPlayerController& Controller, AActor* Target) override;

	UPROPERTY(EditAnywhere, Category = "YS | Interaction", meta = (DisplayName = "팝업"))
	TSubclassOf<UYSPopupWidget> PopupClass;
};
