// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#if WITH_GAMEPLAY_DEBUGGER_MENU
#include "Runtime/GameplayDebugger/Public/GameplayDebuggerCategory.h"

/** 전투 지휘자 상태. 알린 대기 점 · 적마다 주목도 · 신청 · 박자 주인 · 견제 공격 허락을 그린다. 디버그 대상과 상관없이 명단 전체를 본다. */
class MNYS_API FGameplayDebuggerCategory_Conductor : public FGameplayDebuggerCategory
{
public:
	FGameplayDebuggerCategory_Conductor();

	virtual void CollectData(APlayerController* OwnerPC, AActor* DebugActor) override;
	virtual void DrawData(APlayerController* OwnerPC, FGameplayDebuggerCanvasContext& CanvasContext) override;

	static TSharedRef<FGameplayDebuggerCategory> MakeInstance();

protected :
	struct FRepData
	{
		struct FMemberDebug
		{
			FString Name;
			FVector Location = FVector::ZeroVector;
			float Attention = 0.f;
			bool bHasWaitPoint = false;
			bool bOnScreen = false;
			bool bArrived = true;
			FString Requests;
			// EYSPermitPhase + 1. 0 이면 허락 없음.
			uint8 BeatPhase = 0;
			uint8 JabPhase = 0;
		};

		TArray<FMemberDebug> Members;
		int32 BeatCount = 0;
		int32 BeatCapacity = 0;
		int32 JabCount = 0;
		int32 JabCapacity = 0;
		bool bJabEnabled = false;
		FString Profile;
		int32 RangedCount = 0;
		int32 RangedCapacity = 0;
		int32 SpecialCount = 0;
		int32 SpecialCapacity = 0;

		void Serialize(FArchive& Ar);
	};
	FRepData DataPack;
};

#endif
