// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "YSAttackSpawner.h"
#include "YSExplosive.generated.h"

class UProjectileMovementComponent;
class USphereComponent;

/** 포물선으로 날아가 바닥에 닿으면 스폰 설정을 돌린다. 폭발까지의 시간은 스폰 설정의 딜레이다. 나는 동안에는 판정이 없다. */
UCLASS()
class MNYS_API AYSExplosive : public AYSAttackSpawner
{
	GENERATED_BODY()

public:
	AYSExplosive();

	virtual bool CarriesHit() const override { return true; }

protected:
	virtual void OnActivate_Implementation() override;

private:
	UFUNCTION()
	void OnBounced(const FHitResult& ImpactResult, const FVector& ImpactVelocity);

	UFUNCTION()
	void OnLanded(const FHitResult& ImpactResult);

	FVector CalculateLandingPoint() const;
	void Launch(const FVector& LandingPoint);

protected:
	UPROPERTY(EditDefaultsOnly, Category = "YS | Explosive", meta = (DisplayName = "바닥 충돌체"))
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Explosive", meta = (DisplayName = "투사체 이동"))
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	// 거리와 상관없이 같은 시간에 떨어진다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Explosive", meta = (DisplayName = "떨어질 때까지 (초)", ClampMin = "0.1"))
	float FlightTime = 0.55f;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Explosive", meta = (DisplayName = "타겟이 없을 때 거리", ClampMin = "0"))
	float DefaultRange = 700.f;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Explosive", meta = (DisplayName = "최대 거리", ClampMin = "0"))
	float MaxRange = 1500.f;
};
