#ifndef BRUCEAPPUI_H
#define BRUCEAPPUI_H

#include <aknappui.h>
#include <remconcoreapitargetobserver.h>

class CBruceContainer;
class CRemConInterfaceSelector;
class CRemConCoreApiTarget;

class CBruceAppUi : public CAknAppUi, public MRemConCoreApiTargetObserver
    {
public:
    void ConstructL();
    ~CBruceAppUi();
    // MRemConCoreApiTargetObserver (Nokia E72 hardware side volume rocker)
    void MrccatoCommand(TRemConCoreApiOperationId aOperationId,
                        TRemConCoreApiButtonAction aButtonAct);
private:
    void HandleCommandL(TInt aCommand);
    void HandleForegroundEventL(TBool aForeground);
    void HandleResourceChangeL(TInt aType);
private:
    CBruceContainer* iContainer;
    CRemConInterfaceSelector* iRemConSelector;
    CRemConCoreApiTarget* iRemConTarget; // owned by iRemConSelector
    };

#endif
