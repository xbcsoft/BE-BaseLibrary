#pragma once
#include "BEMod/BEMod.h"
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#define NOMINMAX
#include <winsock2.h>
#include <windows.h>

extern HashTbe<UINT_PTR, be::function<void()>> g_DelayCallMap;