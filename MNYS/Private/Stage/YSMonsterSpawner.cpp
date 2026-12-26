// Fill out your copyright notice in the Description page of Project Settings.


#include "Stage/YSMonsterSpawner.h"

#include "Character/YSMonster.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "NavigationSystem.h"
#include "Stage/YSSpawnCondition.h"
#include "Stage/YSZoneObjectiveComponent.h"
#include "Subsystem/YSCombatEventSubsystem.h"
#include "TimerManager.h"
#include "YSDeveloperSettings.h"

int32 FYSSpawnProgress::ToNumber(TConstArrayView<FYSMonsterSpawnStep> Steps) const
{
	if ( Steps.IsValidIndex(Step) == false )
	{
		return 0;
	}

	int32 Passed = Steps[Step].IsEndless() ? 0 : Repeat;

	for ( int32 Index = 0; Index < Step; ++Index )
	{
		Passed += Steps[Index].RepeatCount;
	}

	// 첫 단계에서 멈춘 것도 0 과 구분되게 하나 민다.
	return bStopped ? -Passed - 1 : Passed;
}

FYSSpawnProgress FYSSpawnProgress::FromNumber(TConstArrayView<FYSMonsterSpawnStep> Steps, int32 Number)
{
	FYSSpawnProgress Progress;
	Progress.bStopped = Number < 0;
	Progress.Repeat = Progress.bStopped ? -Number - 1 : Number;

	// 저장한 뒤 단계를 줄였으면 마지막 단계에서 멎는다.
	while ( Progress.Step < Steps.Num() - 1 && Steps[Progress.Step].IsEndless() == false && Progress.Repeat >= Steps[Progress.Step].RepeatCount )
	{
		Progress.Repeat -= Steps[Progress.Step].RepeatCount;
		++Progress.Step;
	}

	return Progress;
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

	Objective = CreateDefaultSubobject<UYSZoneObjectiveComponent>(TEXT("Objective"));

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
	SaveProgress();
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

bool AYSMonsterSpawner::IsPlayerInZone() const
{
	return Objective->IsPlayerInZone();
}

void AYSMonsterSpawner::BeginPlay()
{
	Super::BeginPlay();

	if ( UYSCombatEventSubsystem* CombatEvents = UYSCombatEventSubsystem::Get(this) )
	{
		ActorDefeatedHandle = CombatEvents->OnActorDefeated.AddUObject(this, &ThisClass::HandleActorDefeated);
	}

	Objective->OnRestored.AddDynamic(this, &ThisClass::HandleObjectiveRestored);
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

	// 구역이 남은 적을 세기 전에 내면 스폰된 몬스터가 놓인 적으로 세어진다.
	if ( Objective->IsZoneStatePending() )
	{
		return;
	}

	if ( bResuming && AreConditionsMet(Steps[0]) == false )
	{
		return;
	}

	// 멈춘 스폰도 남기고 간 몬스터를 잡아야 끝나므로 하던 단계를 한 번 다시 낸다.
	if ( bResuming )
	{
		bResuming = false;
		EnterStep(CurrentStep, CurrentRepeat);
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

	return Steps[CurrentStep].IsEndless() || CurrentRepeat + 1 < Steps[CurrentStep].RepeatCount;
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
	Objective->Begin();
	SaveProgress();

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

	const UCapsuleComponent* Capsule = MonsterClass.GetDefaultObject()->GetCapsuleComponent();
	const FVector Ground = FindOpenSpawnGround(Capsule->GetScaledCapsuleRadius());
	const FTransform SpawnTransform(FindSpawnRotation(Ground), Ground + FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight()));

	FActorSpawnParameters Params;
	// 구역을 내릴 때 몬스터도 함께 내려가게 스폰 액터와 같은 레벨에 넣는다.
	Params.OverrideLevel = GetLevel();
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	Params.bDeferConstruction = true;

	AYSMonster* Monster = GetWorld()->SpawnActor<AYSMonster>(MonsterClass, SpawnTransform, Params);

	if ( IsValid(Monster) == false )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Spawner] %s 이 %s 을 스폰하지 못했다."), *GetName(), *GetNameSafe(MonsterClass));
		return;
	}

	Monster->PrepareAppear();
	Monster->OnDestroyed.AddDynamic(this, &ThisClass::HandleMonsterDestroyed);
	AliveMonsters.Add(Monster);
	Monster->FinishSpawning(SpawnTransform);

	if ( Steps[CurrentStep].IsEndless() )
	{
		// 종 행의 경험치는 스폰을 마무리할 때 들어간다. 그 뒤에 덮는다.
		Monster->Experience = 0;
	}
}

FVector AYSMonsterSpawner::FindOpenSpawnGround(float Radius) const
{
	const int32 Tries = GetDefault<UYSDeveloperSettings>()->SpawnPlacementTries;
	FVector Ground = Objective->ClampToZone(FindSpawnGround(), Radius);

	for ( int32 Try = 1; Try < Tries && IsSpawnGroundOpen(Ground, Radius) == false; ++Try )
	{
		Ground = Objective->ClampToZone(FindSpawnGround(), Radius);
	}

	return Ground;
}

FRotator AYSMonsterSpawner::FindSpawnRotation(const FVector& Ground) const
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Player = IsValid(PC) ? PC->GetPawn() : nullptr;

	if ( IsValid(Player) == false )
	{
		return GetActorRotation();
	}

	return FRotator(0.f, (Player->GetActorLocation() - Ground).Rotation().Yaw, 0.f);
}

bool AYSMonsterSpawner::IsSpawnGroundOpen(const FVector& Ground, float Radius) const
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Player = IsValid(PC) ? PC->GetPawn() : nullptr;

	if ( IsValid(Player) && FVector::Dist2D(Player->GetActorLocation(), Ground) < GetDefault<UYSDeveloperSettings>()->SpawnMinPlayerDistance )
	{
		return false;
	}

	// 나타나는 중인 몬스터는 콜리전이 꺼져 있어 엔진의 자리 보정에 걸리지 않는다.
	for ( const AActor* Actor : AliveMonsters )
	{
		const AYSMonster* Monster = Cast<AYSMonster>(Actor);

		if ( IsValid(Monster) && FVector::Dist2D(Monster->GetActorLocation(), Ground) < Radius + Monster->GetCapsuleComponent()->GetScaledCapsuleRadius() )
		{
			return false;
		}
	}

	return true;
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
	Objective->Complete();
	ReceiveCleared();
}

void AYSMonsterSpawner::SaveProgress() const
{
	if ( Steps.IsValidIndex(CurrentStep) == false )
	{
		return;
	}

	const FYSSpawnProgress Progress { CurrentStep, CurrentRepeat, bStopped };
	Objective->SetProgress(Progress.ToNumber(Steps));
}

void AYSMonsterSpawner::HandleObjectiveRestored()
{
	if ( Objective->IsCompleted() || Objective->IsZoneCleared() )
	{
		bFinished = true;
		SpawnQueue.Reset();
		GetWorldTimerManager().ClearTimer(UpdateTimer);
		GetWorldTimerManager().ClearTimer(SpawnTimer);
		return;
	}

	UE_CLOG(Objective->IsRequired() && Steps.ContainsByPredicate([](const FYSMonsterSpawnStep& Step) { return Step.IsEndless(); }), LogTemp, Warning,
		TEXT("[Spawner] %s 은 계속 나오는 단계가 있어 StopSpawning 을 부를 때까지 구역이 클리어되지 않고 플레이어도 나가지 못한다."), *GetName());

	if ( Objective->GetProgress() == 0 || Steps.IsEmpty() )
	{
		return;
	}

	const FYSSpawnProgress Progress = FYSSpawnProgress::FromNumber(Steps, Objective->GetProgress());
	CurrentStep = Progress.Step;
	CurrentRepeat = Progress.Repeat;
	// 돌려받기 전에 멈췄으면 그 멈춤을 남긴다.
	bStopped = bStopped || Progress.bStopped;
	bResuming = true;
	SaveProgress();
	UE_LOG(LogTemp, Log, TEXT("[Spawner] %s 이어 하기 (단계 %d 반복 %d, 멈춤 %d)"), *GetName(), CurrentStep, CurrentRepeat, bStopped);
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
