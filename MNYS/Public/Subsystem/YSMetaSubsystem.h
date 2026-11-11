// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "YSMetaSubsystem.generated.h"

enum class EYSUnlockCondition : uint8;

/** 런이 끝나도 남는 값. 허브의 스테이지 사건을 듣고 해금 표와 대조해 연다. */
UCLASS()
class MNYS_API UYSMetaSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public :
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintPure, Category = "YS | Meta")
	bool IsUnlocked(FName UnlockId) const { return Unlocked.Contains(UnlockId); }

	/** 크루가 열렸으면 편성 인원 상한, 아니면 크루 전 상한. */
	int32 GetSortieRosterLimit() const;

private :
	void HandleStageCleared(FName StageRow);
	void HandleMidBossDefeated(FName StageRow);
	void UnlockMatching(EYSUnlockCondition Condition, FName StageRow);
	void Unlock(FName UnlockId);

	// 세이브 형식이 정해지면 여기서 쓴다. 지금은 게임 인스턴스 동안만 남는다.
	void Save() const {}

	UPROPERTY()
	TSet<FName> Unlocked;

	FDelegateHandle StageClearedHandle;
	FDelegateHandle MidBossDefeatedHandle;
};
