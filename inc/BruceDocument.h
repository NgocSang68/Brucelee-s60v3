#ifndef BRUCEDOCUMENT_H
#define BRUCEDOCUMENT_H

#include <akndoc.h>

class CEikAppUi;

class CBruceDocument : public CAknDocument
    {
public:
    static CBruceDocument* NewL(CEikApplication& aApp);
    CBruceDocument(CEikApplication& aApp) : CAknDocument(aApp) {}
private:
    CEikAppUi* CreateAppUiL();
    };

#endif
