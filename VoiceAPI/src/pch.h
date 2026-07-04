#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#ifdef USE_SAPI
#include <windows.h>
#include <sapi.h>
#pragma warning(disable : 4996)
#include <sphelper.h>
#pragma warning(default : 4996)
#endif
