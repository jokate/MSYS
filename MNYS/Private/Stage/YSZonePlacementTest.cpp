// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Data/YSDataStruct.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Stage/YSZoneSlot.h"
#include "Subsystem/YSRunSubsystem.h"
#include "YSDeveloperSettings.h"

namespace
{
	constexpr int32 SeedCount = 500;

	FYSZoneGroup MakeGroup(EYSZoneRole Role, int32 PoolSize, int32 MinCount, int32 MaxCount, float MinStartDistance)
	{
		FYSZoneGroup Group;
		Group.Role = Role;
		Group.MinCount = MinCount;
		Group.MaxCount = MaxCount;
		Group.MinStartDistance = MinStartDistance;

		for ( int32 Index = 0; Index < PoolSize; ++Index )
		{
			const FString Name = FString::Printf(TEXT("L_Test_%d_%d"), static_cast<int32>(Role), Index);
			Group.ZoneLevels.Add(TSoftObjectPtr<UWorld>(FSoftObjectPath(FString::Printf(TEXT("/Game/%s.%s"), *Name, *Name))));
		}

		return Group;
	}

	/** 표의 Stage0 행과 같은 크기. 보스방을 뒤에 적어 놓는 순서가 표 순서에 기대지 않는지도 본다. */
	FYSStageDefinition MakeStage()
	{
		FYSStageDefinition Stage;
		Stage.ZoneGroups = { MakeGroup(EYSZoneRole::Normal, 6, 2, 4, 6000.f), MakeGroup(EYSZoneRole::MidBoss, 1, 1, 1, 6000.f), MakeGroup(EYSZoneRole::Boss, 1, 1, 1, 56000.f) };
		Stage.ZoneAreaMin = FVector2D(6000.f, -13500.f);
		Stage.ZoneAreaMax = FVector2D(76000.f, 13500.f);
		Stage.ZoneMinDistance = 14000.f;
		return Stage;
	}

	TArray<FYSZonePlacement> Roll(const FYSStageDefinition& Stage, int32 Seed, TFunctionRef<bool(FVector&)> FitToGround)
	{
		FRandomStream Stream(Seed);
		return UYSRunSubsystem::RollZonePlacements(Stage, FVector::ZeroVector, GetDefault<UYSDeveloperSettings>()->ZonePlacementTries, Stream, FitToGround);
	}

	int32 CountRole(const TArray<FYSZonePlacement>& Zones, EYSZoneRole Role)
	{
		return Zones.FilterByPredicate([Role](const FYSZonePlacement& Zone) { return Zone.Role == Role; }).Num();
	}

	bool KeepsDistances(const FYSStageDefinition& Stage, const TArray<FYSZonePlacement>& Zones)
	{
		for ( int32 Index = 0; Index < Zones.Num(); ++Index )
		{
			const FYSZonePlacement& Zone = Zones[Index];
			const FYSZoneGroup* Group = Stage.ZoneGroups.FindByPredicate([&Zone](const FYSZoneGroup& Other) { return Other.Role == Zone.Role; });

			if ( FBox2D(Stage.ZoneAreaMin, Stage.ZoneAreaMax).IsInside(FVector2D(Zone.Location)) == false || Zone.Location.Size2D() < Group->MinStartDistance )
			{
				return false;
			}

			for ( int32 Other = 0; Other < Index; ++Other )
			{
				if ( FVector::Dist2D(Zone.Location, Zones[Other].Location) < Stage.ZoneMinDistance )
				{
					return false;
				}
			}
		}

		return true;
	}

	void SpawnCube(UWorld* World, const FVector& Location, const FVector& Scale)
	{
		AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(Location, FRotator::ZeroRotator);
		Actor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
		Actor->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		Actor->GetStaticMeshComponent()->SetCollisionObjectType(ECC_WorldStatic);
		Actor->SetActorScale3D(Scale);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSZoneRollTest, "MNYS.Stage.Zone.Roll", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FYSZoneRollTest::RunTest(const FString& Parameters)
{
	const FYSStageDefinition Stage = MakeStage();
	const auto AnyGround = [](FVector&) { return true; };
	TSet<int32> NormalCounts;
	TSet<FVector> BossLocations;
	int32 BadRoles = 0;
	int32 BadDistances = 0;
	int32 Repeated = 0;

	for ( int32 Seed = 0; Seed < SeedCount; ++Seed )
	{
		const TArray<FYSZonePlacement> Zones = Roll(Stage, Seed, AnyGround);
		const int32 NormalCount = CountRole(Zones, EYSZoneRole::Normal);
		TSet<FString> Levels;

		for ( const FYSZonePlacement& Zone : Zones )
		{
			Levels.Add(Zone.ZoneLevel.ToString());
		}

		NormalCounts.Add(NormalCount);
		BadRoles += NormalCount < 2 || NormalCount > 4 || CountRole(Zones, EYSZoneRole::Boss) != 1 || CountRole(Zones, EYSZoneRole::MidBoss) != 1;
		BadDistances += KeepsDistances(Stage, Zones) == false;
		Repeated += Levels.Num() != Zones.Num();

		if ( Zones.IsEmpty() == false )
		{
			BossLocations.Add(Zones[0].Location);
		}
	}

	TestEqual(TEXT("역할마다 정한 개수를 지킨다"), BadRoles, 0);
	TestEqual(TEXT("범위와 거리를 지킨다"), BadDistances, 0);
	TestEqual(TEXT("후보가 남아 있으면 같은 레벨을 다시 뽑지 않는다"), Repeated, 0);
	TestEqual(TEXT("일반 구역 수가 2, 3, 4 로 갈린다"), NormalCounts.Num(), 3);
	TestEqual(TEXT("보스방 위치가 시드마다 다르다"), BossLocations.Num(), SeedCount);

	FYSStageDefinition Small = Stage;
	Small.ZoneGroups[0] = MakeGroup(EYSZoneRole::Normal, 1, 3, 3, 6000.f);
	TestEqual(TEXT("후보가 모자라도 개수를 지킨다"), CountRole(Roll(Small, 1, AnyGround), EYSZoneRole::Normal), 3);

	FYSStageDefinition Blank = Stage;
	Blank.ZoneGroups[0].ZoneLevels.SetNum(1);
	Blank.ZoneGroups[0].ZoneLevels.AddDefaulted(5);
	TestFalse(TEXT("후보의 빈 칸은 뽑지 않는다"), Roll(Blank, 1, AnyGround).ContainsByPredicate([](const FYSZonePlacement& Zone) { return Zone.ZoneLevel.IsNull(); }));

	const TArray<FYSZonePlacement> Left = Roll(Stage, 1, [](FVector& Location) { Location.Z = 700.f; return Location.Y < 0.f; });
	TestTrue(TEXT("지형이 거절한 곳에는 놓지 않고 맞춘 높이를 쓴다"), Left.Num() > 0 && Left.ContainsByPredicate([](const FYSZonePlacement& Zone) { return Zone.Location.Y >= 0.f || Zone.Location.Z != 700.f; }) == false);

	AddExpectedError(TEXT("놓을 곳을 못 찾아 뺐다"), EAutomationExpectedErrorFlags::Contains, 0);
	FYSStageDefinition Unreachable = Stage;
	Unreachable.ZoneGroups[2].MinStartDistance = 900000.f;
	TestEqual(TEXT("놓을 곳이 없는 보스방은 빠진다"), CountRole(Roll(Unreachable, 1, AnyGround), EYSZoneRole::Boss), 0);

	FYSStageDefinition Rewarded = Stage;
	Rewarded.ZoneGroups[1].LootRow = TEXT("Zone_MidBoss");
	TestFalse(TEXT("뽑기 행은 제 묶음의 구역에만 옮겨 적는다"), Roll(Rewarded, 1, AnyGround).ContainsByPredicate([](const FYSZonePlacement& Zone)
	{
		return Zone.LootRow != ( Zone.Role == EYSZoneRole::MidBoss ? FName(TEXT("Zone_MidBoss")) : FName() );
	}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSZoneGroundTest, "MNYS.Stage.Zone.Ground", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FYSZoneGroundTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());

	// 윗면이 100 인 200m 바닥과 그 위의 작은 블록, 자리보다 넓은 단.
	SpawnCube(World, FVector(0.f, 0.f, 50.f), FVector(200.f, 200.f, 1.f));
	SpawnCube(World, FVector(1000.f, 1000.f, 200.f), FVector(2.f, 2.f, 2.f));
	SpawnCube(World, FVector(-6000.f, -6000.f, 200.f), FVector(30.f, 30.f, 2.f));

	FVector Flat(6000.f, -6000.f, 0.f);
	TestTrue(TEXT("평평한 바닥에는 놓는다"), AYSZoneSlot::FitToGround(*World, Flat));
	TestEqual(TEXT("지형 윗면에서 정한 높이에 맞춘다"), Flat.Z, 100.0 + GetDefault<UYSDeveloperSettings>()->ZoneGroundOffset, 1.0);

	FVector OnBlock(0.f, 0.f, 0.f);
	TestFalse(TEXT("모서리에 안 걸리는 블록도 겹치면 놓지 않는다"), AYSZoneSlot::FitToGround(*World, OnBlock));

	FVector OnStep(-6000.f, -6000.f, 0.f);
	TestFalse(TEXT("단 위에 가운데만 걸치면 놓지 않는다"), AYSZoneSlot::FitToGround(*World, OnStep));

	FVector OffEdge(9000.f, 0.f, 0.f);
	TestFalse(TEXT("바닥 밖으로 나가면 놓지 않는다"), AYSZoneSlot::FitToGround(*World, OffEdge));

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
