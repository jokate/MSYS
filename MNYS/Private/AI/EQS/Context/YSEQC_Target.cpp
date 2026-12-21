// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/EQS/Context/YSEQC_Target.h"

#include "AI/Component/YSAIPerceptionComponent.h"
#include "EnvironmentQuery/EnvQueryTypes.h"
#include "EnvironmentQuery/Items/EnvQueryItemType_Actor.h"


void UYSEQC_Target::ProvideContext(FEnvQueryInstance& QueryInstance, FEnvQueryContextData& ContextData) const
{
	// 질의 주인은 컨트롤러일 수도, 폰일 수도 있다. 어느 쪽인지는 GetBestTarget 이 푼다.
	AActor* BestTargetActor = UYSAIPerceptionComponent::GetBestTarget(Cast<AActor>(QueryInstance.Owner.Get()));
	
	if ( IsValid(BestTargetActor) == false )
	{
		return;
	}
	
	UEnvQueryItemType_Actor::SetContextHelper(ContextData, BestTargetActor);
}
