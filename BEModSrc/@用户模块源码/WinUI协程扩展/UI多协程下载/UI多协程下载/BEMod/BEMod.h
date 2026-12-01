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

#pragma region 协程文件读写
//#version 1.0
#include "协程文件读写/协程文件读写.h"
#pragma endregion

#pragma region 协程WinHttp
//#version 1.0
#include "协程WinHttp/协程WinHttp.h"
#pragma endregion

#pragma region BEWebCodec
//#version 1.0
#include <BEWebCodec/BEWebCodec.h>
#ifndef _LIB
#ifdef _WIN64
#ifdef _DLL
#pragma comment(lib,"BEWebCodec/BEMod/BE_zlib/x64/Release/BE_zlib.lib")
#else
#pragma comment(lib,"BEWebCodec/BEMod/BE_zlib/x64/Release/BE_zlib_static.lib")
#endif
#else
#ifdef _DLL
#pragma comment(lib,"BEWebCodec/BEMod/BE_zlib/Release/BE_zlib.lib")
#else
#pragma comment(lib,"BEWebCodec/BEMod/BE_zlib/Release/BE_zlib_static.lib")
#endif
#endif
#endif
#pragma endregion

