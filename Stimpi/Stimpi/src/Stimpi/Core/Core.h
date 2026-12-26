#pragma once

//#define STB_IMAGE_IMPLEMENTATION

#ifdef STIMPI_BUILD_DLL
	#define ST_API	__declspec (dllexport)
#elif defined ST_PLATFORM_WEB
	#define ST_API
#else
	#define ST_API	__declspec (dllimport)
#endif

#if defined(ST_PLATFORM_WEB) || defined(ST_SCRIPT_NO_APPDOMAIN)
	#define ST_SCRIPT_HOT_RELOAD 0
#else
    #define ST_SCRIPT_HOT_RELOAD 1
#endif