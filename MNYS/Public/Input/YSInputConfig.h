// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Engine/DataAsset.h"
#include "InputTriggers.h"
#include "YSInputConfig.generated.h"

class UInputAction;
USTRUCT(BlueprintType)
struct FTaggedInputAction
{
	GENERATED_BODY()
 
public:
	UPROPERTY(EditDefaultsOnly)
	const UInputAction* InputAction = nullptr;
 
	UPROPERTY(EditDefaultsOnly, Meta = (Categories = "InputTag"))
	FGameplayTag InputTag;

	/** 누름으로 보낼 이벤트. Tap · Hold 트리거를 쓰는 IA 는 Triggered 로 둔다 (Hold 는 Is One Shot 을 켠다). */
	UPROPERTY(EditDefaultsOnly, Meta = (ValidEnumValues = "Started, Triggered"))
	ETriggerEvent PressEvent = ETriggerEvent::Started;
};

UCLASS()
class MNYS_API UYSInputConfig : public UDataAsset
{
	GENERATED_BODY()
public:
	const UInputAction* FindInputActionForTag(const FGameplayTag& InputTag) const;
 
public:
	// List of input actions used by the owner. These input actions are mapped to a gameplay tag and must be manually bound.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Meta = (TitleProperty = "InputAction"))
	TArray<FTaggedInputAction> TaggedInputActions;
};
