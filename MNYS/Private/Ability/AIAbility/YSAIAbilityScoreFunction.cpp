// Fill out your copyright notice in the Description page of Project Settings.


#include "Ability/AIAbility/YSAIAbilityScoreFunction.h"

#include "YSBattleActor.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "AI/Component/YSAIPerceptionComponent.h"
#include "Ability/AIAbility/YSGameplayAbility_AIBase.h"
#include "General/YSStruct.h"
#include "Subsystem/YSConductorSubsystem.h"

namespace
{
	const UYSAIPerceptionComponent* FindPerception(const FGameplayAbilityActorInfo* ActorInfo)
	{
		return ActorInfo != nullptr ? UYSAIPerceptionComponent::Find(ActorInfo->OwnerActor.Get()) : nullptr;
	}
}

float UYSAIAbilityScoreFunctionBase::GetScoreFactor(const FGameplayAbilityActorInfo* ActorInfo,
	const FYSTargetingActorCollections* TargetingActorCollections) const
{
	float RawInput = 0.f;
	if (GetInputValue(ActorInfo, TargetingActorCollections, RawInput) == false)
	{
		return 0.f;
	}

	const float RangeSize = FMath::Max(InputRange.Size(), KINDA_SMALL_NUMBER);
	const float NormalizedInput = FMath::Clamp((RawInput - InputRange.Min) / RangeSize, 0.f, 1.f);
	return ProcessIAUSFunction(NormalizedInput);
}

float UYSAIAbilityScoreFunctionBase::ProcessIAUSFunction(float NormalizedInput) const
{
	float RetVal = NormalizedInput;
	switch (IAUSType)
	{
	case EYSIAUSType::LinearQuadratic:
		{
			RetVal = (Slope * FMath::Pow(NormalizedInput - HorizontalShift, Exponential)) + VerticalShift;
			break;
		}
	case EYSIAUSType::Logistic:
		{
			// Curvature(IAUS) 원전식. 중간점 = 0.5 + HorizontalShift, 가파름 = 10·Exponential
			RetVal = (Slope / (1.0f + FMath::Exp(-10.0f * Exponential * (NormalizedInput - 0.5f - HorizontalShift)))) + VerticalShift;
			break;
		}
	case EYSIAUSType::Logit:
		{
			// Curvature(IAUS) 원전식. log 발산을 막기 위해 입력을 (0,1) 내부로 조여서 사용한다
			const float ShiftedInput = FMath::Clamp(NormalizedInput - HorizontalShift, KINDA_SMALL_NUMBER, 1.0f - KINDA_SMALL_NUMBER);
			RetVal = Slope * FMath::Loge(ShiftedInput / (1.0f - ShiftedInput)) / 5.0f + 0.5f + VerticalShift;
			break;
		}
	case EYSIAUSType::Gaussian:
		RetVal =  FMath::Pow(UE_EULERS_NUMBER / (Slope * FMath::Sqrt(2.f * UE_PI)), -0.5f * FMath::Square((NormalizedInput - HorizontalShift) / Slope)) * Exponential + VerticalShift;
		break;
	default:
		return NormalizedInput;
	}
	
	return FMath::Clamp(RetVal, 0.f, 1.f)
;}

bool UYSAIAbilityScoreFunction_Distance::GetInputValue(const FGameplayAbilityActorInfo* ActorInfo,
                                                       const FYSTargetingActorCollections* TargetingActorCollections, float& OutRawInput) const
{
	if (ActorInfo == nullptr || TargetingActorCollections == nullptr)
	{
		return false;
	}

	AActor* OwnerActor = ActorInfo->OwnerActor.Get();
	AActor* BestTargetActor = TargetingActorCollections->GetBestTargetActor();

	if (IsValid(OwnerActor) == false || IsValid(BestTargetActor) == false)
	{
		return false;
	}

	OutRawInput = FVector::Dist(OwnerActor->GetActorLocation(), BestTargetActor->GetActorLocation());
	return true;
}

bool UYSAIAbilityScoreFunction_Hp::GetInputValue(const FGameplayAbilityActorInfo* ActorInfo,
	const FYSTargetingActorCollections* TargetingActorCollections, float& OutRawInput) const
{
	if (ActorInfo == nullptr || TargetingActorCollections == nullptr)
	{
		return false;
	}

	if ( Subject == EYSScoreObjectType::Owner )
	{
		IYSBattleActor* BattleActor = Cast<IYSBattleActor>(ActorInfo->OwnerActor);
	
		if ( BattleActor == nullptr )
		{
			return false;
		}	
		
		OutRawInput = BattleActor->GetHpRatio();
		return true;
	}
 	
	AActor* BestTargetActor = TargetingActorCollections->GetBestTargetActor();

	if (IsValid(BestTargetActor) == false)
	{
		return false;
	}
	
	IYSBattleActor* TargetBattleActor = Cast<IYSBattleActor>(BestTargetActor);
	if (TargetBattleActor == nullptr)
	{
		return false;
	}

	OutRawInput = TargetBattleActor->GetHpRatio();
	return true;
}

const UYSAIAbilityScoreFunction_ConductorPermit* UYSAIAbilityScoreFunction_ConductorPermit::Find(const UGameplayAbility* Ability, EYSConductorPermit InPermit)
{
	const UYSGameplayAbility_AIBase* AIAbility = Cast<UYSGameplayAbility_AIBase>(Ability);

	if ( IsValid(AIAbility) == false )
	{
		return nullptr;
	}

	for ( const UYSAIAbilityScoreFunctionBase* Function : AIAbility->UtilityScore )
	{
		const UYSAIAbilityScoreFunction_ConductorPermit* PermitFunction = Cast<UYSAIAbilityScoreFunction_ConductorPermit>(Function);

		if ( IsValid(PermitFunction) && PermitFunction->Permit == InPermit )
		{
			return PermitFunction;
		}
	}

	return nullptr;
}

bool UYSAIAbilityScoreFunction_ConductorPermit::IsRequiredBy(const UGameplayAbility* Ability, EYSConductorPermit InPermit)
{
	return Find(Ability, InPermit) != nullptr;
}

bool UYSAIAbilityScoreFunction_ConductorPermit::AllowsEarlyRequest(const UGameplayAbility* Ability, EYSConductorPermit InPermit)
{
	const UYSAIAbilityScoreFunction_ConductorPermit* PermitFunction = Find(Ability, InPermit);
	return PermitFunction != nullptr && PermitFunction->bRequestBeforeArrival;
}

bool UYSAIAbilityScoreFunction_ConductorPermit::GetInputValue(const FGameplayAbilityActorInfo* ActorInfo,
	const FYSTargetingActorCollections* TargetingActorCollections, float& OutRawInput) const
{
	const AActor* Avatar = ActorInfo != nullptr ? ActorInfo->AvatarActor.Get() : nullptr;
	const UYSConductorSubsystem* Conductor = UYSConductorSubsystem::Get(Avatar);

	if ( IsValid(Conductor) == false || Conductor->HasPermit(Avatar, Permit) == false )
	{
		return false;
	}

	return Super::GetInputValue(ActorInfo, TargetingActorCollections, OutRawInput);
}

UYSAIAbilityScoreFunction_Angle::UYSAIAbilityScoreFunction_Angle()
{
	InputRange = FFloatInterval(0.f, 180.f);
}

bool UYSAIAbilityScoreFunction_Angle::GetInputValue(const FGameplayAbilityActorInfo* ActorInfo,
	const FYSTargetingActorCollections* TargetingActorCollections, float& OutRawInput) const
{
	if ( ActorInfo == nullptr || TargetingActorCollections == nullptr )
	{
		return false;
	}

	const AActor* OwnerActor = ActorInfo->OwnerActor.Get();
	const AActor* TargetActor = TargetingActorCollections->GetBestTargetActor();

	if ( IsValid(OwnerActor) == false || IsValid(TargetActor) == false )
	{
		return false;
	}

	const AActor* From = Subject == EYSScoreObjectType::Owner ? OwnerActor : TargetActor;
	const AActor* To = Subject == EYSScoreObjectType::Owner ? TargetActor : OwnerActor;
	const FVector Forward = From->GetActorForwardVector().GetSafeNormal2D();
	const FVector Direction = (To->GetActorLocation() - From->GetActorLocation()).GetSafeNormal2D();

	OutRawInput = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Forward, Direction), -1.f, 1.f)));
	return true;
}

bool UYSAIAbilityScoreFunction_MaxOf::GetInputValue(const FGameplayAbilityActorInfo* ActorInfo,
	const FYSTargetingActorCollections* TargetingActorCollections, float& OutRawInput) const
{
	float Best = 0.f;

	for ( const UYSAIAbilityScoreFunctionBase* Child : Children )
	{
		if ( IsValid(Child) == false )
		{
			continue;
		}

		Best = FMath::Max(Best, Child->GetScoreFactor(ActorInfo, TargetingActorCollections));
	}

	OutRawInput = FMath::Lerp(InputRange.Min, InputRange.Max, Best);
	return true;
}

bool UYSAIAbilityScoreFunction_BackTurn::GetInputValue(const FGameplayAbilityActorInfo* ActorInfo,
	const FYSTargetingActorCollections* TargetingActorCollections, float& OutRawInput) const
{
	const UYSAIPerceptionComponent* Perception = FindPerception(ActorInfo);
	float Angle = 0.f;

	if ( BackTurnAngle <= 0.f || IsValid(Perception) == false || Perception->GetBackTurnAngle(Angle) == false )
	{
		return false;
	}

	OutRawInput = Angle >= BackTurnAngle ? InputRange.Max : InputRange.Min;
	return true;
}

bool UYSAIAbilityScoreFunction_Linger::GetInputValue(const FGameplayAbilityActorInfo* ActorInfo,
	const FYSTargetingActorCollections* TargetingActorCollections, float& OutRawInput) const
{
	const UYSAIPerceptionComponent* Perception = FindPerception(ActorInfo);
	float Seconds = 0.f;

	if ( LingerTime <= 0.f || IsValid(Perception) == false || Perception->GetLingerSeconds(Seconds) == false )
	{
		return false;
	}

	OutRawInput = Seconds >= LingerTime ? InputRange.Max : InputRange.Min;
	return true;
}

bool UYSAIAbilityScoreFunction_OtherFight::GetInputValue(const FGameplayAbilityActorInfo* ActorInfo,
	const FYSTargetingActorCollections* TargetingActorCollections, float& OutRawInput) const
{
	const UYSAIPerceptionComponent* Perception = FindPerception(ActorInfo);
	float Seconds = 0.f;

	if ( OtherFightTime <= 0.f || IsValid(Perception) == false || Perception->GetOtherFightSeconds(Seconds) == false )
	{
		return false;
	}

	OutRawInput = Seconds >= OtherFightTime ? InputRange.Max : InputRange.Min;
	return true;
}
