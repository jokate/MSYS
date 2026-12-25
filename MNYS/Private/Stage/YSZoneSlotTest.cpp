// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Stage/YSZoneSlot.h"

namespace
{
	/** 상자 가운데에서 +X 벽 너머까지 이 채널로 쓸어 막히는지 본다. */
	bool IsWallBlocking(const UWorld* World, ECollisionChannel Channel)
	{
		FHitResult Hit;
		return World->SweepSingleByChannel(Hit, FVector(0.f, 0.f, 100.f), FVector(4000.f, 0.f, 100.f), FQuat::Identity, Channel, FCollisionShape::MakeCapsule(34.f, 88.f));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSZoneSlotTest, "MNYS.Stage.Zone.Boundary", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FYSZoneSlotTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());

	// 기본 상자는 가로세로 절반이 2000 이다.
	AYSZoneSlot* Slot = World->SpawnActor<AYSZoneSlot>();
	Slot->DispatchBeginPlay();

	TestTrue(TEXT("가운데는 안이다"), Slot->IsInside(FVector::ZeroVector, 34.f));
	TestTrue(TEXT("높이는 보지 않는다"), Slot->IsInside(FVector(0.f, 0.f, 3000.f), 34.f));
	TestFalse(TEXT("여유 안쪽이 아니면 밖이다"), Slot->IsInside(FVector(1990.f, 0.f, 0.f), 34.f));
	TestTrue(TEXT("당긴 위치는 안이다"), Slot->IsInside(Slot->ClampInside(FVector(9000.f, -9000.f, 0.f), 34.f), 34.f));

	Slot->SetBoundaryState(EYSZoneBoundaryState::Open);
	TestFalse(TEXT("닫히기 전에는 지나간다"), IsWallBlocking(World, ECC_Pawn));

	Slot->SetBoundaryState(EYSZoneBoundaryState::Locked);
	TestTrue(TEXT("닫히면 캐릭터가 막힌다"), IsWallBlocking(World, ECC_Pawn));

	for ( const FVector& Direction : { FVector::ForwardVector, FVector::BackwardVector, FVector::RightVector, FVector::LeftVector } )
	{
		const FVector Start(0.f, 0.f, 100.f);
		FHitResult Hit;
		World->SweepSingleByChannel(Hit, Start, Start + Direction * 4000.f, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(34.f, 88.f));
		TestFalse(FString::Printf(TEXT("%s 쪽 벽이 가운데를 덮지 않는다"), *Direction.ToString()), Hit.bStartPenetrating);
		TestEqual(FString::Printf(TEXT("%s 쪽 벽은 상자 면에 선다"), *Direction.ToString()), FVector::Dist2D(Start, Hit.Location), 2000.0 - 34.0, 2.0);
	}

	TestFalse(TEXT("카메라는 지나간다"), IsWallBlocking(World, ECC_Camera));
	TestFalse(TEXT("투사체는 지나간다"), IsWallBlocking(World, ECC_WorldDynamic));
	TestFalse(TEXT("시야는 지나간다"), IsWallBlocking(World, ECC_Visibility));

	Slot->SetBoundaryState(EYSZoneBoundaryState::Hidden);
	TestFalse(TEXT("깨면 다시 지나간다"), IsWallBlocking(World, ECC_Pawn));

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
