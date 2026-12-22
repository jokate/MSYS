#include "UI/YSPopupWidget.h"

#include "EnhancedInputSubsystems.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "InputAction.h"
#include "Interaction/YSInteractionCondition.h"
#include "Widgets/SWindow.h"

namespace
{
	/** 팝업이 열린 동안 단축키 액션에 매핑된 키를 Slate 보다 먼저 받아 팝업에 넘긴다. */
	class FYSPopupShortcutKeyProcessor : public IInputProcessor
	{
	public :
		FYSPopupShortcutKeyProcessor(UYSPopupWidget& InPopup, TMap<FKey, TWeakObjectPtr<const UInputAction>>&& InKeys)
			: Popup(&InPopup)
			, Keys(MoveTemp(InKeys))
		{
		}

		virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override
		{
		}

		virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
		{
			UYSPopupWidget* Target = Popup.Get();
			const TWeakObjectPtr<const UInputAction>* Action = Keys.Find(InKeyEvent.GetKey());

			if ( Target == nullptr || InKeyEvent.IsRepeat() || Action == nullptr || !IsGameWindowActive(SlateApp, *Target) )
			{
				return false;
			}

			Target->HandleShortcut(Action->Get());
			return true;
		}

		virtual const TCHAR* GetDebugName() const override
		{
			return TEXT("YSPopupShortcutKey");
		}

	private :
		// 에디터는 PIE 와 Slate 를 같이 쓴다. 게임 창이 앞에 있을 때만 받아 에디터 창의 Tab 을 빼앗지 않는다.
		static bool IsGameWindowActive(FSlateApplication& SlateApp, const UYSPopupWidget& Target)
		{
			const UWorld* World = Target.GetWorld();
			const UGameViewportClient* Viewport = World != nullptr ? World->GetGameViewport() : nullptr;
			const TSharedPtr<SWindow> Window = Viewport != nullptr ? Viewport->GetWindow() : nullptr;

			return Window.IsValid() && SlateApp.GetActiveTopLevelWindow() == Window;
		}

		TWeakObjectPtr<UYSPopupWidget> Popup;
		TMap<FKey, TWeakObjectPtr<const UInputAction>> Keys;
	};
}

UYSPopupWidget::UYSPopupWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Esc · 패드 B. CommonUI 입력 데이터의 뒤로 가기 액션이 오면 닫는다. 닫히면 안 되는 팝업은 WBP 에서 끈다.
	bIsBackHandler = true;
}

void UYSPopupWidget::NativeOnActivated()
{
	Super::NativeOnActivated();

	StartShortcutKeyProcessor();
}

void UYSPopupWidget::NativeOnDeactivated()
{
	StopShortcutKeyProcessor();

	Super::NativeOnDeactivated();
}

void UYSPopupWidget::NativeDestruct()
{
	StopShortcutKeyProcessor();

	Super::NativeDestruct();
}

TOptional<FUIInputConfig> UYSPopupWidget::GetDesiredInputConfig() const
{
	return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture);
}

const FYSInteractionCondition* UYSPopupWidget::FindUnmetOpenCondition(const AYSPlayerController& Controller) const
{
	return FindUnmetInteractionCondition(OpenConditions, Controller, nullptr);
}

void UYSPopupWidget::StartShortcutKeyProcessor()
{
	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	const UEnhancedInputLocalPlayerSubsystem* InputSubsystem = LocalPlayer != nullptr ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;

	if ( InputSubsystem == nullptr || ShortcutKeyProcessor.IsValid() || !FSlateApplication::IsInitialized() )
	{
		return;
	}

	// 지금 켜진 매핑 컨텍스트에서 찾는다. 키를 바꾸면 다음에 열 때 따라간다.
	TArray<const UInputAction*> Actions;
	GetShortcutActions(Actions);

	TMap<FKey, TWeakObjectPtr<const UInputAction>> Keys;

	for ( const UInputAction* Action : Actions )
	{
		if ( Action == nullptr )
		{
			continue;
		}

		for ( const FKey& Key : InputSubsystem->QueryKeysMappedToAction(Action) )
		{
			Keys.Add(Key, Action);
		}
	}

	if ( Keys.IsEmpty() )
	{
		return;
	}

	ShortcutKeyProcessor = MakeShared<FYSPopupShortcutKeyProcessor>(*this, MoveTemp(Keys));
	FSlateApplication::Get().RegisterInputPreProcessor(ShortcutKeyProcessor, 0);
}

void UYSPopupWidget::StopShortcutKeyProcessor()
{
	if ( ShortcutKeyProcessor.IsValid() && FSlateApplication::IsInitialized() )
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(ShortcutKeyProcessor);
	}

	ShortcutKeyProcessor.Reset();
}
