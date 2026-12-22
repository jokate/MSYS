// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "YSCharacterBase.h"
#include "Engine/DataTable.h"
#include "General/YSEnum.h"
#include "YSMonster.generated.h"

class UYSPhaseChangeComponent;
class UYSGroggyComponent;
class UYSGroggyProfile;
struct FYSMonsterSpecies;

UCLASS()
class MNYS_API AYSMonster : public AYSCharacterBase
{
	GENERATED_BODY()

public:
	AYSMonster(const FObjectInitializer& ObjectInitializer);

protected:
	virtual void BeginPlay() override;

	// 그로기 게이지는 경직 등급 2 적에게만 둔다.
	virtual void PostInitializeComponents() override;

public:
	virtual void Tick(float DeltaTime) override;

	virtual float GetDefeatHpRatio() const override { return DefeatHpRatio; }

	virtual void HandleDeath() override;

public : 
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | PhaseChange")
	TObjectPtr<UYSPhaseChangeComponent> PhaseChangeComponent;

	// 고르면 아래 경직 등급 · 그로기 프로필과 수치를 이 행이 정하고 레벨 HP 배율은 곱하지 않는다. 비우면 BP 값을 쓴다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Combat", meta = (DisplayName = "종 행", RowType = "/Script/MNYS.YSMonsterSpecies"))
	FDataTableRowHandle SpeciesRow;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Combat", meta = (DisplayName = "경직 등급"))
	EYSStaggerGrade StaggerGrade = EYSStaggerGrade::Soft;

	// 경직 등급 2 에서만 쓴다. 비우면 YS Developer Settings 의 기본 그로기 규칙.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Combat", meta = (DisplayName = "그로기 프로필"))
	TObjectPtr<UYSGroggyProfile> GroggyProfile;

	// 연출 패배 보스용. 0 이면 HP 0 에서 처치.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Combat", meta = (DisplayName = "패배 HP 비율", ClampMin = "0.0", ClampMax = "1.0"))
	float DefeatHpRatio = 0.f;

	// 경직 등급 2 일 때만 PostInitializeComponents 에서 만든다.
	UPROPERTY(Transient, BlueprintReadOnly, Category = "YS | Combat")
	TObjectPtr<UYSGroggyComponent> GroggyComponent;

	// 처치하면 필드 대원이 다 받고 후방 대원은 나눠 받는다. 종 행을 고르면 행 값을 쓴다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Growth", meta = (DisplayName = "경험치", ClampMin = "0"))
	int32 Experience = 10;

	const FYSMonsterSpecies* FindSpecies() const;

private :
	void ApplySpeciesStats(const FYSMonsterSpecies& Species);
	void LogStats() const;
};
