#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "YSInteractableObject.generated.h"

class AYSPlayerController;

UINTERFACE(meta = (CannotImplementInterfaceInBlueprint))
class UYSInteractableObject : public UInterface
{
	GENERATED_BODY()
};

/**
 * 플레이어가 다가가 G 로 누르는 대상. 플레이어 컨트롤러는 대상을 이 인터페이스로만 안다.
 * 폰과 겹치는 프리미티브 컴포넌트가 이것을 이으면 대상이 된다. 지금은 상호작용 컴포넌트 하나가 잇는다.
 */
class MNYS_API IYSInteractableObject
{
	GENERATED_BODY()

public :
	/** 지금 누르면 할 일의 안내. 비면 안내를 띄우지 않는다. */
	virtual FText GetPrompt(const AYSPlayerController& Controller) const = 0;

	/** 했으면 true. 조건 확인 · 한 뒤 연출은 구현 쪽이 맡는다. */
	virtual bool Interact(AYSPlayerController& Controller) = 0;


	/** 가까운 순으로 고를 때 쓰는 자리. */
	virtual FVector GetInteractLocation() const = 0;
};
