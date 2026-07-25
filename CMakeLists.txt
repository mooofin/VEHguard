cmake_minimum_required(VERSION 3.24)
project(VEHguard LANGUAGES CXX)

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "VEHguard JIT requires Windows x64")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT LLVM_DIR)
    find_program(LLVM_CONFIG_EXECUTABLE NAMES llvm-config llvm-config.exe)
    if(LLVM_CONFIG_EXECUTABLE)
        execute_process(
            COMMAND ${LLVM_CONFIG_EXECUTABLE} --cmakedir
            OUTPUT_VARIABLE LLVM_CONFIG_CMAKE_DIR
            OUTPUT_STRIP_TRAILING_WHITESPACE
        )
        if(EXISTS "${LLVM_CONFIG_CMAKE_DIR}/LLVMConfig.cmake")
            set(LLVM_DIR "${LLVM_CONFIG_CMAKE_DIR}" CACHE PATH "Path to LLVM CMake config")
        endif()
    endif()
endif()

find_package(LLVM CONFIG REQUIRED)
message(STATUS "Using LLVM ${LLVM_PACKAGE_VERSION}")

if(MSVC AND TARGET LLVMDebugInfoPDB)
    find_library(VEHGUARD_DIAGUIDS_LIBRARY
        NAMES diaguids
        PATHS
            "$ENV{VSINSTALLDIR}/DIA SDK/lib/amd64"
            "$ENV{ProgramFiles}/Microsoft Visual Studio/18/Community/DIA SDK/lib/amd64"
            "$ENV{ProgramFiles}/Microsoft Visual Studio/2022/Community/DIA SDK/lib/amd64"
            "$ENV{ProgramFiles}/Microsoft Visual Studio/2022/Professional/DIA SDK/lib/amd64"
            "$ENV{ProgramFiles}/Microsoft Visual Studio/2022/Enterprise/DIA SDK/lib/amd64"
    )
    if(VEHGUARD_DIAGUIDS_LIBRARY)
        get_target_property(_vehguard_pdb_links LLVMDebugInfoPDB INTERFACE_LINK_LIBRARIES)
        if(_vehguard_pdb_links)
            set(_vehguard_fixed_pdb_links)
            foreach(_vehguard_link IN LISTS _vehguard_pdb_links)
                if(_vehguard_link MATCHES "DIA SDK.*/diaguids\\.lib$")
                    list(APPEND _vehguard_fixed_pdb_links "${VEHGUARD_DIAGUIDS_LIBRARY}")
                else()
                    list(APPEND _vehguard_fixed_pdb_links "${_vehguard_link}")
                endif()
            endforeach()
            set_target_properties(LLVMDebugInfoPDB PROPERTIES
                INTERFACE_LINK_LIBRARIES "${_vehguard_fixed_pdb_links}"
            )
        endif()
    endif()
endif()

include_directories(SYSTEM ${LLVM_INCLUDE_DIRS})
add_definitions(${LLVM_DEFINITIONS})
set(LLVM_LIBS
    LLVMOrcJIT
    LLVMOrcTargetProcess
    LLVMOrcShared
    LLVMJITLink
    LLVMExecutionEngine
    LLVMRuntimeDyld
    LLVMObject
    LLVMIRReader
    LLVMAsmParser
    LLVMBitReader
    LLVMCore
    LLVMTarget
    LLVMTargetParser
    LLVMX86CodeGen
    LLVMX86Desc
    LLVMX86Info
    LLVMX86AsmParser
    LLVMX86Disassembler
    LLVMMC
    LLVMMCParser
    LLVMCodeGen
    LLVMAnalysis
    LLVMTransformUtils
    LLVMInstCombine
    LLVMScalarOpts
    LLVMSelectionDAG
    LLVMProfileData
    LLVMSupport
    LLVMOption
    LLVMRemarks
    LLVMBitstreamReader
    LLVMBinaryFormat
    LLVMTextAPI
    LLVMDemangle
)

add_executable(VEHguard
    gadget-scan.cpp
    jit-engine.cpp
    main.cpp
    veh-handler.cpp
)

target_compile_definitions(VEHguard PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
target_compile_options(VEHguard PRIVATE /FS)
target_link_libraries(VEHguard PRIVATE ${LLVM_LIBS})
