// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/StateTree/Evaluator/YSStateTreeEvaluator.h"

#include "StateTreeExecutionContext.h"
#include "AI/YSAIController.h"
#include "AI/Component/YSAIAbilitySystemComponent.h"
#include "AI/Component/YSAIPerceptionComponent.h"
#include "General/YSStruct.h"
#include "Ability/AIAbility/YSGameplayAbility_AIBase.h"
#include "Data/YSConductorTuning.h"
#include "Subsystem/YSConductorSubsystem.h"

void FYSStateTreeEvaluatorTarget::Tick(FStateTreeExecutionContext& Context, float DeltaTime) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData<FInstanceDataType>(*this);
	InstanceData.BestTarget = nullptr;
	InstanceData.SkillTargets.Reset();

	const TSharedPtr<FYSTargetingActorCollections> Targeting = UYSAIPerceptionComponent::GetTargetingCollection(Cast<AActor>(Context.GetOwner()));

	if (Targeting.IsValid() == false)
	{
		return;
	}
	
	InstanceData.BestTarget = Targeting->GetBestTargetActor();
	
	for (AActor* Target : Targeting->GetSkillTargetActors())
	{
		InstanceData.SkillTargets.Add(Target);
	}
}

void FYSStateTreeEvaluatorTarget::TreeStop(FStateTreeExecutionContext& Context) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData<FInstanceDataType>(*this);
	
	InstanceData.SkillTargets.Reset();
	InstanceData.BestTarget = nullptr;
}

void FYSStateTreeEvaluatorAbilityActivation::Tick(FStateTreeExecutionContext& Context, float DeltaTime) const
{
	// 폰 · ASC 를 못 찾은 틱에도 앞 틱 결과가 남지 않게 먼저 비운다.
	FInstanceDataType& InstanceData = Context.GetInstanceData<FInstanceDataType>(*this);
	InstanceData = FInstanceDataType();

	const AYSAIController* AIController = Cast<AYSAIController>(Context.GetOwner());
	UYSAIAbilitySystemComponent* AIASC = Cast<UYSAIAbilitySystemComponent>(UYSAbilitySystemComponent::Get(IsValid(AIController) ? AIController->GetPawn() : nullptr));

	if ( IsValid(AIASC) == false )
	{
		return;
	}

	const FYSAIAbilitySelection& Selection = AIASC->GetAbilitySelection();
	InstanceData.bIsAbilityActive = Selection.Scores.ContainsByPredicate([](const FYSAIAbilityScore& Score) { return Score.bIsActive; });

	// 쓸 수 있는 스킬이 없을 때 쓰는 값이라 아래 Best 검사보다 먼저 낸다.
	if ( Selection.GetIntended() != nullptr )
	{
		const FYSAIExecuteRange& Range = Selection.IntendedRange;
		InstanceData.MoveIntent = Range.GetWalkDistance(Selection.TargetDistance) > 0.f ? EYSAIMoveIntent::Approach : EYSAIMoveIntent::Hold;
		InstanceData.ApproachRadius = Range.GetApproachRadius(UYSConductorTuning::Get()->ApproachMargin);
	}

	const FYSAIAbilityScore* Best = Selection.GetBest();

	if ( Best == nullptr )
	{
		return;
	}

	InstanceData.bIsEnableActivateAbility = true;
	InstanceData.BestAbilitySpecHandle = Best->Handle;
	InstanceData.EnvQueryInstance = Best->Ability->GetQueryToReposition();
}

namespace
{
	APawn* GetControlledPawn(const FStateTreeExecutionContext& Context)
	{
		const AController* Controller = Cast<AController>(Context.GetOwner());
		return IsValid(Controller) ? Controller->GetPawn() : nullptr;
	}
}

void FYSStateTreeEvaluatorConductorSlot::TreeStart(FStateTreeExecutionContext& Context) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData<FInstanceDataType>(*this);
	UYSConductorSubsystem* Conductor = UYSConductorSubsystem::Get(Context.GetWorld());

	if ( IsValid(Conductor) == false )
	{
		return;
	}

	InstanceData.RegisteredPawn = GetControlledPawn(Context);
	Conductor->Register(InstanceData.RegisteredPawn.Get());
}

void FYSStateTreeEvaluatorConductorSlot::TreeStop(FStateTreeExecutionContext& Context) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData<FInstanceDataType>(*this);
	UYSConductorSubsystem* Conductor = UYSConductorSubsystem::Get(Context.GetWorld());

	if ( IsValid(Conductor) == false )
	{
		return;
	}

	Conductor->Unregister(InstanceData.RegisteredPawn.Get());
	InstanceData.RegisteredPawn.Reset();
}
