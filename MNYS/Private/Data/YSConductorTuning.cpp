// Fill out your copyright notice in the Description page of Project Settings.


#include "Data/YSConductorTuning.h"

#include "YSDeveloperSettings.h"

DEFINE_LOG_CATEGORY_STATIC(LogYSConductorTuning, Log, All);

UYSConductorTuning::UYSConductorTuning()
{
	PoolCapacities.Add(EYSConductorPermit::Beat, 1);
	PoolCapacities.Add(EYSConductorPermit::Jab, 2);
	PoolCapacities.Add(EYSConductorPermit::Ranged, 0);
}

UYSConductorTuning* UYSConductorTuning::Get()
{
	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();

	if ( IsValid(Settings) && Settings->ConductorTuning.IsNull() == false )
	{
		if ( UYSConductorTuning* Tuning = Settings->ConductorTuning.LoadSynchronous() )
		{
			return Tuning;
		}
	}

	static bool bWarned = false;
	if ( bWarned == false )
	{
		bWarned = true;
		UE_LOG(LogYSConductorTuning, Log, TEXT("전투 지휘자 손잡이 애셋이 없어 코드 기본값을 쓴다 (YS Developer Settings > 전투 지휘자 손잡이)."));
	}

	return GetMutableDefault<UYSConductorTuning>();
}

int32 UYSConductorTuning::GetPoolCapacity(EYSConductorPermit Permit) const
{
	const int32* Capacity = PoolCapacities.Find(Permit);
	return Capacity != nullptr ? FMath::Max(*Capacity, 0) : 0;
}
