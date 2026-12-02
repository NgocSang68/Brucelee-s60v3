#include "symstub.h"
#include "eikspane.h"
#include "eikbtgpc.h"
enum { EAknEnableSkin = 1, EAknSoftkeyExit = 2, EAknSoftkeyBack = 3 };
struct CAknAppUiBase { enum TAppUiOrientation { EAppUiOrientationLandscape }; };
struct CAknAppUi : public CAknAppUiBase {
    virtual ~CAknAppUi() {}
    void BaseConstructL(TInt) {}
    void SetOrientationL(TAppUiOrientation) {}
    CEikStatusPane* StatusPane() { return 0; }
    CEikButtonGroupContainer* Cba() { return 0; }
    TRect ApplicationRect() const { return TRect(); }
    void AddToStackL(CCoeControl*) {}
    void RemoveFromStack(CCoeControl*) {}
    virtual void HandleForegroundEventL(TBool) {}
    void Exit() {}
};
