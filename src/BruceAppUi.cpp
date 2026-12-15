#include <avkon.hrh>
#include <eikenv.h>
#include <eikspane.h>
#include <eikbtgpc.h>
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
    // Lock 320x240 landscape on both native landscape (Nokia E72) and portrait S60v3 devices
    TRAPD(oriErr, SetOrientationL(CAknAppUiBase::EAppUiOrientationLandscape));
    (void)oriErr;
    // an thanh tieu de de co them cho man hinh (van giu softkey Exit)
    if (StatusPane())
        {
        StatusPane()->MakeVisible(EFalse);
        }
    // toan man hinh 320x240: an luon thanh softkey (thoat bang softkey phai / phim C)
    if (Cba())
        {
        Cba()->MakeVisible(EFalse);
        }
    iContainer = CBruceContainer::NewL(ApplicationRect());
    AddToStackL(iContainer);

    // Register Symbian RemCon Core API Target so Nokia E72 hardware side volume buttons adjust game audio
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
