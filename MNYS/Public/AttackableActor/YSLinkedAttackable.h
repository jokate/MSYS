// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AttackableActor/YSAttackableBase.h"
#include "YSLinkedAttackable.generated.h"

/** 낸 스킬이 끝나면 같이 사라지는 액터. 장판 표시처럼 스킬이 도는 동안에만 뜻이 있는 것은 이 클래스를 부모로 한다. */
UCLASS()
class MNYS_API AYSLinkedAttackable : public AYSAttackableBase
{
	GENERATED_BODY()

public:
	virtual void SetPoolActive(bool bActive) override;

private:
	void HandleOwnerEnded();

	FDelegateHandle OwnerEndedHandle;
};
