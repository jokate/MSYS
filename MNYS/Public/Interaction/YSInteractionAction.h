// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "YSInteractionAction.generated.h"

class AYSPlayerController;

/** 상호작용 대상이 눌렸을 때 하는 일. 새 상호작용은 이 구조체를 하나 더 만든다. */
USTRUCT()
struct MNYS_API FYSInteractionAction
{
	GENERATED_BODY()

public :
	virtual ~FYSInteractionAction() = default;
	virtual void Execute(AYSPlayerController& Controller, AActor* Target) const {}

	/** 누르면 할 일이 상태에 따라 바뀌는 행동은 덮어써 지금 상태의 안내를 고른다. */
	virtual FText GetPrompt(const AYSPlayerController& Controller, const FText& Prompt) const { return Prompt; }
};

/** 본부에서 고른 편성으로 런을 시작한다. */
USTRUCT(meta = (DisplayName = "출격"))
struct MNYS_API FYSInteractionAction_Sortie : public FYSInteractionAction
{
	GENERATED_BODY()

public :
	virtual void Execute(AYSPlayerController& Controller, AActor* Target) const override;
};

/** 대원 한 명을 출격 편성에 넣거나 뺀다. */
USTRUCT(meta = (DisplayName = "편성 넣기 · 빼기"))
struct MNYS_API FYSInteractionAction_ToggleRosterMember : public FYSInteractionAction
{
	GENERATED_BODY()

public :
	virtual void Execute(AYSPlayerController& Controller, AActor* Target) const override;
	virtual FText GetPrompt(const AYSPlayerController& Controller, const FText& Prompt) const override;

	UPROPERTY(EditAnywhere, Category = "YS | Interaction", meta = (DisplayName = "캐릭터 표 행"))
	FName CharacterRow;

	// 대상의 프롬프트는 넣을 때 안내로 쓰고, 이미 편성에 있으면 이 글을 띄운다.
	UPROPERTY(EditAnywhere, Category = "YS | Interaction", meta = (DisplayName = "편성에 있을 때 프롬프트"))
	FText RemovePrompt;
};
