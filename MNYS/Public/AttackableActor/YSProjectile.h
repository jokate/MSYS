// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "YSDamagableActor.h"
#include "YSProjectile.generated.h"

class UProjectileMovementComponent;
struct FYSTraceConfig;
UCLASS()
class MNYS_API AYSProjectile : public AYSDamagableActor
{
	GENERATED_BODY()

public : 
	AYSProjectile();

	virtual void SetPoolActive(bool bActive) override;
	virtual void LifeSpanExpired() override;
	virtual bool CarriesHit() const override { return true; }

private :
	void ResetFlight();

protected : 
	UPROPERTY(EditDefaultsOnly)
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;
};
