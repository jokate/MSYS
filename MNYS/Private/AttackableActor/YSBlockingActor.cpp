// Fill out your copyright notice in the Description page of Project Settings.


#include "AttackableActor/YSBlockingActor.h"

#include "Components/StaticMeshComponent.h"

AYSBlockingActor::AYSBlockingActor()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	SetRootComponent(Mesh);
}

bool AYSBlockingActor::BlocksFrom(const FVector& From) const
{
	const AActor* Parent = GetAttachParentActor();
	const FVector Center = IsValid(Parent) ? Parent->GetActorLocation() : GetActorLocation();
	const FVector ToSource = (From - Center).GetSafeNormal2D();

	if ( ToSource.IsNearlyZero() )
	{
		return false;
	}

	const float HalfAngleCos = FMath::Cos(FMath::DegreesToRadians(BlockAngle * 0.5f));
	return FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(), ToSource) >= HalfAngleCos;
}

AYSBlockingActor* AYSBlockingActor::FindBlocker(const AActor* Target, const FVector& From)
{
	if ( IsValid(Target) == false )
	{
		return nullptr;
	}

	TArray<AActor*> Attached;
	Target->GetAttachedActors(Attached);

	for ( AActor* Actor : Attached )
	{
		AYSBlockingActor* Blocker = Cast<AYSBlockingActor>(Actor);

		if ( IsValid(Blocker) && Blocker->BlocksFrom(From) )
		{
			return Blocker;
		}
	}

	return nullptr;
}
