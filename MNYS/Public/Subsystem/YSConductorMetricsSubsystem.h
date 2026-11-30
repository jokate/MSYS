// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "YSConductorMetricsSubsystem.generated.h"

/** 합 지표 CSV. 게임 인스턴스 하나(PIE 한 판)에 Saved/ConductorMetrics/<시각>[-PIE<창 번호>].csv 하나. 행은 모아 두었다가 월드가 끝날 때 한 번에 쓴다. 출시 빌드에서는 만들지 않는다. */
UCLASS()
class MNYS_API UYSConductorMetricsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public :
	static UYSConductorMetricsSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** InHeader 는 칸 이름 줄이다. 새 파일의 첫 줄에 쓴다. */
	void AddRow(const TCHAR* InHeader, FString&& Row);
	void Flush();

private :
	FString Path;
	FString Header;
	TArray<FString> PendingRows;
};
