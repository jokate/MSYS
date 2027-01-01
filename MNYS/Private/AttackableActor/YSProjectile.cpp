// Fill out your copyright notice in the Description page of Project Settings.


#include "AttackableActor/YSProjectile.h"

#include "GameFramework/ProjectileMovementComponent.h"
#include "Library/YSBlueprintFunctionLibrary.h"
#include "Particles/ParticleSystemComponent.h"

AYSProjectile::AYSProjectile()
{
	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>("ProjectileMovement");
}

void AYSProjectile::SetPoolActive(bool bActive)
{
	SetLifeSpan(0.f);

	if ( bActive )
	{
		// 수명은 첫 스폰 때만 걸리고 SetLifeSpan 이 InitialLifeSpan 을 덮어쓰므로, 나올 때마다 클래스 기본값으로 다시 건다.
		SetLifeSpan(GetDefault<AYSProjectile>(GetClass())->InitialLifeSpan);
		ResetFlight();
	}
	else
	{
		// 켜 둔 채 숨기면 다음에 나올 때 꼬리가 옛 자리에서 새 자리까지 이어진다.
		TInlineComponentArray<UFXSystemComponent*> Effects(this);

		for ( UFXSystemComponent* Effect : Effects )
		{
			Effect->Deactivate();
		}
	}

	Super::SetPoolActive(bActive);
}

void AYSProjectile::LifeSpanExpired()
{
	// 엔진 기본은 액터를 지운다. 빗나간 탄도 풀로 돌려보낸다.
	ReturnToPoolAfter(0.f);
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

	if ( Default->bInitialVelocityInLocalSpace )
	{
		LocalVelocity = GetActorRotation().RotateVector(LocalVelocity);
	}

	ProjectileMovement->Velocity = LocalVelocity;

	if ( ProjectileMovement->bIsHomingProjectile )
	{
		const AActor* Target = TargetActor.IsValid() ? TargetActor.Get() : UYSBlueprintFunctionLibrary::FindCurrentTarget(InstigatorActor.Get());
		ProjectileMovement->HomingTargetComponent = IsValid(Target) ? Target->GetRootComponent() : nullptr;
	}

	// 돌아갈 때 꺼 둔 이펙트를 처음부터 튼다.
	TInlineComponentArray<UFXSystemComponent*> Effects(this);

	for ( UFXSystemComponent* Effect : Effects )
	{
		Effect->Activate(true);
	}
}
