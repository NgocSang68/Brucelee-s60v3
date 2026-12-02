#pragma once
#include "remconinterfaceselector.h"
#include "remconcoreapitargetobserver.h"
class CRemConCoreApiTarget : public CBase {
public:
    static CRemConCoreApiTarget* NewL(CRemConInterfaceSelector&, MRemConCoreApiTargetObserver&) { return 0; }
};
