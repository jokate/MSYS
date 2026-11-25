// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#if WITH_GAMEPLAY_DEBUGGER_MENU
#include "Runtime/GameplayDebugger/Public/GameplayDebuggerCategory.h"

/** 전투 지휘자 상태. 대기 자리 원 · 적마다 주목도 · 박자 주인 · 견제 공격 허락을 그린다. 디버그 대상과 상관없이 명단 전체를 본다. */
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
			int32 SlotIndex = INDEX_NONE;
			bool bOnScreen = false;
			bool bWaiting = false;
			// EYSPermitPhase + 1. 0 이면 허락 없음.
			uint8 BeatPhase = 0;
			uint8 JabPhase = 0;
			bool bInterrupt = false;
		};

		TArray<FMemberDebug> Members;
		int32 BeatCount = 0;
		int32 BeatCapacity = 0;
		int32 JabCount = 0;
		int32 JabCapacity = 0;
		bool bJabEnabled = false;

		void Serialize(FArchive& Ar);
	};
	FRepData DataPack;
};

#endif
