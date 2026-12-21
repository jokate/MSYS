// Fill out your copyright notice in the Description page of Project Settings.


#include "Data/YSConductorTuning.h"

#include "YSDeveloperSettings.h"

DEFINE_LOG_CATEGORY_STATIC(LogYSConductorTuning, Log, All);

UYSConductorTuning::UYSConductorTuning()
{
	const auto MakeCaps = [](int32 Beat, int32 Jab, int32 Ranged, int32 Special)
	{
		FYSConductorProfileCaps Caps;
		Caps.PoolCapacities.Add(EYSConductorPermit::Beat, Beat);
		Caps.PoolCapacities.Add(EYSConductorPermit::Jab, Jab);
		Caps.PoolCapacities.Add(EYSConductorPermit::Ranged, Ranged);
		Caps.PoolCapacities.Add(EYSConductorPermit::Special, Special);
		return Caps;
	};

	Profiles.Add(EYSConductorProfile::OneOnOne, MakeCaps(1, 1, 0, 1));
	Profiles.Add(EYSConductorProfile::Surround, MakeCaps(2, 1, 2, 1));
	Profiles.Add(EYSConductorProfile::Rush, MakeCaps(3, 2, 1, 1));

	RingRadii.Add(EYSConductorRing::Inner, FFloatInterval(200.f, 400.f));
	RingRadii.Add(EYSConductorRing::Middle, FFloatInterval(450.f, 750.f));
	RingRadii.Add(EYSConductorRing::Outer, FFloatInterval(800.f, 1400.f));

	PermitRings.Add(EYSConductorPermit::Beat, EYSConductorRing::Inner);
	PermitRings.Add(EYSConductorPermit::Jab, EYSConductorRing::Middle);
	PermitRings.Add(EYSConductorPermit::Ranged, EYSConductorRing::Outer);
	PermitRings.Add(EYSConductorPermit::Special, EYSConductorRing::Outer);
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

int32 UYSConductorTuning::GetPoolCapacity(EYSConductorProfile Profile, EYSConductorPermit Permit) const
{
	const FYSConductorProfileCaps* Caps = Profiles.Find(Profile);
	const int32* Capacity = Caps != nullptr ? Caps->PoolCapacities.Find(Permit) : nullptr;
	return Capacity != nullptr ? FMath::Max(*Capacity, 0) : 0;
}

FFloatInterval UYSConductorTuning::GetRingRadius(EYSConductorRing Ring) const
{
	const FFloatInterval* Radius = RingRadii.Find(Ring);
	return Radius != nullptr ? *Radius : FFloatInterval(0.f, 0.f);
}

bool UYSConductorTuning::FindPermitRing(EYSConductorPermit Permit, EYSConductorRing& OutRing) const
{
	const EYSConductorRing* Ring = PermitRings.Find(Permit);

	if ( Ring == nullptr )
	{
		return false;
	}

	OutRing = *Ring;
	return true;
}
