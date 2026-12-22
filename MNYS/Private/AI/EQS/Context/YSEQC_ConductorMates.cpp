// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/EQS/Context/YSEQC_ConductorMates.h"

#include "AIController.h"
#include "EnvironmentQuery/EnvQueryTypes.h"
#include "EnvironmentQuery/Items/EnvQueryItemType_Point.h"
#include "GameFramework/Pawn.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISense_Team.h"

void UYSEQC_ConductorMates::ProvideContext(FEnvQueryInstance& QueryInstance, FEnvQueryContextData& ContextData) const
{
	const UObject* Owner = QueryInstance.Owner.Get();

	// 상태 트리마다 질의 주인을 컨트롤러로도, 폰으로도 건다.
	const APawn* OwnerPawn = Cast<APawn>(Owner);
	const AAIController* Controller = IsValid(OwnerPawn) ? OwnerPawn->GetController<AAIController>() : Cast<AAIController>(Owner);

	TArray<FVector> Points;
	CollectMatePoints(Controller, Points);
	UEnvQueryItemType_Point::SetContextHelper(ContextData, Points);
}

void UYSEQC_ConductorMates::CollectMatePoints(const AAIController* Controller, TArray<FVector>& OutPoints)
{
	if ( IsValid(Controller) == false || IsValid(Controller->GetAIPerceptionComponent()) == false )
	{
		return;
	}

	const UAIPerceptionComponent* Perception = Controller->GetAIPerceptionComponent();

	TArray<AActor*> Mates;
	Perception->GetCurrentlyPerceivedActors(UAISense_Team::StaticClass(), Mates);

	// UAISense_Team 은 보낸 본인을 거르지 않는다.
	Mates.Remove(Controller->GetPawn());

	for ( const AActor* Mate : Mates )
	{
		const FActorPerceptionInfo* Info = Perception->GetActorInfo(*Mate);

		if ( Info == nullptr )
		{
			continue;
		}

		const FVector Point = Info->GetStimulusLocation(UAISense::GetSenseID<UAISense_Team>());

		if ( FAISystem::IsValidLocation(Point) == false )
		{
			continue;
		}

		OutPoints.Add(Point);
	}
}
