#pragma once
// Window, input and time types: windows.h on Windows, stand-ins of anvil with the same names elsewhere.
#include "re/os.h"
#ifdef _WIN32
// re/os.h undefines near and far, but SDK headers included later (dsound.h, mmsystem.h, unknwn.h) still use FAR.
#define near
#define far
#endif
