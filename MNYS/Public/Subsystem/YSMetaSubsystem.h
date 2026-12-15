// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "General/YSStruct.h"
#include "YSMetaSubsystem.generated.h"

enum class EYSRunResult : uint8;

/** 런이 끝나도 남는 값. 귀환하거나 런을 깨면 영수증을 미정산으로 두고, 정산을 요청하면 재화로 바꾼다. 본부에서 재화로 해금을 산다. */
UCLASS()
class MNYS_API UYSMetaSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public :
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintPure, Category = "YS | Meta")
	bool IsUnlocked(FName UnlockId) const { return Unlocked.Contains(UnlockId); }

	UFUNCTION(BlueprintPure, Category = "YS | Meta")
	int32 GetCurrency() const { return Currency; }

	/** 미정산 영수증을 재화로 바꾼다. 정산할 것이 없으면 false. */
	UFUNCTION(BlueprintCallable, Category = "YS | Meta")
	bool RequestSettlement();

	/** 해금 표 행의 가격만큼 재화를 내고 연다. 이미 열렸거나 행이 없거나 재화가 모자라면 false. */
	UFUNCTION(BlueprintCallable, Category = "YS | Meta")
	bool TryPurchaseUnlock(FName UnlockId);

private :
	void HandleRunEnded(EYSRunResult Result, const FYSRunReceipt& Receipt);
	void Unlock(FName UnlockId);
	void Load();
	void Save() const;

	UPROPERTY()
	TSet<FName> Unlocked;

	UPROPERTY()
	int32 Currency = 0;

	// 귀환이 여러 번 쌓여도 정산 전까지 하나로 더해 둔다.
	UPROPERTY()
	FYSRunReceipt PendingReceipt;

	FDelegateHandle RunEndedHandle;
};
