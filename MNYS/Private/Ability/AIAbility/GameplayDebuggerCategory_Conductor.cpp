// Fill out your copyright notice in the Description page of Project Settings.


#include "Ability/AIAbility/GameplayDebuggerCategory_Conductor.h"

#if WITH_GAMEPLAY_DEBUGGER_MENU
#include "AIController.h"
#include "GameFramework/PlayerController.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISense_Team.h"
#include "Subsystem/YSConductorSubsystem.h"

namespace
{
	FVector GetTeamStimulusLocation(const APawn* Pawn)
	{
		const AAIController* Controller = Pawn->GetController<AAIController>();

		if ( IsValid(Controller) == false || IsValid(Controller->GetAIPerceptionComponent()) == false )
		{
			return FAISystem::InvalidLocation;
		}

		// 보낸 본인의 퍼셉션에도 Team 자극이 저장된다.
		const FActorPerceptionInfo* Info = Controller->GetAIPerceptionComponent()->GetActorInfo(*Pawn);
		return Info != nullptr ? Info->GetStimulusLocation(UAISense::GetSenseID<UAISense_Team>()) : FAISystem::InvalidLocation;
	}
}

FGameplayDebuggerCategory_Conductor::FGameplayDebuggerCategory_Conductor()
{
	SetDataPackReplication<FRepData>(&DataPack);
	CollectDataInterval = 0.1f;
}

void FGameplayDebuggerCategory_Conductor::CollectData(APlayerController* OwnerPC, AActor* DebugActor)
{
	DataPack = FRepData();

	const UYSConductorSubsystem* Conductor = UYSConductorSubsystem::Get(OwnerPC);

	if ( IsValid(Conductor) == false )
	{
		return;
	}

	for ( const FYSConductorMember& Member : Conductor->GetMembers() )
	{
		const APawn* Pawn = Member.Pawn.Get();

		if ( IsValid(Pawn) == false )
		{
			continue;
		}

		const FVector WaitPoint = GetTeamStimulusLocation(Pawn);

		FRepData::FMemberDebug& Entry = DataPack.Members.AddDefaulted_GetRef();
		Entry.Name = Pawn->GetName();
		Entry.Location = Pawn->GetActorLocation();
		Entry.bHasWaitPoint = FAISystem::IsValidLocation(WaitPoint);
		Entry.Attack = Member.Attack.IsSet() ? Member.Attack->AbilityName : FString();

		const FColor Color = Entry.Attack.IsEmpty() ? FColor::White : FColor::Yellow;
		AddShape(FGameplayDebuggerShape::MakePoint(Entry.Location + FVector(0.f, 0.f, 120.f), 8.f, Color, Entry.Attack));

		if ( Entry.bHasWaitPoint )
		{
			AddShape(FGameplayDebuggerShape::MakeSegment(Entry.Location, WaitPoint, 1.f, FColor::Green));
			AddShape(FGameplayDebuggerShape::MakePoint(WaitPoint, 6.f, FColor::Green));
		}
	}
}

void FGameplayDebuggerCategory_Conductor::DrawData(APlayerController* OwnerPC, FGameplayDebuggerCanvasContext& CanvasContext)
{
	if ( DataPack.Members.Num() == 0 )
	{
		CanvasContext.Printf(TEXT("{grey}전투 지휘자 명단이 비었다 (상태 트리에 「대기 자리 읽기」 평가자가 있는지 본다)"));
		return;
	}

	for ( const FRepData::FMemberDebug& Entry : DataPack.Members )
	{
		CanvasContext.Printf(TEXT("%s%s{white}  %s  {yellow}%s"),
			Entry.Attack.IsEmpty() ? TEXT("{white}") : TEXT("{yellow}"), *Entry.Name,
			Entry.bHasWaitPoint ? TEXT("대기 점") : TEXT("{grey}점 없음{white}"), *Entry.Attack);
	}
}

TSharedRef<FGameplayDebuggerCategory> FGameplayDebuggerCategory_Conductor::MakeInstance()
{
	return MakeShareable(new FGameplayDebuggerCategory_Conductor());
}

void FGameplayDebuggerCategory_Conductor::FRepData::Serialize(FArchive& Ar)
{
	int32 NumMembers = Members.Num();
	Ar << NumMembers;

	if ( Ar.IsLoading() )
	{
		Members.SetNum(NumMembers);
	}

	for ( FMemberDebug& Entry : Members )
	{
		Ar << Entry.Name;
		Ar << Entry.Location;
		Ar << Entry.bHasWaitPoint;
		Ar << Entry.Attack;
	}
}

#endif
