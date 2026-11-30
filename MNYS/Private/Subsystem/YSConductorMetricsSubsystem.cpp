// Fill out your copyright notice in the Description page of Project Settings.


#include "Subsystem/YSConductorMetricsSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

UYSConductorMetricsSubsystem* UYSConductorMetricsSubsystem::Get(const UObject* WorldContextObject)
{
	if ( IsValid(WorldContextObject) == false )
	{
		return nullptr;
	}

	const UWorld* World = WorldContextObject->GetWorld();
	const UGameInstance* GameInstance = IsValid(World) ? World->GetGameInstance() : nullptr;
	return IsValid(GameInstance) ? GameInstance->GetSubsystem<UYSConductorMetricsSubsystem>() : nullptr;
}

bool UYSConductorMetricsSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
#if UE_BUILD_SHIPPING
	return false;
#else
	return Super::ShouldCreateSubsystem(Outer);
#endif
}

void UYSConductorMetricsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	FString FileName = FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S"));
	const FWorldContext* WorldContext = GetGameInstance()->GetWorldContext();

	// PIE 창 여럿은 같은 초에 만들어질 수 있다. 창 번호로 가른다.
	if ( WorldContext != nullptr && WorldContext->PIEInstance != INDEX_NONE )
	{
		FileName += FString::Printf(TEXT("-PIE%d"), WorldContext->PIEInstance);
	}

	Path = FPaths::ProjectSavedDir() / TEXT("ConductorMetrics") / (FileName + TEXT(".csv"));
}

void UYSConductorMetricsSubsystem::Deinitialize()
{
	Flush();

	Super::Deinitialize();
}

void UYSConductorMetricsSubsystem::AddRow(const TCHAR* InHeader, FString&& Row)
{
	Header = InHeader;
	PendingRows.Add(MoveTemp(Row));
}

void UYSConductorMetricsSubsystem::Flush()
{
	if ( PendingRows.Num() == 0 )
	{
		return;
	}

	const bool bNewFile = IFileManager::Get().FileExists(*Path) == false;
	const FString Rows = (bNewFile ? Header : FString()) + FString::Join(PendingRows, TEXT(""));
	PendingRows.Reset();

	if ( bNewFile )
	{
		FFileHelper::SaveStringToFile(Rows, *Path, FFileHelper::EEncodingOptions::ForceUTF8);
		return;
	}

	FFileHelper::SaveStringToFile(Rows, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
}
