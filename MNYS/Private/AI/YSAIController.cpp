// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/YSAIController.h"

#include "AI/Component/YSAIPerceptionComponent.h"
#include "AI/EQS/Context/YSEQC_ConductorMates.h"
#include "Character/YSMonster.h"
#include "Components/StateTreeAIComponent.h"
#include "Data/YSDataStruct.h"
#include "Navigation/CrowdFollowingComponent.h"
#include "General/YSGameplayTag.h"
#include "General/YSStruct.h"


AYSAIController* AYSAIController::Get(AActor* InActor)
{
	AController* Controller = InActor->GetInstigatorController();
	
	if ( IsValid(Controller) == false)
	{
		return nullptr;
	}
	
	return Cast<AYSAIController>(Controller);
}

// 적끼리 피하게 경로 따라가기를 Detour Crowd 로 바꾼다. 엔진 이름을 그대로 써야 AAIController 의 컴포넌트가 바뀐다.
AYSAIController::AYSAIController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UCrowdFollowingComponent>(TEXT("PathFollowingComponent")))
{
	PrimaryActorTick.bCanEverTick = true;
	
	MainPerceptionComponent = CreateDefaultSubobject<UYSAIPerceptionComponent>("PerceptionComponent");
	StateTreeComponent = CreateDefaultSubobject<UStateTreeAIComponent>("StateTreeComponent");
	
}

void AYSAIController::BeginPlay()
{
	Super::BeginPlay();
}

void AYSAIController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}

void AYSAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// 퍼셉션 리스너는 등록할 때 팀을 캐시한다. 빙의로 바뀐 폰 팀을 다시 읽힌다.
	MainPerceptionComponent->RequestStimuliListenerUpdate();
	MainPerceptionComponent->SetTargetActorCollections(MakeShared<FYSTargetingActorCollections>(InPawn));
	// 덮어쓰기는 링크 자리를 고를 때 읽힌다. 첫 선택보다 먼저 건다.
	ApplySpeciesFlowOverride(InPawn);
	StartLogic();
}

void AYSAIController::ApplySpeciesFlowOverride(const APawn* InPawn) const
{
	const AYSMonster* Monster = Cast<AYSMonster>(InPawn);

	if (IsValid(Monster) == false)
	{
		return;
	}

	const FYSMonsterSpecies* Species = Monster->FindSpecies();

	if (Species == nullptr || Species->FlowStateTree.IsValid() == false)
	{
		return;
	}

	// 행에 저장된 파라미터가 흐름 애셋과 어긋나면 엔진이 읽을 때마다 맞추며 경고한다. 넘기기 전에 한 번 맞춘다.
	FStateTreeReference FlowOverride = Species->FlowStateTree;
	FlowOverride.SyncParameters();

	StateTreeComponent->AddLinkedStateTreeOverrides(YSTags::AIFlow, FlowOverride);
}

FGenericTeamId AYSAIController::GetGenericTeamId() const
{
	const IGenericTeamAgentInterface* PawnTeamAgent = Cast<IGenericTeamAgentInterface>(GetPawn());

	if (PawnTeamAgent == nullptr)
	{
		return Super::GetGenericTeamId();
	}

	return PawnTeamAgent->GetGenericTeamId();
}

void AYSAIController::StartLogic() const
{
	StateTreeComponent->StartLogic();
}

void AYSAIController::StopLogic() const
{
	StateTreeComponent->StopLogic(TEXT("Stopped"));
}

void AYSAIController::RememberWaitPoint(const FVector& Point)
{
	const AActor* Target = GetFocusActor();

	if ( IsValid(Target) == false )
	{
		WaitPointMemory.bValid = false;
		return;
	}

	if ( WaitPointMemory.bValid && Point.Equals(WaitPointMemory.Point) )
	{
		return;
	}

	WaitPointMemory.Point = Point;
	WaitPointMemory.Anchor = Target->GetActorLocation();
	WaitPointMemory.bValid = true;
}

bool AYSAIController::FindKeptWaitPoint(float MateSpacing, FVector& OutPoint) const
{
	const AActor* Target = GetFocusActor();

	if ( WaitPointMemory.bValid == false || IsValid(Target) == false )
	{
		return false;
	}

	if ( FVector::Dist2D(Target->GetActorLocation(), WaitPointMemory.Anchor) > WaitPointKeepDistance )
	{
		return false;
	}

	TArray<FVector> MatePoints;
	UYSEQC_ConductorMates::CollectMatePoints(this, MatePoints);

	const bool bBlocked = MatePoints.ContainsByPredicate([this, MateSpacing](const FVector& MatePoint)
	{
		return FVector::Dist2D(MatePoint, WaitPointMemory.Point) < MateSpacing;
	});

	if ( bBlocked )
	{
		return false;
	}

	OutPoint = WaitPointMemory.Point;
	return true;
}

