//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <spy/compiler.hpp>

//======================================================================================================================
// C++ version check
//======================================================================================================================
#if defined(_MSVC_LANG)
#if _MSVC_LANG <= 202002L
#error "KWK C++ version error"
#include "KWK requires C++23 or higher. Use /std:c++latest to enable C++23 features."
#endif
#else
#if __cplusplus < 202302L
#error "KWK C++ version error"
#include "KWK requires C++23 or higher. Use -std=c++23 or higher to enable C++23 features."
#endif
#endif

#define KIWAKU_FWD(...) static_cast<decltype(__VA_ARGS__)&&>(__VA_ARGS__)

//======================================================================================================================
// Device backends : NVIDIA (nvcc, clang -x cuda, hipcc-on-NVIDIA) or AMD (clang -x hip) ; HIP
// macros tested first (__CUDACC__ is also set on NVIDIA).
//======================================================================================================================
#if defined(__HIP_PLATFORM_NVIDIA__) || defined(__HIP_PLATFORM_NVCC__)
#define KIWAKU_DEVICE_NVIDIA 1
#elif defined(__HIP__) || defined(__HIPCC__) || defined(__HIP_PLATFORM_AMD__) ||                   \
    defined(__HIP_PLATFORM_HCC__)
#define KIWAKU_DEVICE_AMD 1
#elif defined(__CUDACC__) || defined(__NVCC__) || defined(__CUDA__)
#define KIWAKU_DEVICE_NVIDIA 1
#endif

#if defined(KIWAKU_DEVICE_NVIDIA) || defined(KIWAKU_DEVICE_AMD)
#define KIWAKU_GPU_COMPILER 1
#define KIWAKU_GPU          __host__ __device__
#else
#define KIWAKU_GPU
#endif

#if (defined(KIWAKU_DEVICE_NVIDIA) && defined(__CUDA_ARCH__)) ||                                   \
    (defined(KIWAKU_DEVICE_AMD) && defined(__HIP_DEVICE_COMPILE__))
#define KIWAKU_DEVICE_PASS 1
#endif

//======================================================================================================================
// KIWAKU_ABI : public functions, attributes fixed per frontend ; flatten dropped on clang (already
// inlines too much).
//======================================================================================================================
#if defined(KIWAKU_DEBUG)
#define KIWAKU_ABI KIWAKU_GPU
#elif defined(KIWAKU_DEVICE_PASS)
#define KIWAKU_ABI KIWAKU_GPU __forceinline__
#elif defined(SPY_COMPILER_IS_NVCC) || defined(SPY_COMPILER_IS_INTEL)
#define KIWAKU_ABI inline
#elif defined(SPY_COMPILER_IS_CLANG) || defined(SPY_COMPILER_IS_CLANGCL) ||                        \
    defined(SPY_COMPILER_IS_INTEL_DPCPP)
#define KIWAKU_ABI [[clang::always_inline, gnu::artificial]] KIWAKU_GPU inline
#elif defined(SPY_COMPILER_IS_GCC) || defined(SPY_COMPILER_IS_MINGW32) ||                          \
    defined(SPY_COMPILER_IS_MINGW64)
#define KIWAKU_ABI [[using gnu: always_inline, flatten, artificial]] KIWAKU_GPU inline
#elif defined(SPY_COMPILER_IS_MSVC)
#define KIWAKU_ABI [[msvc::forceinline, msvc::flatten]] KIWAKU_GPU inline
#else
#define KIWAKU_ABI KIWAKU_GPU inline
#endif

//======================================================================================================================
// KIWAKU_HIDDEN_ABI : functions in namespace detail. Not force-inlined, so they keep a distinct
// ABI.
//======================================================================================================================
#define KIWAKU_HIDDEN_ABI KIWAKU_GPU inline

//======================================================================================================================
// KIWAKU_VARIABLE_ABI : namespace-scope objects ; host memory is invisible to kernels, so a device
// pass gets a private copy.
//======================================================================================================================
#if defined(KIWAKU_DEVICE_PASS)
#define KIWAKU_VARIABLE_ABI __device__
#else
#define KIWAKU_VARIABLE_ABI inline
#endif

//======================================================================================================================
// KIWAKU_UNREACHABLE : invokes UB via std::unreachable(), __assume(false) on MSVC, else
// __builtin_unreachable().
//======================================================================================================================
#if defined(__cpp_lib_unreachable)
#define KIWAKU_UNREACHABLE() std::unreachable()
#elif defined(SPY_COMPILER_IS_MSVC)
#define KIWAKU_UNREACHABLE() __assume(false)
#else
#define KIWAKU_UNREACHABLE() __builtin_unreachable()
#endif

// Enforce EBO on MSVC : https://learn.microsoft.com/en-us/cpp/cpp/empty-bases?view=msvc-170
#if defined(SPY_COMPILER_IS_MSVC) || defined(SPY_COMPILER_IS_CLANGCL)
#define KIWAKU_STRUCT_ABI __declspec(empty_bases)
#else
#define KIWAKU_STRUCT_ABI
#endif

// CONST attribute (unused, scheduled for removal)
#if defined(SPY_COMPILER_IS_MSVC)
#define KIWAKU_CONST __declspec(noalias)
#elif defined(SPY_COMPILER_IS_UNKNOWN)
#define KIWAKU_CONST
#else
#define KIWAKU_CONST [[gnu::const]]
#endif

// PURE attribute
#if defined(SPY_COMPILER_IS_MSVC)
#define KIWAKU_PURE __declspec(noalias)
#elif defined(SPY_COMPILER_IS_UNKNOWN)
#define KIWAKU_PURE
#else
#define KIWAKU_PURE [[gnu::pure]]
#endif
