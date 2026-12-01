#pragma once

#pragma region Fiberbe
//#version 1.0
#include <Fiberbe/Fiberbe.h>
#ifndef _LIB
#ifdef _DEBUG
#ifdef _WIN64
#ifdef _DLL
#pragma comment(lib,"Fiberbe/x64/Debug/Fiberbe.lib")
#else
#pragma comment(lib,"Fiberbe/x64/Debug/Fiberbe_static.lib")
#endif
#else
#ifdef _DLL
#pragma comment(lib,"Fiberbe/Debug/Fiberbe.lib")
#else
#pragma comment(lib,"Fiberbe/Debug/Fiberbe_static.lib")
#endif
#endif
#else
#ifdef _WIN64
#ifdef _DLL
#pragma comment(lib,"Fiberbe/x64/Release/Fiberbe.lib")
#else
#pragma comment(lib,"Fiberbe/x64/Release/Fiberbe_static.lib")
#endif
#else
#ifdef _DLL
#pragma comment(lib,"Fiberbe/Release/Fiberbe.lib")
#else
#pragma comment(lib,"Fiberbe/Release/Fiberbe_static.lib")
#endif
#endif
#endif
#endif
#pragma endregion

