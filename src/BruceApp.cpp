#include <eikstart.h>
#include "BruceApp.h"
#include "BruceDocument.h"

TUid CBruceApp::AppDllUid() const
    {
    return KUidBruceApp;
    }

CApaDocument* CBruceApp::CreateDocumentL()
    {
    return CBruceDocument::NewL(*this);
    }

LOCAL_C CApaApplication* NewApplication()
    {
    return new CBruceApp;
    }

GLDEF_C TInt E32Main()
    {
    return EikStart::RunApplication(NewApplication);
    }
