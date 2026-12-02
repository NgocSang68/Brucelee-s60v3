#ifndef BRUCEAPP_H
#define BRUCEAPP_H

#include <aknapp.h>

const TUid KUidBruceApp = { 0xE0B2C3D4 };

class CBruceApp : public CAknApplication
    {
private:
    CApaDocument* CreateDocumentL();
    TUid AppDllUid() const;
    };

#endif
