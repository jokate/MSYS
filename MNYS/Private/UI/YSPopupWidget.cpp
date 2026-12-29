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
		FYSPopupShortcutKeyProcessor(UYSPopupWidget& InPopup, TArray<TWeakObjectPtr<const UInputAction>>&& InActions)
			: Popup(&InPopup)
			, Actions(MoveTemp(InActions))
		{
		}

		virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override
		{
		}

		virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
		{
			UYSPopupWidget* Target = Popup.Get();

			if ( Target == nullptr || InKeyEvent.IsRepeat() || !IsGameWindowActive(SlateApp, *Target) )
			{
				return false;
			}

			const UInputAction* Action = FindAction(*Target, InKeyEvent.GetKey());

			if ( Action == nullptr )
			{
				return false;
			}

			Target->HandleShortcut(Action);
			return true;
		}

		virtual const TCHAR* GetDebugName() const override
		{
			return TEXT("YSPopupShortcutKey");
		}

	private :
		// 누를 때 찾는다. 팝업이 켜는 매핑 컨텍스트는 열린 순간에는 아직 반영되지 않는다.
		const UInputAction* FindAction(const UYSPopupWidget& Target, const FKey& Key) const
		{
			const ULocalPlayer* LocalPlayer = Target.GetOwningLocalPlayer();
			const UEnhancedInputLocalPlayerSubsystem* InputSubsystem = LocalPlayer != nullptr ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;

			if ( InputSubsystem == nullptr )
			{
				return nullptr;
			}

			for ( const TWeakObjectPtr<const UInputAction>& Action : Actions )
			{
				if ( Action.IsValid() && InputSubsystem->QueryKeysMappedToAction(Action.Get()).Contains(Key) )
				{
					return Action.Get();
				}
			}

			return nullptr;
		}

		// 에디터는 PIE 와 Slate 를 같이 쓴다. 게임 창이 앞에 있을 때만 받아 에디터 창의 Tab 을 빼앗지 않는다.
		static bool IsGameWindowActive(FSlateApplication& SlateApp, const UYSPopupWidget& Target)
		{
			const UWorld* World = Target.GetWorld();
			const UGameViewportClient* Viewport = World != nullptr ? World->GetGameViewport() : nullptr;
			const TSharedPtr<SWindow> Window = Viewport != nullptr ? Viewport->GetWindow() : nullptr;

			return Window.IsValid() && SlateApp.GetActiveTopLevelWindow() == Window;
		}

		TWeakObjectPtr<UYSPopupWidget> Popup;
		TArray<TWeakObjectPtr<const UInputAction>> Actions;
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
	if ( ShortcutKeyProcessor.IsValid() || !FSlateApplication::IsInitialized() )
	{
		return;
	}

	TArray<const UInputAction*> Actions;
	GetShortcutActions(Actions);

	TArray<TWeakObjectPtr<const UInputAction>> ValidActions;

	for ( const UInputAction* Action : Actions )
	{
		if ( Action != nullptr )
		{
			ValidActions.Add(Action);
		}
	}

	if ( ValidActions.IsEmpty() )
	{
		return;
	}

	ShortcutKeyProcessor = MakeShared<FYSPopupShortcutKeyProcessor>(*this, MoveTemp(ValidActions));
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
