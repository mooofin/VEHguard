#pragma once
#include<Windows.h>

extern LPVOID g_PayloadPage;
extern SIZE_T g_PayloadPageSize;
extern LPVOID g_JitEntry;
extern UINT64 g_RetGadget;


LONG CALLBACK VehHandler(EXCEPTION_POINTERS* pExceptionInfo);
