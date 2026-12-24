// Fill out your copyright notice in the Description page of Project Settings.


#include "AttackableActor/YSExplosive.h"

#include "Character/Components/YSCombatTargetComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"

AYSExplosive::AYSExplosive()
{
	// 투사체 이동은 루트가 충돌체일 때만 바닥을 안다.
	Collision = CreateDefaultSubobject<USphereComponent>("Collision");
	Collision->InitSphereRadius(12.f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Collision->SetGenerateOverlapEvents(false);
	SetRootComponent(Collision);
	SceneRoot->SetupAttachment(Collision);

	RootMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>("ProjectileMovement");
	ProjectileMovement->bAutoActivate = false;
	ProjectileMovement->bShouldBounce = true;
	ProjectileMovement->Bounciness = 0.3f;
	ProjectileMovement->ProjectileGravityScale = 3.f;
	ProjectileMovement->OnProjectileBounce.AddDynamic(this, &AYSExplosive::OnBounced);
	ProjectileMovement->OnProjectileStop.AddDynamic(this, &AYSExplosive::OnLanded);

	// 바닥에 닿지 못하면 이 시간 뒤 사라진다.
	DestroyDelay = 5.f;
}

void AYSExplosive::OnActivate_Implementation()
{
	// 스폰은 바닥에 닿은 뒤라 스포너의 즉시 스폰을 건너뛴다.
	AYSAttackableBase::OnActivate_Implementation();
	Launch(CalculateLandingPoint());
}

FVector AYSExplosive::CalculateLandingPoint() const
{
	const AActor* Thrower = InstigatorActor.Get();
	const UYSCombatTargetComponent* CombatTarget = IsValid(Thrower) ? UYSCombatTargetComponent::Get(Thrower) : nullptr;
	const AActor* Target = IsValid(CombatTarget) ? CombatTarget->GetCurrentTarget() : nullptr;
	const AActor* Ground = IsValid(Target) ? Target : Thrower;

	const FVector Start = GetActorLocation();
	const float Distance = IsValid(Target) ? FMath::Min(FVector::Dist2D(Start, Target->GetActorLocation()), MaxRange) : DefaultRange;

	// 방향은 스폰 회전을 따른다. 여러 개를 벌려 던질 때 각자 제 방향으로 간다.
	FVector LandingPoint = Start + GetActorForwardVector().GetSafeNormal2D() * Distance;

	if ( IsValid(Ground) )
	{
		LandingPoint.Z = Ground->GetActorLocation().Z - Ground->GetSimpleCollisionHalfHeight();
	}

	return LandingPoint;
}

void AYSExplosive::Launch(const FVector& LandingPoint)
{
	// 멈출 때 이동 컴포넌트가 대상을 놓는다. 풀에서 다시 나오면 다시 쥐여 준다.
	ProjectileMovement->SetUpdatedComponent(Collision);

	const FVector Gravity = FVector::UpVector * ProjectileMovement->GetGravityZ();
	ProjectileMovement->Velocity = ( LandingPoint - GetActorLocation() ) / FlightTime - Gravity * ( FlightTime * 0.5f );
	ProjectileMovement->Activate(true);
}

void AYSExplosive::OnBounced(const FHitResult& ImpactResult, const FVector& ImpactVelocity)
{
	const bool bFloor = ImpactResult.ImpactNormal.Z > 0.7f;

	if ( bFloor )
	{
		// 속도가 없으면 엔진이 바로 멈추고 OnProjectileStop 을 부른다.
		ProjectileMovement->Velocity = FVector::ZeroVector;
	}
}

void AYSExplosive::OnLanded(const FHitResult& ImpactResult)
{
	TrySpawnActor();
}
