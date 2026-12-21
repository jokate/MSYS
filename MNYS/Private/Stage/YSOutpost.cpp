// Fill out your copyright notice in the Description page of Project Settings.


#include "Stage/YSOutpost.h"

#include "Engine/GameInstance.h"
#include "YSDeveloperSettings.h"
#include "Data/YSDataStruct.h"
#include "Subsystem/YSConductorSubsystem.h"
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

	if ( UYSConductorSubsystem* Conductor = UYSConductorSubsystem::Get(this) )
	{
		Conductor->ClearProfileOverride(this);
	}

	ReceiveCompleted();
}

void AYSOutpost::BeginPlay()
{
	Super::BeginPlay();

	const UDataTable* Table = GetDefault<UYSDeveloperSettings>()->GetOutpostTable();
	const FYSOutpostDefinition* Definition = Table != nullptr ? Table->FindRow<FYSOutpostDefinition>(OutpostRow, TEXT("AYSOutpost"), false) : nullptr;
	UYSConductorSubsystem* Conductor = UYSConductorSubsystem::Get(this);

	if ( Definition == nullptr || Definition->PressureProfile == EYSConductorProfile::Surround || IsValid(Conductor) == false )
	{
		return;
	}

	Conductor->SetProfileOverride(this, Definition->PressureProfile);
}

void AYSOutpost::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if ( UYSConductorSubsystem* Conductor = UYSConductorSubsystem::Get(this) )
	{
		Conductor->ClearProfileOverride(this);
	}

	Super::EndPlay(EndPlayReason);
}
