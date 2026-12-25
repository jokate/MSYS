// Fill out your copyright notice in the Description page of Project Settings.


#include "Stage/YSMonsterSpawner.h"

#include "Character/YSMonster.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "NavigationSystem.h"
#include "Stage/YSSpawnCondition.h"
#include "Subsystem/YSCombatEventSubsystem.h"
#include "TimerManager.h"
#include "YSDeveloperSettings.h"

namespace
{
	int32 CountMonsters(const FYSMonsterSpawnStep& Step)
	{
		int32 Count = 0;

		for ( const FYSMonsterSpawnEntry& Entry : Step.Monsters )
		{
			if ( Entry.MonsterClass == nullptr )
			{
				continue;
			}

			Count += Entry.Count;
		}

		return Count;
	}
}

AYSMonsterSpawner::AYSMonsterSpawner()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	StartArea = CreateDefaultSubobject<USphereComponent>(TEXT("StartArea"));
	StartArea->SetupAttachment(RootComponent);
	StartArea->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StartArea->SetSphereRadius(2000.f);

	SpawnArea = CreateDefaultSubobject<USphereComponent>(TEXT("SpawnArea"));
	SpawnArea->SetupAttachment(RootComponent);
	SpawnArea->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SpawnArea->SetSphereRadius(800.f);

#if WITH_EDITORONLY_DATA
	// 월드 파티션 맵에서 셀이 내려가면 진행 중인 단계가 사라진다. 늘 떠 있게 둔다.
	bIsSpatiallyLoaded = false;
#endif
}

void AYSMonsterSpawner::StopSpawning()
{
	bStopped = true;
	SpawnQueue.Reset();
	GetWorldTimerManager().ClearTimer(SpawnTimer);
}

int32 AYSMonsterSpawner::GetPendingCount() const
{
	int32 Pending = SpawnQueue.Num();

	if ( bStopped )
	{
		return Pending;
	}

	for ( int32 Index = FMath::Max(CurrentStep, 0); Index < Steps.Num(); ++Index )
	{
		const FYSMonsterSpawnStep& Step = Steps[Index];

		if ( Step.RepeatCount == 0 )
		{
			break;
		}

		int32 LeftRepeats = Step.RepeatCount;

		if ( Index == CurrentStep )
		{
			LeftRepeats -= CurrentRepeat + 1;
		}

		Pending += CountMonsters(Step) * LeftRepeats;
	}

	return Pending;
}

bool AYSMonsterSpawner::IsPlayerInStartArea() const
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();

	if ( IsValid(PC) == false || IsValid(PC->GetPawn()) == false )
	{
		return false;
	}

	return FVector::Dist(PC->GetPawn()->GetActorLocation(), StartArea->GetComponentLocation()) <= StartArea->GetScaledSphereRadius();
}

void AYSMonsterSpawner::BeginPlay()
{
	Super::BeginPlay();

	if ( UYSCombatEventSubsystem* CombatEvents = UYSCombatEventSubsystem::Get(this) )
	{
		ActorDefeatedHandle = CombatEvents->OnActorDefeated.AddUObject(this, &ThisClass::HandleActorDefeated);
	}

	GetWorldTimerManager().SetTimer(UpdateTimer, this, &ThisClass::UpdateSpawning, GetDefault<UYSDeveloperSettings>()->SpawnConditionCheckInterval, true);
}

void AYSMonsterSpawner::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if ( UYSCombatEventSubsystem* CombatEvents = UYSCombatEventSubsystem::Get(this) )
	{
		CombatEvents->OnActorDefeated.Remove(ActorDefeatedHandle);
	}

	GetWorldTimerManager().ClearAllTimersForObject(this);

	Super::EndPlay(EndPlayReason);
}

void AYSMonsterSpawner::UpdateSpawning()
{
	// 바로 이어지는 반복도 간격을 지킨다.
	if ( bFinished || GetWorldTimerManager().IsTimerActive(SpawnTimer) )
	{
		return;
	}

	// 동시 최대 수에 막혀 멈춘 줄을 잇는다.
	if ( SpawnQueue.IsEmpty() == false )
	{
		SpawnQueued();
		return;
	}

	int32 NextStep = INDEX_NONE;
	int32 NextRepeat = 0;

	const bool bHasNextStep = SelectNextStep(NextStep, NextRepeat);

	if ( bHasNextStep == false && AliveMonsters.IsEmpty() )
	{
		FinishSpawner();
		return;
	}

	if ( bHasNextStep == false || AreConditionsMet(Steps[NextStep]) == false )
	{
		return;
	}

	EnterStep(NextStep, NextRepeat);
}

bool AYSMonsterSpawner::HasRepeatLeft() const
{
	if ( Steps.IsValidIndex(CurrentStep) == false )
	{
		return false;
	}

	const int32 RepeatCount = Steps[CurrentStep].RepeatCount;
	return RepeatCount == 0 || CurrentRepeat + 1 < RepeatCount;
}

bool AYSMonsterSpawner::SelectNextStep(int32& OutStep, int32& OutRepeat) const
{
	if ( bStopped )
	{
		return false;
	}

	if ( HasRepeatLeft() )
	{
		OutStep = CurrentStep;
		OutRepeat = CurrentRepeat + 1;
		return true;
	}

	OutStep = CurrentStep + 1;
	OutRepeat = 0;
	return Steps.IsValidIndex(OutStep);
}

bool AYSMonsterSpawner::AreConditionsMet(const FYSMonsterSpawnStep& Step) const
{
	for ( const FInstancedStruct& Condition : Step.SpawnConditions )
	{
		const FYSSpawnCondition* ConditionPtr = Condition.GetPtr<FYSSpawnCondition>();

		if ( ConditionPtr != nullptr && ConditionPtr->IsMet(*this) == false )
		{
			return false;
		}
	}

	return true;
}

void AYSMonsterSpawner::EnterStep(int32 StepIndex, int32 Repeat)
{
	const FYSMonsterSpawnStep& Step = Steps[StepIndex];

	CurrentStep = StepIndex;
	CurrentRepeat = Repeat;
	KillsInStep = 0;

	for ( const FYSMonsterSpawnEntry& Entry : Step.Monsters )
	{
		if ( Entry.MonsterClass == nullptr )
		{
			UE_LOG(LogTemp, Warning, TEXT("[Spawner] %s 단계 %d 에 몬스터가 빈 칸이 있어 뺐다."), *GetName(), CurrentStep);
			continue;
		}

		for ( int32 Index = 0; Index < Entry.Count; ++Index )
		{
			SpawnQueue.Add(Entry.MonsterClass);
		}
	}

	UE_LOG(LogTemp, Log, TEXT("[Spawner] %s 단계 %d 반복 %d 시작 (%d마리, 지연 %.2f, 간격 %.2f)"), *GetName(), CurrentStep, CurrentRepeat, SpawnQueue.Num(), Step.StartDelay, Step.SpawnInterval);

	if ( Step.StartDelay > 0.f )
	{
		GetWorldTimerManager().SetTimer(SpawnTimer, this, &ThisClass::SpawnQueued, Step.StartDelay, false);
		return;
	}

	SpawnQueued();
}

void AYSMonsterSpawner::SpawnQueued()
{
	if ( Steps.IsValidIndex(CurrentStep) == false )
	{
		return;
	}

	const float Interval = Steps[CurrentStep].SpawnInterval;

	while ( SpawnQueue.IsEmpty() == false && AliveMonsters.Num() < MaxAlive )
	{
		const TSubclassOf<AYSMonster> MonsterClass = SpawnQueue[0];
		SpawnQueue.RemoveAt(0);
		SpawnMonster(MonsterClass);

		if ( Interval > 0.f )
		{
			GetWorldTimerManager().SetTimer(SpawnTimer, this, &ThisClass::SpawnQueued, Interval, false);
			return;
		}
	}
}

void AYSMonsterSpawner::SpawnMonster(TSubclassOf<AYSMonster> MonsterClass)
{
	if ( MonsterClass == nullptr )
	{
		return;
	}

	const float HalfHeight = MonsterClass.GetDefaultObject()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FTransform SpawnTransform(GetActorRotation(), FindSpawnGround() + FVector(0.f, 0.f, HalfHeight));

	FActorSpawnParameters Params;
	// 게임 모드가 레벨로 구역의 처치를 가린다. 스폰 액터와 같은 레벨에 넣는다.
	Params.OverrideLevel = GetLevel();
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	Params.bDeferConstruction = true;

	AYSMonster* Monster = GetWorld()->SpawnActor<AYSMonster>(MonsterClass, SpawnTransform, Params);

	if ( IsValid(Monster) == false )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Spawner] %s 이 %s 을 스폰하지 못했다."), *GetName(), *GetNameSafe(MonsterClass));
		return;
	}

	// 몬스터 BP 는 레벨에 놓였을 때만 AI 가 붙는다. 스폰 마무리 전에 바꿔야 놓인 몬스터와 같은 순서로 빙의한다.
	Monster->AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	Monster->OnDestroyed.AddDynamic(this, &ThisClass::HandleMonsterDestroyed);
	AliveMonsters.Add(Monster);
	Monster->FinishSpawning(SpawnTransform);
}

FVector AYSMonsterSpawner::FindSpawnGround() const
{
	const FVector Center = SpawnArea->GetComponentLocation();
	const float Radius = SpawnArea->GetScaledSphereRadius();
	const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation NavPoint;

	if ( IsValid(Navigation) && Navigation->GetRandomReachablePointInRadius(Center, Radius, NavPoint) )
	{
		return NavPoint.Location;
	}

	UE_LOG(LogTemp, Warning, TEXT("[Spawner] %s 주변에 내비메시가 없어 바닥만 찾아 스폰한다. 몬스터가 길을 못 찾을 수 있다."), *GetName());

	const FVector2D Offset = FMath::RandPointInCircle(Radius);
	const FVector Point = Center + FVector(Offset, 0.f);
	const FVector TraceOffset(0.f, 0.f, GetDefault<UYSDeveloperSettings>()->SpawnGroundTraceHeight);
	FHitResult Hit;

	if ( GetWorld()->LineTraceSingleByObjectType(Hit, Point + TraceOffset, Point - TraceOffset, FCollisionObjectQueryParams(ECC_WorldStatic)) )
	{
		return Hit.ImpactPoint;
	}

	return Center;
}

void AYSMonsterSpawner::FinishSpawner()
{
	bFinished = true;
	GetWorldTimerManager().ClearTimer(UpdateTimer);
	UE_LOG(LogTemp, Log, TEXT("[Spawner] %s 클리어"), *GetName());
	ReceiveCleared();
}

void AYSMonsterSpawner::HandleActorDefeated(AActor* Actor)
{
	if ( AliveMonsters.Remove(Actor) == 0 )
	{
		return;
	}

	++KillsInStep;

	// 피해 처리 안에서 불린다. 스폰은 그 처리가 끝난 다음 틱에 한다.
	GetWorldTimerManager().SetTimerForNextTick(this, &ThisClass::UpdateSpawning);
}

// 낙사처럼 처치 알림 없이 사라진 몬스터도 잡은 것으로 센다. 처치된 몬스터는 목록에서 이미 빠져 두 번 세지 않는다.
void AYSMonsterSpawner::HandleMonsterDestroyed(AActor* Actor)
{
	HandleActorDefeated(Actor);
}
