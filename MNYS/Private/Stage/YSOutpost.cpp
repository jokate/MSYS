// Fill out your copyright notice in the Description page of Project Settings.


#include "Stage/YSOutpost.h"

#include "Engine/GameInstance.h"
#include "Subsystem/YSRunSubsystem.h"

AYSOutpost::AYSOutpost()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AYSOutpost::InitOutpost(int32 InOutpostIndex, FName InOutpostRow)
{
	OutpostIndex = InOutpostIndex;
	OutpostRow = InOutpostRow;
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
