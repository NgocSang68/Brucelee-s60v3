#pragma once
#include "symstub.h"
enum TRemConCoreApiOperationId { ERemConCoreApiVolumeUp = 0x41, ERemConCoreApiVolumeDown = 0x42 };
enum TRemConCoreApiButtonAction { ERemConCoreApiButtonPress = 0, ERemConCoreApiButtonRelease = 1, ERemConCoreApiButtonClick = 2 };
class MRemConCoreApiTargetObserver {
public:
    virtual void MrccatoCommand(TRemConCoreApiOperationId, TRemConCoreApiButtonAction) {}
};
