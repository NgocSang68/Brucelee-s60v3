#pragma once
#include "symstub.h"
class CRemConInterfaceSelector : public CBase {
public:
    static CRemConInterfaceSelector* NewL() { return new CRemConInterfaceSelector(); }
    void OpenTargetL() {}
};
