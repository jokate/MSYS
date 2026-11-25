// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystem/Conductor/YSConductorTypes.h"
#include "UObject/Object.h"
#include "YSConductorMetrics.generated.h"

/** 합 지표 CSV. 게임 인스턴스 하나(PIE 한 판)에 Saved/ConductorMetrics/<시각>.csv 하나. 첫 행이 생길 때 파일을 만든다. */
UCLASS()
class MNYS_API UYSConductorMetrics : public UObject
{
	GENERATED_BODY()

public :
	/** 반납 · 회수된 허락. 공격 박자만 행을 남긴다. */
	void RecordEnded(EYSConductorPermit Permit, const TArray<FYSConductorPermitHolder>& Ended, float Now) const;

	void RecordPlayerHit(const APawn* Attacker, const TCHAR* Cause, float Now) const;

private :
	void Append(const FString& Row) const;
};
