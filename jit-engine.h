#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <llvm/ExecutionEngine/Orc/Core.h>

enum class BytecodeOpCode : uint8_t {
    LoadArg0,
    LoadArg1,
    PushI32,
    AddI32,
    MulI32,
    Return,
};

struct BytecodeOp {
    BytecodeOpCode code;
    int32_t immediate = 0;

    static BytecodeOp LoadArg0() { return {BytecodeOpCode::LoadArg0, 0}; }
    static BytecodeOp LoadArg1() { return {BytecodeOpCode::LoadArg1, 0}; }
    static BytecodeOp PushI32(int32_t value) { return {BytecodeOpCode::PushI32, value}; }
    static BytecodeOp AddI32() { return {BytecodeOpCode::AddI32, 0}; }
    static BytecodeOp MulI32() { return {BytecodeOpCode::MulI32, 0}; }
    static BytecodeOp Return() { return {BytecodeOpCode::Return, 0}; }
};

using JitFunction = int32_t (*)(int32_t, int32_t);

struct JitArtifact {
    JitFunction entry = nullptr;
    LPVOID guardedPage = nullptr;
    SIZE_T pageSize = 0;
    llvm::orc::ResourceTrackerSP tracker;

    bool valid() const { return entry != nullptr && guardedPage != nullptr && pageSize != 0; }
    llvm::Error release();
};

class JitEngine {
public:
    ~JitEngine();
    static std::unique_ptr<JitEngine> Create(std::string& error);

    bool Compile(const std::vector<BytecodeOp>& program, JitArtifact& artifact, std::string& error);

private:
    JitEngine() = default;
    bool initialize(std::string& error);

    struct Impl;
    std::unique_ptr<Impl> impl_;
};
