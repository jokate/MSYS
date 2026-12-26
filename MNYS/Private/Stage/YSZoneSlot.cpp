// Fill out your copyright notice in the Description page of Project Settings.


#include "Stage/YSZoneSlot.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "YSDeveloperSettings.h"

namespace
{
	constexpr int32 WallCount = 4;
	constexpr float WallThickness = 100.f;
	// 엔진 기본 큐브의 한 변(cm).
	constexpr float CubeSize = 100.f;
	// 자리 가운데와 네 모서리의 바닥 높이가 이보다 다르면 놓지 않는다(cm).
	constexpr float GroundTolerance = 20.f;
}

AYSZoneSlot::AYSZoneSlot()
{
	PrimaryActorTick.bCanEverTick = false;

	Bounds = CreateDefaultSubobject<UBoxComponent>(TEXT("Bounds"));
	Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bounds->SetBoxExtent(FVector(2000.f, 2000.f, 500.f));
	Bounds->SetHiddenInGame(true);
	RootComponent = Bounds;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));

	for ( int32 Index = 0; Index < WallCount; ++Index )
	{
		UStaticMeshComponent* Wall = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Wall%d"), Index));
		Wall->SetupAttachment(Bounds);
		Wall->SetStaticMesh(Cube.Object);
		Wall->SetVisibility(false);
		Wall->SetCastShadow(false);
		Wall->SetCanEverAffectNavigation(false);
		Wall->SetGenerateOverlapEvents(false);
		// 캐릭터만 막는다. 회피 중에는 캡슐이 Pawn 채널을 무시해 벽이 Pawn 이면 뚫린다. WorldStatic 이면 카메라와 투사체가 걸린다.
		Wall->SetCollisionObjectType(ECC_WorldDynamic);
		Wall->SetCollisionResponseToAllChannels(ECR_Ignore);
		Wall->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		Wall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Walls.Add(Wall);
	}
}

void AYSZoneSlot::BeginPlay()
{
	Super::BeginPlay();

	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();
	const FTransform& Transform = Bounds->GetComponentTransform();
	const FVector Extent = Bounds->GetScaledBoxExtent();

	if ( UMaterialInterface* Material = Settings->ZoneBoundaryMaterial.LoadSynchronous() )
	{
		WallMaterial = UMaterialInstanceDynamic::Create(Material, this);
		WallMaterial->SetScalarParameterValue(TEXT("BaseHeight"), GetActorLocation().Z);
		WallMaterial->SetScalarParameterValue(TEXT("WallHeight"), Settings->ZoneBoundaryHeight);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[Stage] 구역 경계 머티리얼이 비어 있어 자리 %d 의 벽이 보이지 않는다."), SlotIndex);
	}

	for ( int32 Index = 0; Index < Walls.Num(); ++Index )
	{
		// 앞 둘은 +X, +Y 면이고 뒤 둘은 -X, -Y 면이다.
		const int32 Axis = Index % 2;
		const int32 Side = 1 - Index / 2 * 2;

		// 바닥이 고르지 않아도 틈이 없게 상자 바닥부터 세운다. 모서리는 두 벽이 겹친다.
		FVector Center(0.f, 0.f, ( Settings->ZoneBoundaryHeight - Extent.Z ) * 0.5f);
		FVector Size(2.f * ( Extent.X + WallThickness ), 2.f * ( Extent.Y + WallThickness ), Settings->ZoneBoundaryHeight + Extent.Z);
		Center[Axis] = Side * ( Extent[Axis] + WallThickness * 0.5f );
		Size[Axis] = WallThickness;

		Walls[Index]->SetWorldTransform(FTransform(Transform.GetRotation(), Transform.TransformPositionNoScale(Center), Size / CubeSize));
		Walls[Index]->SetMaterial(0, WallMaterial);
	}
}

bool AYSZoneSlot::FitToGround(const UWorld& World, FVector& Location)
{
	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();
	const FVector Extent = GetDefault<AYSZoneSlot>()->Bounds->GetUnscaledBoxExtent() + FVector(WallThickness, WallThickness, 0.f);
	const FVector TraceOffset(0.f, 0.f, Settings->OutpostGroundTraceHeight);
	const FCollisionObjectQueryParams Terrain(ECC_WorldStatic);
	TOptional<float> Ground;

	for ( const FVector2D& Corner : { FVector2D(0.f, 0.f), FVector2D(1.f, 1.f), FVector2D(1.f, -1.f), FVector2D(-1.f, 1.f), FVector2D(-1.f, -1.f) } )
	{
		const FVector Point = Location + FVector(Corner.X * Extent.X, Corner.Y * Extent.Y, 0.f);
		FHitResult Hit;

		if ( World.LineTraceSingleByObjectType(Hit, Point + TraceOffset, Point - TraceOffset, Terrain) == false )
		{
			return false;
		}

		if ( Ground.IsSet() && FMath::Abs(Hit.ImpactPoint.Z - Ground.GetValue()) > GroundTolerance )
		{
			return false;
		}

		Ground = Ground.Get(Hit.ImpactPoint.Z);
	}

	const FVector Center(Location.X, Location.Y, Ground.GetValue() + GroundTolerance + Extent.Z);

	if ( World.OverlapAnyTestByObjectType(Center, FQuat::Identity, Terrain, FCollisionShape::MakeBox(Extent)) )
	{
		return false;
	}

	Location.Z = Ground.GetValue() + Settings->ZoneGroundOffset;
	return true;
}

void AYSZoneSlot::SetBoundaryState(EYSZoneBoundaryState NewState)
{
	if ( BoundaryState == NewState )
	{
		return;
	}

	BoundaryState = NewState;
	const bool bLocked = NewState == EYSZoneBoundaryState::Locked;
	const bool bVisible = NewState != EYSZoneBoundaryState::Hidden && WallMaterial != nullptr;

	for ( UStaticMeshComponent* Wall : Walls )
	{
		Wall->SetVisibility(bVisible);
		Wall->SetCollisionEnabled(bLocked ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	}

	if ( WallMaterial != nullptr )
	{
		WallMaterial->SetScalarParameterValue(TEXT("Locked"), bLocked ? 1.f : 0.f);
	}
}

FVector AYSZoneSlot::ClampInside(const FVector& Location, float Margin) const
{
	const FTransform& Transform = Bounds->GetComponentTransform();
	const FVector Limit = ( Bounds->GetScaledBoxExtent() - FVector(Margin) ).ComponentMax(FVector::ZeroVector);
	FVector Local = Transform.InverseTransformPositionNoScale(Location);
	Local.X = FMath::Clamp(Local.X, -Limit.X, Limit.X);
	Local.Y = FMath::Clamp(Local.Y, -Limit.Y, Limit.Y);
	return Transform.TransformPositionNoScale(Local);
}

bool AYSZoneSlot::IsInside(const FVector& Location, float Margin) const
{
	return ClampInside(Location, Margin).Equals(Location, 1.f);
}

float AYSZoneSlot::GetDistanceTo(const FVector& Location) const
{
	// 회전한 자리도 상자 기준으로 재려고 자리 공간으로 옮겨 잰다.
	const FVector Local = Bounds->GetComponentTransform().InverseTransformPositionNoScale(Location);
	const FVector Extent = Bounds->GetScaledBoxExtent();
	return FMath::Sqrt(FBox(-Extent, Extent).ComputeSquaredDistanceToPoint(Local));
}

FVector AYSZoneSlot::GetRandomPoint(FRandomStream& Stream) const
{
	const FVector Extent = Bounds->GetScaledBoxExtent();
	const FVector Local(Stream.FRandRange(-Extent.X, Extent.X), Stream.FRandRange(-Extent.Y, Extent.Y), 0.f);
	return Bounds->GetComponentTransform().TransformPositionNoScale(Local);
}
