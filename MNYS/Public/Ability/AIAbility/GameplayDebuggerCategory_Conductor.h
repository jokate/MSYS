// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#if WITH_GAMEPLAY_DEBUGGER_MENU
#include "Runtime/GameplayDebugger/Public/GameplayDebuggerCategory.h"

/** 전투 지휘자 상태. 알린 대기 점 · 적마다 진행 중인 공격을 그린다. 디버그 대상과 상관없이 명단 전체를 본다. */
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
			bool bHasWaitPoint = false;
			FString Attack;
		};

		TArray<FMemberDebug> Members;

		void Serialize(FArchive& Ar);
	};
	FRepData DataPack;
};

#endif
