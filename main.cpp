#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>
#include <llvm/Support/Error.h>
#include "gadget-scan.h"
#include "jit-engine.h"
#include "veh-handler.h"

#if !defined(_M_X64)
#error VEHguard requires an x64 build.
#endif

int main() {
    std::string jitError;
    auto jit = JitEngine::Create(jitError);
    if (!jit) {
        return 1;
    }

    std::vector<BytecodeOp> program{
        BytecodeOp::LoadArg0(),
        BytecodeOp::LoadArg1(),
        BytecodeOp::AddI32(),
        BytecodeOp::PushI32(2),
        BytecodeOp::MulI32(),
        BytecodeOp::Return(),
    };

    JitArtifact artifact;
    if (!jit->Compile(program, artifact, jitError)) {
        return 1;
    }

    g_PayloadPage = artifact.guardedPage;
    g_PayloadPageSize = artifact.pageSize;
    g_JitEntry = reinterpret_cast<LPVOID>(artifact.entry);

    g_RetGadget = FindRetGadget();
    auto releaseArtifact = [&artifact]() {
        if (auto releaseError = artifact.release(); releaseError)
            llvm::consumeError(std::move(releaseError));
    };

    if (g_RetGadget == 0) {
        releaseArtifact();
        return 1;
    }

    printf("ntdll base:  0x%llX\n", GetNtdllBaseAddress());
    printf("RET gadget:  0x%llX\n", g_RetGadget);
    printf("payload at:  0x%p\n", g_PayloadPage);

    PVOID hVeh = AddVectoredExceptionHandler(1, VehHandler);
    if (hVeh == nullptr) {
        releaseArtifact();
        return 1;
    }

    DWORD dwOld;
    if (!VirtualProtect(g_PayloadPage, g_PayloadPageSize,
                        PAGE_EXECUTE_READ | PAGE_GUARD, &dwOld)) {
        RemoveVectoredExceptionHandler(hVeh);
        releaseArtifact();
        return 1;
    }

    auto* entry = reinterpret_cast<JitFunction>(g_JitEntry);
    entry(3, 4);

    RemoveVectoredExceptionHandler(hVeh);
    releaseArtifact();
}
