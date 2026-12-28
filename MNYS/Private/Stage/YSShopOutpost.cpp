// Fill out your copyright notice in the Description page of Project Settings.


#include "Stage/YSShopOutpost.h"

#include "Engine/GameInstance.h"
#include "Subsystem/YSRunSubsystem.h"

TConstArrayView<FYSItemStack> AYSShopOutpost::GetStock() const
{
	const UYSRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UYSRunSubsystem>() : nullptr;
	const TArray<FYSItemStack>* Stock = Run ? Run->FindOutpostStock(GetWorld(), GetOutpostIndex()) : nullptr;

	return Stock ? TConstArrayView<FYSItemStack>(*Stock) : TConstArrayView<FYSItemStack>();
}

EYSBuyBlock AYSShopOutpost::GetBuyBlock(int32 StockIndex) const
{
	const UYSRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UYSRunSubsystem>() : nullptr;
	return Run ? Run->GetOutpostBuyBlock(GetWorld(), GetOutpostIndex(), StockIndex) : EYSBuyBlock::NotForSale;
}

bool AYSShopOutpost::Buy(int32 StockIndex)
{
	UYSRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UYSRunSubsystem>() : nullptr;

	if ( Run == nullptr || Run->BuyOutpostStock(GetWorld(), GetOutpostIndex(), StockIndex) == false )
	{
		return false;
	}

	// 이미 처리한 거점이면 아무 일도 하지 않는다.
	Complete();
	return true;
}
