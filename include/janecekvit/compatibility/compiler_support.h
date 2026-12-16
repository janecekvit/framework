#pragma once
/*
Licensed under the MIT License <http://opensource.org/licenses/MIT>.
Copyright (c) 2025 Vit Janecek. All rights reserved.

compiler_support.h
Purpose:	header for compiler support

@author:  Vit Janecek
@mailto:  <mailto:janecekvit@outlook.com>
*/

#include <memory>
#include <version>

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

// Clang accepts an attribute on a concept from version 19.
#if defined(__clang__) && __clang_major__ < 19
#define JANECEKVIT_DEPRECATED_CONCEPT(message)
#else
#define JANECEKVIT_DEPRECATED_CONCEPT(message) [[deprecated(message)]]
#endif

#if defined(__clang__) && __has_cpp_attribute(clang::lifetimebound)
#define JANECEKVIT_LIFETIMEBOUND [[clang::lifetimebound]]
#elif defined(_MSC_VER) && __has_cpp_attribute(msvc::lifetimebound)
#define JANECEKVIT_LIFETIMEBOUND [[msvc::lifetimebound]]
#else
#define JANECEKVIT_LIFETIMEBOUND
#endif
