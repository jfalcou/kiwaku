//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

//======================================================================================================================
// C++ version check
//======================================================================================================================
#if defined(_MSC_VER)
#if _MSVC_LANG < 202002L
#error "KWK C++ version error"
#include "KWK requires C++20 or higher. Use /std:c++20 or higher to enable C++20 features."
#endif
#else
#if __cplusplus < 202002L
#error "KWK C++ version error"
#include "KWK requires C++20 or higher. Use -std=c++20 or higher to enable C++20 features."
#endif
#endif

#define KWK_FWD(...) static_cast<decltype(__VA_ARGS__)&&>(__VA_ARGS__)

//======================================================================================================================
// Frontend detection : order matters, compilers impersonate each other (EDG defines
// __GNUC__/_MSC_VER, clang-cl defines _MSC_VER).
//======================================================================================================================
#if defined(__EDG__) || defined(__EDG_VERSION__) || defined(__NVCC__)
#define KWK_FRONTEND_EDG 1
#elif defined(__clang__)
#define KWK_FRONTEND_CLANG 1
#elif defined(__GNUC__)
#define KWK_FRONTEND_GCC 1
#elif defined(_MSC_VER)
#define KWK_FRONTEND_MSVC 1
#endif

//======================================================================================================================
// Device backends : NVIDIA (nvcc, clang -x cuda, hipcc-on-NVIDIA) or AMD (clang -x hip) ; HIP
// macros tested first (__CUDACC__ is also set on NVIDIA).
//======================================================================================================================
#if defined(__HIP_PLATFORM_NVIDIA__) || defined(__HIP_PLATFORM_NVCC__)
#define KWK_DEVICE_NVIDIA 1
#elif defined(__HIP__) || defined(__HIPCC__) || defined(__HIP_PLATFORM_AMD__) ||                   \
    defined(__HIP_PLATFORM_HCC__)
#define KWK_DEVICE_AMD 1
#elif defined(__CUDACC__) || defined(__NVCC__) || defined(__CUDA__)
#define KWK_DEVICE_NVIDIA 1
#endif

#if defined(KWK_DEVICE_NVIDIA) || defined(KWK_DEVICE_AMD)
#define KWK_GPU_COMPILER 1
#define KWK_GPU          __host__ __device__
#else
#define KWK_GPU
#endif

#if (defined(KWK_DEVICE_NVIDIA) && defined(__CUDA_ARCH__)) ||                                      \
    (defined(KWK_DEVICE_AMD) && defined(__HIP_DEVICE_COMPILE__))
#define KWK_DEVICE_PASS 1
#endif

//======================================================================================================================
// KWK_ABI : public functions, attributes fixed per frontend ; flatten dropped on clang (already
// inlines too much).
//======================================================================================================================
#if defined(KWK_DEBUG)
#define KWK_ABI KWK_GPU
#elif defined(KWK_DEVICE_PASS)
#define KWK_ABI KWK_GPU __forceinline__
#elif defined(KWK_FRONTEND_EDG)
#define KWK_ABI inline
#elif defined(KWK_FRONTEND_CLANG)
#define KWK_ABI [[clang::always_inline, gnu::artificial]] KWK_GPU inline
#elif defined(KWK_FRONTEND_GCC)
#define KWK_ABI [[using gnu: always_inline, flatten, artificial]] KWK_GPU inline
#elif defined(KWK_FRONTEND_MSVC)
#define KWK_ABI [[msvc::forceinline, msvc::flatten]] KWK_GPU inline
#else
#define KWK_ABI KWK_GPU inline
#endif

//======================================================================================================================
// KWK_HIDDEN_ABI : functions in namespace detail. Not force-inlined, so they keep a distinct ABI.
//======================================================================================================================
#define KWK_HIDDEN_ABI KWK_GPU inline

//======================================================================================================================
// KWK_VARIABLE_ABI : namespace-scope objects ; host memory is invisible to kernels, so a device
// pass gets a private copy.
//======================================================================================================================
#if defined(KWK_DEVICE_PASS)
#define KWK_VARIABLE_ABI __device__
#else
#define KWK_VARIABLE_ABI inline
#endif

//======================================================================================================================
// KWK_ERROR : misuse reporting. Device code has no exceptions : a device pass aborts via
// __builtin_trap().
//======================================================================================================================
#if defined(KWK_DEVICE_PASS)
#define KWK_ERROR(MESSAGE) __builtin_trap()
#else
#define KWK_ERROR(MESSAGE) throw MESSAGE
#endif

//======================================================================================================================
// KWK_UNREACHABLE : invokes UB via std::unreachable(), __assume(false) on MSVC, else
// __builtin_unreachable().
//======================================================================================================================
#if defined(__cpp_lib_unreachable)
#define KWK_UNREACHABLE() std::unreachable()
#elif defined(KWK_FRONTEND_MSVC)
#define KWK_UNREACHABLE() __assume(false)
#else
#define KWK_UNREACHABLE() __builtin_unreachable()
#endif

// Enforce EBO on MSVC : https://learn.microsoft.com/en-us/cpp/cpp/empty-bases?view=msvc-170
#if defined(KWK_FRONTEND_MSVC)
#define KWK_STRUCT_ABI __declspec(empty_bases)
#else
#define KWK_STRUCT_ABI
#endif

// CONST attribute (unused, scheduled for removal)
#if defined(__GNUC__) || defined(__clang__)
#define KWK_CONST [[gnu::const]]
#elif defined(_MSC_VER)
#define KWK_CONST __declspec(noalias)
#else
#define KWK_CONST
#endif

// PURE attribute
#if defined(__GNUC__) || defined(__clang__)
#define KWK_PURE [[gnu::pure]]
#elif defined(_MSC_VER)
#define KWK_PURE __declspec(noalias)
#else
#define KWK_PURE
#endif
