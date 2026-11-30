// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/EQS/Context/YSEQC_ConductorMates.h"

#include "EnvironmentQuery/EnvQueryTypes.h"
#include "EnvironmentQuery/Items/EnvQueryItemType_Point.h"
#include "GameFramework/Controller.h"
#include "Subsystem/YSConductorSubsystem.h"

void UYSEQC_ConductorMates::ProvideContext(FEnvQueryInstance& QueryInstance, FEnvQueryContextData& ContextData) const
{
	UObject* Owner = QueryInstance.Owner.Get();
	const UYSConductorSubsystem* Conductor = UYSConductorSubsystem::Get(Owner);

	if ( IsValid(Conductor) == false )
	{
		return;
	}

	// 상태 트리마다 질의 주인을 컨트롤러로도, 폰으로도 건다.
	const AController* Controller = Cast<AController>(Owner);
	const APawn* Querier = IsValid(Controller) ? Controller->GetPawn<APawn>() : Cast<APawn>(Owner);

	TArray<FVector> Points;
	Conductor->GetMateWaitPoints(Querier, Points);
	UEnvQueryItemType_Point::SetContextHelper(ContextData, Points);
}
