// Fill out your copyright notice in the Description page of Project Settings.


#include "Stage/YSOutpost.h"

#include "Engine/GameInstance.h"
#include "Subsystem/YSRunSubsystem.h"

void AYSOutpost::InitOutpost(int32 InOutpostIndex, const FYSOutpostPlacement& Placement)
{
	OutpostIndex = InOutpostIndex;
	OutpostRow = Placement.OutpostRow;
	bCompleted = Placement.bCompleted;
}

void AYSOutpost::Complete()
{
	UYSRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UYSRunSubsystem>() : nullptr;

	if ( bCompleted || Run == nullptr )
	{
		return;
	}

	if ( Run->CompleteOutpost(GetWorld(), OutpostIndex) == false )
	{
		return;
	}

	bCompleted = true;

	ReceiveCompleted();
}
