#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "YSMenuPageWidget.generated.h"

/** 메뉴 탭 하나의 내용. 여는 조건 · 멈춤 · 닫기는 메뉴(UYSMenuWidget)가 맡는다. */
UCLASS(Abstract)
class MNYS_API UYSMenuPageWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public :
	/** 페이지 안에서 한 단계 돌아갔으면 true. false 면 메뉴가 닫힌다. */
	virtual bool GoBack() { return false; }

	/** 탭 버튼에 알림을 띄울 일이 있나. 다른 탭을 보는 중에도 묻는다. */
	virtual bool HasNotice() const { return false; }

	/** HasNotice 의 답이 바뀌었을 수 있을 때 낸다. */
	FSimpleMulticastDelegate OnNoticeChanged;
};
