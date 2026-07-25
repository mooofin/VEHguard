#include "jit-engine.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

#include <utility>

#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/ExecutionEngine/Orc/LLJIT.h>
#include <llvm/Support/Error.h>
#include <llvm/Support/TargetSelect.h>

using namespace llvm;
using namespace llvm::orc;

struct JitEngine::Impl {
    std::unique_ptr<LLJIT> jit;
};

JitEngine::~JitEngine() = default;

static std::string ErrorText(Error error) {
    std::string text;
    raw_string_ostream stream(text);
    logAllUnhandledErrors(std::move(error), stream, "");
    return stream.str();
}

llvm::Error JitArtifact::release() {
    if (!tracker)
        return Error::success();

    auto result = tracker->remove();
    tracker = nullptr;
    entry = nullptr;
    guardedPage = nullptr;
    pageSize = 0;
    return result;
}

std::unique_ptr<JitEngine> JitEngine::Create(std::string& error) {
    auto engine = std::unique_ptr<JitEngine>(new JitEngine());
    if (!engine->initialize(error))
        return nullptr;
    return engine;
}

bool JitEngine::initialize(std::string& error) {
    InitializeNativeTarget();
    InitializeNativeTargetAsmPrinter();
    InitializeNativeTargetAsmParser();

    auto created = LLJITBuilder().create();
    if (!created) {
        error = ErrorText(created.takeError());
        return false;
    }

    impl_ = std::make_unique<Impl>();
    impl_->jit = std::move(*created);
    return true;
}

bool JitEngine::Compile(const std::vector<BytecodeOp>& program,
                        JitArtifact& artifact,
                        std::string& error) {
    if (!impl_ || !impl_->jit) {
        error = "JIT engine is not initialized";
        return false;
    }

    if (program.empty() || program.back().code != BytecodeOpCode::Return) {
        error = "bytecode must end with Return";
        return false;
    }

    auto context = std::make_unique<LLVMContext>();
    LLVMContext& contextRef = *context;
    auto module = std::make_unique<Module>("vehguard_jit_module", contextRef);
    module->setDataLayout(impl_->jit->getDataLayout());
    module->setTargetTriple(impl_->jit->getTargetTriple());

    auto* i32 = Type::getInt32Ty(contextRef);
    auto* functionType = FunctionType::get(i32, {i32, i32}, false);
    auto* function = Function::Create(functionType, Function::ExternalLinkage,
                                      "vehguard_jit_entry", module.get());
    auto* block = BasicBlock::Create(contextRef, "entry", function);
    IRBuilder<> builder(block);

    std::vector<Value*> stack;
    auto pop = [&]() -> Value* {
        if (stack.empty())
            return nullptr;
        Value* value = stack.back();
        stack.pop_back();
        return value;
    };

    auto arguments = function->arg_begin();
    Value* arg0 = &*arguments++;
    Value* arg1 = &*arguments;
    bool returned = false;

    for (const BytecodeOp& op : program) {
        if (returned) {
            error = "bytecode contains instructions after Return";
            return false;
        }

        switch (op.code) {
        case BytecodeOpCode::LoadArg0:
            stack.push_back(arg0);
            break;
        case BytecodeOpCode::LoadArg1:
            stack.push_back(arg1);
            break;
        case BytecodeOpCode::PushI32:
            stack.push_back(ConstantInt::get(i32, op.immediate, true));
            break;
        case BytecodeOpCode::AddI32: {
            Value* right = pop();
            Value* left = pop();
            if (!left || !right) {
                error = "AddI32 requires two stack values";
                return false;
            }
            stack.push_back(builder.CreateAdd(left, right, "add"));
            break;
        }
        case BytecodeOpCode::MulI32: {
            Value* right = pop();
            Value* left = pop();
            if (!left || !right) {
                error = "MulI32 requires two stack values";
                return false;
            }
            stack.push_back(builder.CreateMul(left, right, "mul"));
            break;
        }
        case BytecodeOpCode::Return: {
            Value* result = pop();
            if (!result || !stack.empty()) {
                error = "Return requires exactly one value on the stack";
                return false;
            }
            builder.CreateRet(result);
            returned = true;
            break;
        }
        default:
            error = "unsupported bytecode opcode";
            return false;
        }
    }

    auto tracker = impl_->jit->getMainJITDylib().createResourceTracker();
    ThreadSafeModule threadSafeModule(std::move(module), std::move(context));
    if (auto added = impl_->jit->addIRModule(tracker, std::move(threadSafeModule))) {
        error = ErrorText(std::move(added));
        return false;
    }

    auto address = impl_->jit->lookup("vehguard_jit_entry");
    if (!address) {
        error = ErrorText(address.takeError());
        return false;
    }

    auto entryAddress = address->getValue();
    SYSTEM_INFO systemInfo{};
    GetSystemInfo(&systemInfo);
    auto mask = static_cast<uintptr_t>(systemInfo.dwPageSize - 1);
    auto page = reinterpret_cast<LPVOID>(entryAddress & ~mask);

    artifact.entry = reinterpret_cast<JitFunction>(entryAddress);
    artifact.guardedPage = page;
    artifact.pageSize = systemInfo.dwPageSize;
    artifact.tracker = std::move(tracker);
    return true;
}
