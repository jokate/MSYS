// Fill out your copyright notice in the Description page of Project Settings.


#include "Ability/AIAbility/GameplayDebuggerCategory_Conductor.h"

#if WITH_GAMEPLAY_DEBUGGER_MENU
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"
#include "Data/YSConductorTuning.h"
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

	FString ToRequestText(const TArray<EYSConductorPermit>& Requests)
	{
		TArray<FString> Names;

		for ( const EYSConductorPermit Permit : Requests )
		{
			Names.Add(UEnum::GetDisplayValueAsText(Permit).ToString());
		}

		return FString::Join(Names, TEXT(" · "));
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
	DataPack.BeatCount = Conductor->CountHolders(EYSConductorPermit::Beat);
	DataPack.BeatCapacity = Tuning.GetPoolCapacity(EYSConductorPermit::Beat);
	DataPack.JabCount = Conductor->CountHolders(EYSConductorPermit::Jab);
	DataPack.JabCapacity = Tuning.GetPoolCapacity(EYSConductorPermit::Jab);
	DataPack.bJabEnabled = Tuning.bJabEnabled;

	for ( const FYSConductorMember& Member : Conductor->GetMembers() )
	{
		const APawn* Pawn = Member.Pawn.Get();

		if ( IsValid(Pawn) == false )
		{
			continue;
		}

		const FYSConductorPermitHolder* Beat = Conductor->FindHolder(Pawn, EYSConductorPermit::Beat);

		FRepData::FMemberDebug& Entry = DataPack.Members.AddDefaulted_GetRef();
		Entry.Name = Pawn->GetName();
		Entry.Location = Pawn->GetActorLocation();
		Entry.Attention = Member.Attention;
		Entry.bHasWaitPoint = Member.ClaimedWaitPoint.IsSet();
		Entry.bOnScreen = Member.bOnScreen;
		Entry.Requests = ToRequestText(Member.Requests);
		Entry.BeatPhase = ToPhaseCode(Beat);
		Entry.JabPhase = ToPhaseCode(Conductor->FindHolder(Pawn, EYSConductorPermit::Jab));
		Entry.bInterrupt = Beat != nullptr && Beat->bInterrupt;

		FString Label = FString::Printf(TEXT("주목도 %.2f"), Member.Attention);

		if ( Entry.BeatPhase != 0 )
		{
			Label += FString::Printf(TEXT("\n박자 %s%s"), ToPhaseText(Entry.BeatPhase), Entry.bInterrupt ? TEXT(" (끼어들기)") : TEXT(""));
		}

		if ( Entry.JabPhase != 0 )
		{
			Label += FString::Printf(TEXT("\n견제 %s"), ToPhaseText(Entry.JabPhase));
		}

		const FColor Color = Entry.BeatPhase != 0 ? FColor::Yellow : (Entry.JabPhase != 0 ? FColor::Orange : FColor::White);
		AddShape(FGameplayDebuggerShape::MakePoint(Entry.Location + FVector(0.f, 0.f, 120.f), 8.f, Color, Label));

		if ( Member.ClaimedWaitPoint.IsSet() )
		{
			AddShape(FGameplayDebuggerShape::MakeSegment(Entry.Location, Member.ClaimedWaitPoint.GetValue(), 1.f, FColor::Green));
			AddShape(FGameplayDebuggerShape::MakePoint(Member.ClaimedWaitPoint.GetValue(), 6.f, FColor::Green));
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

	CanvasContext.Printf(TEXT("공격 박자 {yellow}%d / %d{white}   견제 공격 %s%d / %d"),
		DataPack.BeatCount, DataPack.BeatCapacity,
		DataPack.bJabEnabled ? TEXT("{orange}") : TEXT("{grey}꺼짐 "), DataPack.JabCount, DataPack.JabCapacity);

	for ( const FRepData::FMemberDebug& Entry : DataPack.Members )
	{
		CanvasContext.Printf(TEXT("%s%s{white}  주목도 %.2f  %s%s%s  %s{yellow}%s{orange}%s"),
			Entry.BeatPhase != 0 ? TEXT("{yellow}") : TEXT("{white}"), *Entry.Name,
			Entry.Attention, Entry.bHasWaitPoint ? TEXT("대기 점") : TEXT("{grey}점 없음{white}"),
			Entry.Requests.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" 신청 %s"), *Entry.Requests),
			Entry.bOnScreen ? TEXT("") : TEXT(" {grey}화면 밖{white}"),
			Entry.bInterrupt ? TEXT("끼어들기 ") : TEXT(""),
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
		Ar << Entry.Requests;
		Ar << Entry.BeatPhase;
		Ar << Entry.JabPhase;
		Ar << Entry.bInterrupt;
	}
}

#endif
