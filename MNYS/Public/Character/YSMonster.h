// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "YSCharacterBase.h"
#include "Engine/DataTable.h"
#include "General/YSEnum.h"
#include "YSMonster.generated.h"

class AYSTelegraphActor;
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
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// 그로기 게이지는 경직 등급 2 적에게만 둔다.
	virtual void PostInitializeComponents() override;

public:
	virtual void Tick(float DeltaTime) override;

	virtual float GetDefeatHpRatio() const override { return DefeatHpRatio; }

	virtual void HandleDeath() override;

	/** 전조와 디졸브를 거쳐 나타나게 한다. 스폰을 마무리하기 전에 부른다. 부르지 않으면 바로 나온다. */
	void PrepareAppear();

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

	/** 질의 주인(폰이나 컨트롤러)의 종이 스킬을 기다리는 거리. 종 행이 없으면 행 기본값. */
	static FFloatInterval GetWaitDistance(const UObject* Querier);

private :
	void ApplySpeciesStats(const FYSMonsterSpecies& Species);
	void LogStats() const;

	/** 숨은 채 바닥에 전조를 띄운다. */
	void BeginAppear();
	/** 모습을 드러낸다. 아직 맞지도 움직이지도 않는다. */
	void BeginDissolve();
	/** 콜리전을 켜고 AI 를 붙인 뒤 플레이어를 알려 준다. */
	void FinishAppear();
	void RunAppearStep(float Delay, void (AYSMonster::*Step)());

	bool bAppearing = false;
	FTimerHandle AppearTimer;
	TWeakObjectPtr<AYSTelegraphActor> AppearTelegraph;
};
