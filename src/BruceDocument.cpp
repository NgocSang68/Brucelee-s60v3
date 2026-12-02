#include "BruceDocument.h"
#include "BruceAppUi.h"

CBruceDocument* CBruceDocument::NewL(CEikApplication& aApp)
    {
    return new (ELeave) CBruceDocument(aApp);
    }

CEikAppUi* CBruceDocument::CreateAppUiL()
    {
    return new (ELeave) CBruceAppUi;
    }
