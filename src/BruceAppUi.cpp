#include <avkon.hrh>
#include <akndef.h>
#include <eikenv.h>
#include <eikspane.h>
#include <eikbtgpc.h>
#include <w32std.h>
#include <remconinterfaceselector.h>
#include <remconcoreapitarget.h>
#include "BruceAppUi.h"
#include "BruceContainer.h"

void CBruceAppUi::ConstructL()
    {
    BaseConstructL(EAknEnableSkin);
    iContainer = NULL;
    iRemConSelector = NULL;
    iRemConTarget = NULL;
    // v0.52.0 Auto-Fit Screen Engine: respect device native orientation (320x240 landscape E72/E71/E63,
    // 240x320 native portrait 5320/N95/N82/E52, 640x480 landscape Nokia E6-00, etc.)
    TRAPD(oriErr, SetOrientationL(CAknAppUiBase::EAppUiOrientationUnspecified));
    (void)oriErr;
    // Hide status pane & softkey bar for true full-screen output across S60v3 FP1/FP2 & Symbian Anna/Belle
    if (StatusPane())
        {
        StatusPane()->MakeVisible(EFalse);
        }
    if (Cba())
        {
        Cba()->MakeVisible(EFalse);
        }
    TRect fullRect = ApplicationRect();
    if (iEikonEnv && iEikonEnv->ScreenDevice())
        {
        TSize scrSz = iEikonEnv->ScreenDevice()->SizeInPixels();
        if (scrSz.iWidth > 0 && scrSz.iHeight > 0)
            {
            fullRect = TRect(TPoint(0, 0), scrSz);
            }
        }
    iContainer = CBruceContainer::NewL(fullRect);
    AddToStackL(iContainer);

    // Register Symbian RemCon Core API Target so hardware side volume buttons adjust game audio
    TRAPD(rcErr,
        iRemConSelector = CRemConInterfaceSelector::NewL();
        iRemConTarget = CRemConCoreApiTarget::NewL(*iRemConSelector, *this);
        iRemConSelector->OpenTargetL();
    );
    if (rcErr != KErrNone)
        {
        delete iRemConSelector;
        iRemConSelector = NULL;
        iRemConTarget = NULL;
        }
    }

void CBruceAppUi::HandleResourceChangeL(TInt aType)
    {
    CAknAppUi::HandleResourceChangeL(aType);
    if (aType == KEikDynamicLayoutVariantSwitch)
        {
        if (StatusPane()) StatusPane()->MakeVisible(EFalse);
        if (Cba()) Cba()->MakeVisible(EFalse);
        if (iContainer)
            {
            TRect fullRect = ApplicationRect();
            if (iEikonEnv && iEikonEnv->ScreenDevice())
                {
                TSize scrSz = iEikonEnv->ScreenDevice()->SizeInPixels();
                if (scrSz.iWidth > 0 && scrSz.iHeight > 0)
                    {
                    fullRect = TRect(TPoint(0, 0), scrSz);
                    }
                }
            iContainer->HandleScreenResize(fullRect);
            }
        }
    }

CBruceAppUi::~CBruceAppUi()
    {
    delete iRemConSelector; // owns iRemConTarget
    iRemConSelector = NULL;
    iRemConTarget = NULL;
    if (iContainer)
        {
        RemoveFromStack(iContainer);
        delete iContainer;
        }
    }

void CBruceAppUi::MrccatoCommand(TRemConCoreApiOperationId aOperationId,
                                 TRemConCoreApiButtonAction aButtonAct)
    {
    if (!iContainer) return;
    if (aButtonAct != ERemConCoreApiButtonClick && aButtonAct != ERemConCoreApiButtonPress) return;
    if (aOperationId == ERemConCoreApiVolumeUp)
        {
        iContainer->AdjustMasterVolume(+1);
        }
    else if (aOperationId == ERemConCoreApiVolumeDown)
        {
        iContainer->AdjustMasterVolume(-1);
        }
    }

void CBruceAppUi::HandleForegroundEventL(TBool aForeground)
    {
    CAknAppUi::HandleForegroundEventL(aForeground);
    if (iContainer)
        {
        iContainer->SetPaused(!aForeground);
        }
    }

void CBruceAppUi::HandleCommandL(TInt aCommand)
    {
    switch (aCommand)
        {
        case EEikCmdExit:
        case EAknCmdExit:
        case EAknSoftkeyExit:
        case EAknSoftkeyBack:
            Exit();
            break;
        default:
            break;
        }
    }
