// Fill out your copyright notice in the Description page of Project Settings.


#include "AttackableActor/YSProjectile.h"

#include "GameFramework/ProjectileMovementComponent.h"
#include "Particles/ParticleSystemComponent.h"

AYSProjectile::AYSProjectile()
{
	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>("ProjectileMovement");
}

void AYSProjectile::SetPoolActive(bool bActive)
{
	// 수명은 첫 스폰 때 한 번만 걸린다. 풀에서 다시 나올 때마다 새로 걸지 않으면 날다가 사라진다.
	// SetLifeSpan 은 InitialLifeSpan 을 덮어쓰므로 클래스 기본값에서 읽는다.
	SetLifeSpan(bActive ? GetDefault<AYSProjectile>(GetClass())->InitialLifeSpan : 0.f);

	if ( bActive )
	{
		ResetFlight();
	}

	Super::SetPoolActive(bActive);
}

void AYSProjectile::ResetFlight()
{
	// 속도는 컴포넌트가 처음 켜질 때 월드 방향으로 굳는다. 다시 쏠 때는 원래 값을 지금 방향으로 돌려 넣는다.
	const UProjectileMovementComponent* Default = GetDefault<AYSProjectile>(GetClass())->ProjectileMovement;
	FVector LocalVelocity = Default->Velocity;

	if ( Default->InitialSpeed > 0.f )
	{
		LocalVelocity = LocalVelocity.GetSafeNormal() * Default->InitialSpeed;
	}

	ProjectileMovement->Velocity = Default->bInitialVelocityInLocalSpace ? GetActorRotation().RotateVector(LocalVelocity) : LocalVelocity;

	// 앞서 그리던 궤적이 새 자리까지 이어지지 않게 이펙트를 처음부터 튼다.
	TInlineComponentArray<UFXSystemComponent*> Effects(this);

	for ( UFXSystemComponent* Effect : Effects )
	{
		Effect->Activate(true);
	}
}
