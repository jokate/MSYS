#pragma once

#include "CoreMinimal.h"
#include "Blueprint/DragDropOperation.h"
#include "Parts/YSPartTypes.h"
#include "YSPartDragOperation.generated.h"

/** 끌고 있는 파츠의 원래 자리. 놓은 칸과 맞바꾼다. */
UCLASS()
class MNYS_API UYSPartDragOperation : public UDragDropOperation
{
	GENERATED_BODY()

public :
	FYSPartLocation From;
};
