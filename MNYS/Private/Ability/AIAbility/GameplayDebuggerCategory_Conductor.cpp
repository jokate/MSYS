// Fill out your copyright notice in the Description page of Project Settings.


#include "Ability/AIAbility/GameplayDebuggerCategory_Conductor.h"

#if WITH_GAMEPLAY_DEBUGGER_MENU
#include "AIController.h"
#include "AI/YSAIController.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"
#include "Data/YSConductorTuning.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISense_Team.h"
#include "Subsystem/YSConductorSubsystem.h"

namespace
{
	uint8 ToPhaseCode(const FYSConductorPermitHolder* Holder)
	{
		return Holder != nullptr ? static_cast<uint8>(Holder->Phase) + 1 : 0;
	}

	const TCHAR* ToPhaseText(uint8 PhaseCode)
	{
		switch (static_cast<EYSPermitPhase>(PhaseCode - 1))
		{
		case EYSPermitPhase::Assigned:
			return TEXT("배정됨");
		case EYSPermitPhase::Attacking:
			return TEXT("치는 중");
		case EYSPermitPhase::Recovering:
			return TEXT("회복");
		default:
			return TEXT("");
		}
	}

	FString ToRequestText(const TMap<EYSConductorPermit, float>& Requests)
	{
		TArray<FString> Names;

		for ( const TPair<EYSConductorPermit, float>& Request : Requests )
		{
			Names.Add(UEnum::GetDisplayValueAsText(Request.Key).ToString());
		}

		return FString::Join(Names, TEXT(" · "));
	}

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

	const UYSConductorTuning& Tuning = Conductor->GetTuning();
	DataPack.BeatCount = Conductor->CountOccupied(EYSConductorPermit::Beat);
	DataPack.BeatCapacity = Tuning.GetPoolCapacity(Conductor->GetProfile(), EYSConductorPermit::Beat);
	DataPack.JabCount = Conductor->CountOccupied(EYSConductorPermit::Jab);
	DataPack.JabCapacity = Tuning.GetPoolCapacity(Conductor->GetProfile(), EYSConductorPermit::Jab);
	DataPack.Profile = UEnum::GetDisplayValueAsText(Conductor->GetProfile()).ToString();
	DataPack.RangedCount = Conductor->CountOccupied(EYSConductorPermit::Ranged);
	DataPack.RangedCapacity = Tuning.GetPoolCapacity(Conductor->GetProfile(), EYSConductorPermit::Ranged);
	DataPack.SpecialCount = Conductor->CountOccupied(EYSConductorPermit::Special);
	DataPack.SpecialCapacity = Tuning.GetPoolCapacity(Conductor->GetProfile(), EYSConductorPermit::Special);
	DataPack.bJabEnabled = Tuning.bJabEnabled;

	for ( const FYSConductorMember& Member : Conductor->GetMembers() )
	{
		const APawn* Pawn = Member.Pawn.Get();

		if ( IsValid(Pawn) == false )
		{
			continue;
		}

		const FYSConductorPermitHolder* Beat = Conductor->FindHolder(Pawn, EYSConductorPermit::Beat);
		const FVector WaitPoint = GetTeamStimulusLocation(Pawn);

		FRepData::FMemberDebug& Entry = DataPack.Members.AddDefaulted_GetRef();
		Entry.Name = Pawn->GetName();
		Entry.Location = Pawn->GetActorLocation();
		Entry.Attention = Member.Attention;
		Entry.bHasWaitPoint = FAISystem::IsValidLocation(WaitPoint);
		Entry.bOnScreen = Member.bOnScreen;

		const AYSAIController* MemberController = Cast<AYSAIController>(Pawn->GetController());
		Entry.bArrived = IsValid(MemberController) == false || MemberController->IsArrived();
		Entry.Requests = ToRequestText(Member.Requests);
		Entry.BeatPhase = ToPhaseCode(Beat);
		Entry.JabPhase = ToPhaseCode(Conductor->FindHolder(Pawn, EYSConductorPermit::Jab));

		FString Label = FString::Printf(TEXT("주목도 %.2f"), Member.Attention);

		if ( Entry.BeatPhase != 0 )
		{
			Label += FString::Printf(TEXT("\n박자 %s"), ToPhaseText(Entry.BeatPhase));
		}

		if ( Entry.JabPhase != 0 )
		{
			Label += FString::Printf(TEXT("\n견제 %s"), ToPhaseText(Entry.JabPhase));
		}

		const FColor Color = Entry.BeatPhase != 0 ? FColor::Yellow : (Entry.JabPhase != 0 ? FColor::Orange : FColor::White);
		AddShape(FGameplayDebuggerShape::MakePoint(Entry.Location + FVector(0.f, 0.f, 120.f), 8.f, Color, Label));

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

	CanvasContext.Printf(TEXT("프로필 {cyan}%s{white}   공격 박자 {yellow}%d / %d{white}   견제 공격 %s%d / %d{white}   원거리 %d / %d   특수 %d / %d"),
		*DataPack.Profile, DataPack.BeatCount, DataPack.BeatCapacity,
		DataPack.bJabEnabled ? TEXT("{orange}") : TEXT("{grey}꺼짐 "), DataPack.JabCount, DataPack.JabCapacity,
		DataPack.RangedCount, DataPack.RangedCapacity, DataPack.SpecialCount, DataPack.SpecialCapacity);

	for ( const FRepData::FMemberDebug& Entry : DataPack.Members )
	{
		CanvasContext.Printf(TEXT("%s%s{white}  주목도 %.2f  %s%s%s%s  {yellow}%s{orange}%s"),
			Entry.BeatPhase != 0 ? TEXT("{yellow}") : TEXT("{white}"), *Entry.Name,
			Entry.Attention, Entry.bHasWaitPoint ? TEXT("대기 점") : TEXT("{grey}점 없음{white}"),
			Entry.bArrived ? TEXT("") : TEXT(" {grey}미도착{white}"),
			Entry.Requests.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" 신청 %s"), *Entry.Requests),
			Entry.bOnScreen ? TEXT("") : TEXT(" {grey}화면 밖{white}"),
			Entry.BeatPhase != 0 ? *FString::Printf(TEXT(" 박자 %s"), ToPhaseText(Entry.BeatPhase)) : TEXT(""),
			Entry.JabPhase != 0 ? *FString::Printf(TEXT(" 견제 %s"), ToPhaseText(Entry.JabPhase)) : TEXT(""));
	}

	UCanvas* Canvas = CanvasContext.Canvas.Get();

	if ( IsValid(OwnerPC) == false || IsValid(Canvas) == false )
	{
		return;
	}

	// 화면 밖 견제 공격의 예고. 소리 애셋이 없어 시험판은 화면 가장자리 표시로 대신한다.
	FVector ViewLocation;
	FRotator ViewRotation;
	OwnerPC->GetPlayerViewPoint(ViewLocation, ViewRotation);

	const FVector2D Center(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f);
	const float Margin = 40.f;

	for ( const FRepData::FMemberDebug& Entry : DataPack.Members )
	{
		if ( Entry.bOnScreen || static_cast<EYSPermitPhase>(Entry.JabPhase - 1) != EYSPermitPhase::Attacking )
		{
			continue;
		}

		const float RelativeYaw = FMath::DegreesToRadians(FRotator::NormalizeAxis((Entry.Location - ViewLocation).Rotation().Yaw - ViewRotation.Yaw));
		const FVector2D Direction(FMath::Sin(RelativeYaw), -FMath::Cos(RelativeYaw));
		const float Scale = FMath::Min((Center.X - Margin) / FMath::Max(FMath::Abs(Direction.X), KINDA_SMALL_NUMBER),
			(Center.Y - Margin) / FMath::Max(FMath::Abs(Direction.Y), KINDA_SMALL_NUMBER));
		const FVector2D EdgePoint = Center + Direction * Scale;

		CanvasContext.PrintAt(EdgePoint.X, EdgePoint.Y, FColor::Orange, TEXT("◆ 견제"));
	}
}

TSharedRef<FGameplayDebuggerCategory> FGameplayDebuggerCategory_Conductor::MakeInstance()
{
	return MakeShareable(new FGameplayDebuggerCategory_Conductor());
}

void FGameplayDebuggerCategory_Conductor::FRepData::Serialize(FArchive& Ar)
{
	Ar << BeatCount;
	Ar << BeatCapacity;
	Ar << JabCount;
	Ar << JabCapacity;
	Ar << bJabEnabled;
	Ar << Profile;
	Ar << RangedCount;
	Ar << RangedCapacity;
	Ar << SpecialCount;
	Ar << SpecialCapacity;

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
		Ar << Entry.Attention;
		Ar << Entry.bHasWaitPoint;
		Ar << Entry.bOnScreen;
		Ar << Entry.bArrived;
		Ar << Entry.Requests;
		Ar << Entry.BeatPhase;
		Ar << Entry.JabPhase;
	}
}

#endif
