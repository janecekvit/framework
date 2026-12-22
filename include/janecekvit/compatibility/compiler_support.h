#pragma once
/*
Licensed under the MIT License <http://opensource.org/licenses/MIT>.
Copyright (c) 2025 Vit Janecek. All rights reserved.

compiler_support.h
Purpose:	header for compiler support

@author:  Vit Janecek
@mailto:  <mailto:janecekvit@outlook.com>
*/

#if defined(_MSVC_LANG) ? (_MSVC_LANG < 202002L) : (__cplusplus < 202002L)
#error "janecekvit/framework requires C++20"
#endif

#include <memory>
#include <version>

#if defined(__APPLE__) && defined(__has_include) && __has_include(<Availability.h>)
#include <Availability.h>
#endif

#if defined(__cpp_lib_jthread) && __cpp_lib_jthread >= 201911L && defined(__has_include) && __has_include(<stop_token>)
#include <stop_token>
#define JANECEKVIT_HAS_JTHREAD
#define HAS_JTHREAD
#endif

// std::format needs the floating-point std::to_chars, which the macOS runtime has only from 13.3.
#if defined(__cpp_lib_format) && __cpp_lib_format >= 201907L &&  (!defined(__APPLE__) || __MAC_OS_X_VERSION_MIN_REQUIRED >= 130300)
#include <format>
#define JANECEKVIT_HAS_STD_FORMAT
#define HAS_STD_FORMAT
#endif

// MSVC ignores [[no_unique_address]] for ABI reasons and needs its own spelling.
#if defined(_MSC_VER) && __has_cpp_attribute(msvc::no_unique_address)
#define JANECEKVIT_NO_UNIQUE_ADDRESS [[msvc::no_unique_address]]
#elif __has_cpp_attribute(no_unique_address)
#define JANECEKVIT_NO_UNIQUE_ADDRESS [[no_unique_address]]
#else
#define JANECEKVIT_NO_UNIQUE_ADDRESS
#endif

#if defined(__clang__) && __has_cpp_attribute(clang::lifetimebound)
#define JANECEKVIT_LIFETIMEBOUND [[clang::lifetimebound]]
#elif defined(_MSC_VER) && __has_cpp_attribute(msvc::lifetimebound)
#define JANECEKVIT_LIFETIMEBOUND [[msvc::lifetimebound]]
#else
#define JANECEKVIT_LIFETIMEBOUND
#endif
