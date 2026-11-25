// Fill out your copyright notice in the Description page of Project Settings.


#include "Subsystem/Conductor/YSConductorMetrics.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
	const TCHAR* MetricsHeader = TEXT("시각(초),종류,적,합 간격(초),박자 결과,끼어들기,타겟 전환,피격 원인\n");

	const TCHAR* ToSwitchText(const TOptional<EYSTargetChangeReason>& Switch)
	{
		if ( Switch.IsSet() == false )
		{
			return TEXT("없음");
		}

		return Switch.GetValue() == EYSTargetChangeReason::Manual ? TEXT("수동") : TEXT("자동");
	}

	const TCHAR* ToBeatResult(const FYSConductorPermitHolder& Holder)
	{
		if ( Holder.Phase == EYSPermitPhase::Assigned )
		{
			return TEXT("회수");
		}

		if ( Holder.bHitPlayer )
		{
			return TEXT("맞음");
		}

		if ( Holder.bJustAvoided )
		{
			return TEXT("저스트");
		}

		return Holder.bDodged ? TEXT("회피") : TEXT("빗나감");
	}
}

void UYSConductorMetrics::RecordEnded(EYSConductorPermit Permit, const TArray<FYSConductorPermitHolder>& Ended, float Now) const
{
	if ( Permit != EYSConductorPermit::Beat )
	{
		return;
	}

	for ( const FYSConductorPermitHolder& Holder : Ended )
	{
		const FString Interval = Holder.BeatInterval >= 0.f ? FString::Printf(TEXT("%.2f"), Holder.BeatInterval) : FString();
		const TCHAR* Switch = Holder.bInterrupt ? ToSwitchText(Holder.TargetSwitch) : TEXT("");

		Append(FString::Printf(TEXT("%.2f,박자,%s,%s,%s,%s,%s,\n"),
			Now, *GetNameSafe(Holder.Owner.Get()), *Interval, ToBeatResult(Holder), Holder.bInterrupt ? TEXT("예") : TEXT("아니오"), Switch));
	}
}

void UYSConductorMetrics::RecordPlayerHit(const APawn* Attacker, const TCHAR* Cause, float Now) const
{
	Append(FString::Printf(TEXT("%.2f,피격,%s,,,,,%s\n"), Now, *GetNameSafe(Attacker), Cause));
}

void UYSConductorMetrics::Append(const FString& Row) const
{
	// 스테이지를 넘어 월드가 바뀌어도 같은 게임 인스턴스면 같은 파일에 잇는다.
	static TWeakObjectPtr<const UGameInstance> PathOwner;
	static FString Path;

	const UWorld* World = GetWorld();
	const UGameInstance* GameInstance = IsValid(World) ? World->GetGameInstance() : nullptr;

	if ( IsValid(GameInstance) == false )
	{
		return;
	}

	if ( PathOwner.Get() != GameInstance )
	{
		PathOwner = GameInstance;
		Path = FPaths::ProjectSavedDir() / TEXT("ConductorMetrics") / (FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S")) + TEXT(".csv"));
		FFileHelper::SaveStringToFile(MetricsHeader, *Path, FFileHelper::EEncodingOptions::ForceUTF8);
	}

	FFileHelper::SaveStringToFile(Row, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
}
