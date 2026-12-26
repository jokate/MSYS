// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/EQS/Test/YSEnvQueryTest_ConductorRing.h"

#include "AI/EQS/Context/YSEQC_Target.h"
#include "Character/YSMonster.h"
#include "EnvironmentQuery/Items/EnvQueryItemType_VectorBase.h"
#include "GameFramework/Controller.h"

#define LOCTEXT_NAMESPACE "YSEnvQueryTest_ConductorRing"

namespace
{
	const APawn* GetQuerierPawn(const UObject* Owner)
	{
		if ( const APawn* Pawn = Cast<APawn>(Owner) )
		{
			return Pawn;
		}

		const AController* Controller = Cast<AController>(Owner);
		return IsValid(Controller) ? Controller->GetPawn() : nullptr;
	}
}

UYSEnvQueryTest_ConductorRing::UYSEnvQueryTest_ConductorRing()
{
	Cost = EEnvTestCost::Low;
	ValidItemType = UEnvQueryItemType_VectorBase::StaticClass();
	Center = UYSEQC_Target::StaticClass();
	SetWorkOnFloatValues(true);
}

void UYSEnvQueryTest_ConductorRing::RunTest(FEnvQueryInstance& QueryInstance) const
{
	UObject* QueryOwner = QueryInstance.Owner.Get();
	const APawn* Pawn = GetQuerierPawn(QueryOwner);

	if ( IsValid(Pawn) == false )
	{
		return;
	}

	FloatValueMin.BindData(QueryOwner, QueryInstance.QueryID);
	FloatValueMax.BindData(QueryOwner, QueryInstance.QueryID);
	const float MinThresholdValue = FloatValueMin.GetValue();
	const float MaxThresholdValue = FloatValueMax.GetValue();

	TArray<FVector> Centers;

	if ( QueryInstance.PrepareContext(Center, Centers) == false || Centers.IsEmpty() )
	{
		return;
	}

	const FFloatInterval Radius = AYSMonster::GetWaitDistance(Pawn);

	for ( FEnvQueryInstance::ItemIterator It(this, QueryInstance); It; ++It )
	{
		const FVector ItemLocation = GetItemLocation(QueryInstance, It.GetIndex());

		for ( const FVector& CenterLocation : Centers )
		{
			const float Distance = FVector::Dist2D(ItemLocation, CenterLocation);
			const float Outside = FMath::Max3(Radius.Min - Distance, Distance - Radius.Max, 0.f);
			const float Score = FMath::Max(1.f - Outside / Falloff, 0.f);
			It.SetScore(TestPurpose, FilterType, Score, MinThresholdValue, MaxThresholdValue);
		}
	}
}

FText UYSEnvQueryTest_ConductorRing::GetDescriptionTitle() const
{
	return FText::Format(LOCTEXT("ConductorRingTitle", "{0}: {1} 기준 링"), Super::GetDescriptionTitle(), UEnvQueryTypes::DescribeContext(Center));
}

#undef LOCTEXT_NAMESPACE
