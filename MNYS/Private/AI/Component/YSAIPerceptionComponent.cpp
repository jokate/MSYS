// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Component/YSAIPerceptionComponent.h"

#include "AI/YSAIController.h"
#include "EngineUtils.h"
#include "Perception/AIPerceptionSystem.h"
#include "Perception/AISense_Damage.h"
#include "Perception/AISense_Hearing.h"
#include "Perception/AISense_Sight.h"
#include "YSBattleActor.h"

namespace
{
	bool IsWithinAngle(const FVector& Direction, const FVector& ToMe, float HalfAngle)
	{
		const FVector Direction2D = Direction.GetSafeNormal2D();

		if ( Direction2D.IsNearlyZero() )
		{
			return false;
		}

		return FVector::DotProduct(Direction2D, ToMe.GetSafeNormal2D()) >= FMath::Cos(FMath::DegreesToRadians(HalfAngle));
	}
}

UYSAIPerceptionComponent::UYSAIPerceptionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

UYSAIPerceptionComponent* UYSAIPerceptionComponent::Find(const AActor* Actor)
{
	if (IsValid(Actor) == false )
	{
		return nullptr;
	}

	const AYSAIController* AIController = Cast<AYSAIController>(Actor);
	if ( AIController == nullptr )
	{
		AIController = Actor->GetInstigatorController<AYSAIController>();
	}

	if (IsValid(AIController) == false || IsValid(AIController->MainPerceptionComponent) == false )
	{
		return nullptr;
	}

	return AIController->MainPerceptionComponent;
}

TSharedPtr<FYSTargetingActorCollections> UYSAIPerceptionComponent::GetTargetingCollection(const AActor* Actor)
{
	const UYSAIPerceptionComponent* Perception = Find(Actor);
	return IsValid(Perception) ? Perception->GetTargetingActorCollections() : nullptr;
}

AActor* UYSAIPerceptionComponent::GetBestTarget(const AActor* Actor)
{
	const TSharedPtr<FYSTargetingActorCollections> TargetingCollections = GetTargetingCollection(Actor);
	return TargetingCollections.IsValid() ? TargetingCollections->GetBestTargetActor() : nullptr;
}

void UYSAIPerceptionComponent::ForgetDeadActor(AActor* DeadActor)
{
	if ( IsValid(DeadActor) == false )
	{
		return;
	}

	UWorld* World = DeadActor->GetWorld();

	// 앞으로 아무 감각에도 잡히지 않게 한다. 자동 등록된 폰도 여기서 빠진다.
	if ( UAIPerceptionSystem* PerceptionSystem = UAIPerceptionSystem::GetCurrent(World) )
	{
		PerceptionSystem->UnregisterSource(*DeadActor);
	}

	// 이미 기억한 자극은 MaxAge 동안 남으므로 지금 잊게 한다.
	for ( TActorIterator<AYSAIController> It(World); It; ++It )
	{
		UYSAIPerceptionComponent* Perception = It->MainPerceptionComponent;

		if ( IsValid(Perception) == false )
		{
			continue;
		}

		Perception->ForgetActor(DeadActor);

		const TSharedPtr<FYSTargetingActorCollections>& Targeting = Perception->GetTargetingActorCollections();

		if ( Targeting.IsValid() && Targeting->GetBestTargetActor() == DeadActor )
		{
			Targeting->ResetBestTargetActor();
		}
	}
}

bool UYSAIPerceptionComponent::IsAnyoneEngagedWith(const AActor* Target)
{
	if ( IsValid(Target) == false )
	{
		return false;
	}

	for ( TActorIterator<AYSAIController> It(Target->GetWorld()); It; ++It )
	{
		const UYSAIPerceptionComponent* Perception = It->MainPerceptionComponent;

		if ( IsValid(Perception) && Perception->IsEngagedWith(*Target) )
		{
			return true;
		}
	}

	return false;
}

bool UYSAIPerceptionComponent::IsEngagedWith(const AActor& Target) const
{
	const IYSBattleActor* BattleActor = Cast<IYSBattleActor>(GetControlledPawn());

	if ( BattleActor == nullptr || BattleActor->IsDead() )
	{
		return false;
	}

	// BestTarget 은 놓친 뒤에도 남고, 교대로 숨은 대원을 가리키기도 해서 쓰지 않는다.
	const FActorPerceptionInfo* Info = GetActorInfo(Target);
	return Info != nullptr && Info->bIsHostile && Info->HasAnyKnownStimulus();
}

bool UYSAIPerceptionComponent::MatchesAffiliation(const FActorPerceptionInfo& Info, EYSPerceptionAffiliation Affiliation)
{
	switch (Affiliation)
	{
		case EYSPerceptionAffiliation::Hostile:  return Info.bIsHostile;
		case EYSPerceptionAffiliation::Friendly: return Info.bIsFriendly;
		case EYSPerceptionAffiliation::Neutral:  return Info.bIsHostile == false && Info.bIsFriendly == false;
		default: return true;
	}
}


void UYSAIPerceptionComponent::BeginPlay()
{
	Super::BeginPlay();

	OnTargetPerceptionUpdated.AddDynamic(this, &UYSAIPerceptionComponent::OnPerceptionUpdated_Callback);
	OnTargetPerceptionForgotten.AddDynamic(this, &UYSAIPerceptionComponent::OnActorForgotten);
}

void UYSAIPerceptionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	TargetingActorCollections = nullptr;
	Super::EndPlay(EndPlayReason);
}


void UYSAIPerceptionComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                             FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	UpdateOpeningTrack();
}

bool UYSAIPerceptionComponent::GetBackTurnAngle(float& OutAngle) const
{
	const AActor* Target = GetTrackedTarget();
	const APawn* Pawn = GetControlledPawn();

	if ( IsValid(Target) == false || IsValid(Pawn) == false )
	{
		return false;
	}

	const FVector ToMe = (Pawn->GetActorLocation() - Target->GetActorLocation()).GetSafeNormal2D();
	const FVector Forward = Target->GetActorForwardVector().GetSafeNormal2D();
	OutAngle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Forward, ToMe), -1.f, 1.f)));
	return true;
}

bool UYSAIPerceptionComponent::GetLingerSeconds(float& OutSeconds) const
{
	if ( IsValid(GetTrackedTarget()) == false )
	{
		return false;
	}

	OutSeconds = LingerStartTime < 0.f ? 0.f : GetWorld()->GetTimeSeconds() - LingerStartTime;
	return true;
}

bool UYSAIPerceptionComponent::GetOtherFightSeconds(float& OutSeconds) const
{
	const AActor* Target = GetTrackedTarget();

	if ( IsValid(Target) == false || LastEngagedTime < 0.f )
	{
		return false;
	}

	float DamageAge = TNumericLimits<float>::Max();
	const FActorPerceptionInfo* Info = GetActorInfo(*Target);
	const FAISenseID DamageSense = UAISense::GetSenseID<UAISense_Damage>();

	if ( Info != nullptr && Info->LastSensedStimuli.IsValidIndex(DamageSense) && Info->LastSensedStimuli[DamageSense].IsValid() )
	{
		DamageAge = Info->LastSensedStimuli[DamageSense].GetAge();
	}

	OutSeconds = FMath::Min(GetWorld()->GetTimeSeconds() - LastEngagedTime, DamageAge);
	return true;
}

void UYSAIPerceptionComponent::UpdateOpeningTrack()
{
	const APawn* Pawn = GetControlledPawn();

	if ( IsValid(Pawn) == false || TargetingActorCollections.IsValid() == false )
	{
		ClearOpeningTrack();
		return;
	}

	AActor* Target = TargetingActorCollections->GetBestTargetActor();

	if ( IsValid(Target) == false )
	{
		ClearOpeningTrack();
		return;
	}

	const FActorPerceptionInfo* Info = GetActorInfo(*Target);

	if ( Info == nullptr || Info->IsSenseActive(UAISense::GetSenseID<UAISense_Sight>()) == false )
	{
		ClearOpeningTrack();
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();

	if ( TrackedTarget.Get() != Target )
	{
		ClearOpeningTrack();
		TrackedTarget = Target;
		// 감지한 순간부터 방치 시간을 센다.
		LastEngagedTime = Now;
	}

	const FVector ToMe = Pawn->GetActorLocation() - Target->GetActorLocation();

	if ( ToMe.Size2D() > LingerDistance )
	{
		LingerStartTime = -1.f;
	}
	else if ( LingerStartTime < 0.f )
	{
		LingerStartTime = Now;
	}

	if ( IsWithinAngle(Target->GetActorForwardVector(), ToMe, EngagedHalfAngle) || IsWithinAngle(Target->GetVelocity(), ToMe, EngagedHalfAngle) )
	{
		LastEngagedTime = Now;
	}
}

void UYSAIPerceptionComponent::ClearOpeningTrack()
{
	TrackedTarget = nullptr;
	LingerStartTime = -1.f;
	LastEngagedTime = -1.f;
}

APawn* UYSAIPerceptionComponent::GetControlledPawn() const
{
	const AController* Controller = Cast<AController>(GetOwner());
	return IsValid(Controller) ? Controller->GetPawn() : nullptr;
}

const AActor* UYSAIPerceptionComponent::GetTrackedTarget() const
{
	return TrackedTarget.Get();
}


void UYSAIPerceptionComponent::OnPerceptionUpdated_Callback(AActor* Actor, FAIStimulus Stimulus)
{

}
void UYSAIPerceptionComponent::OnActorForgotten(AActor* Actor)
{
}

