# C++ Utility Library

This project provides a set of modern C++ utilities, including custom exception handling, thread-safe concurrent data structures, a heterogeneous container for storing and managing objects of various types, and a resource wrapper implementing the RAII pattern.

## Table of Contents

- [Introduction](#introduction)
- [Requirements](#requirements)
- [Installation](#installation)
- [Header layout](#header-layout)
- [Migrating from 1.x](#migrating-from-1x)
- [Features](#features)
  - [Exception Handling](#exception-handling)
  - [Extension Methods](#extension-methods)
  - [Memory](#memory)
	- [Cloneable](#cloneable)
	- [Not Null Pointer](#not-null-pointer)
	- [Recast](#recast)
  - [Utility](#utility)
	- [Helpers](#helpers)
	- [Finally](#finally)
	- [Lazy](#lazy)
	- [Property](#property)
  - [Storages](#storages)
	- [Heterogeneous Container](#heterogeneous-container)
	- [Parameter Pack](#parameter-pack)
	- [Resource Wrapper](#resource-wrapper)
  - [Synchronization primitives](#synchronization-primitives)
	- [Concurrent Data Structures](#concurrent-data-structures)
	- [Mirrored Resource Owner](#mirrored-resource-owner)
	- [Lock-owner Mechanisms](#lock-owner-mechanisms)
	- [Signalization](#signalization)
	- [Wait for Multiple Signals](#wait-for-multiple-signals)
  - [Multi-threaded Extensions](#multi-threaded-extensions)
	- [Async](#async)
	- [Sync Thread Pool](#sync-thread-pool)
  - [Tracing and Logging](#tracing-and-logging)
- [License](#license)
- [Author](#author)
- [Acknowledgments](#acknowledgments)

## Introduction

The library offers:

- **Exception Handling**: A custom exception mechanism that extends `std::exception`, providing detailed error messages with source `std::source_location`.
- **Extension methods**: C#-style extension methods for any type through `operator |`.
- **Memory**: Smart pointer helpers, including a `not_null_ptr`, a `cloneable` interface and a `recast` for `std::unique_ptr`.
- **Utility**: Deferred actions, lazy evaluation, properties and small helpers over containers, tuples, hashes and strings.
- **Storages**: A collection of storage classes and utilities for managing resources, including a `heterogeneous_container`, `parameter_pack` and a `resource_wrapper`.
- **Synchronization primitives**: A collection of thread-safe concurrent containers and synchronization primitives for efficient and safe multi-threaded programming.
- **Multi-threaded extensions**: A collection of utilities for multi-threaded programming, including a `sync_thread_pool`.
- **Tracing and logging**: A collection of utilities for tracing and logging, including a `trace`.

## Requirements
- Minimal supported C++ standard: C++20
- Recommended C++ standard: C++23
- C++20 compliant compiler (e.g., GCC 10+, Clang 10+, MSVC 2019+)
- Standard library support for concepts, formatting, source locations, and synchronization primitives

## Installation

The library is header-only. Link the CMake target `framework::framework`; it carries the include path, the C++20 requirement and the thread library. Include one component, for example `#include "janecekvit/synchronization/concurrent.h"`, or everything at once with `#include "janecekvit/framework.h"`.

### FetchContent

```cmake
include(FetchContent)
FetchContent_Declare(
    framework
    GIT_REPOSITORY https://github.com/janecekvit/framework.git
    GIT_TAG        v2.0.0 # pin a release tag or a commit
)
FetchContent_MakeAvailable(framework)

target_link_libraries(my_app PRIVATE framework::framework)
```

Pulled in as a subproject, the framework builds no tests, adds no global compiler flags and generates no install rules (set `FRAMEWORK_INSTALL=ON` if you need them).

### Installed package

```bash
cmake -S framework -B framework-build -DBUILD_TESTING=OFF
cmake --install framework-build --prefix <prefix>
```

```cmake
find_package(framework 2.0 REQUIRED)
target_link_libraries(my_app PRIVATE framework::framework)
```

The headers install to `<prefix>/include/janecekvit/`. The package accepts a request for the same major version only, so `find_package(framework 1.1)` does not pick up 2.x.

## Header layout

Every public header lives under `include/janecekvit/<area>/<name>.h` and declares the namespace `janecekvit::<area>`. The `janecekvit/` prefix keeps the include paths apart from generic paths of other libraries, such as `utility/` or `exception/exception.h`.

| Folder | Namespace | Headers |
| --- | --- | --- |
| `janecekvit/compatibility/` | macros only | `compiler_support.h` |
| `janecekvit/constraints/` | `janecekvit::constraints` | `constraints.h` |
| `janecekvit/exception/` | `janecekvit::exception` | `exception.h`, `wide_exception.h` |
| `janecekvit/extensions/` | `janecekvit::extensions` | `extension_method.h` |
| `janecekvit/memory/` | `janecekvit::memory` | `cloneable.h`, `not_null_ptr.h`, `recast.h` |
| `janecekvit/storage/` | `janecekvit::storage` | `heterogeneous_container.h`, `parameter_pack.h`, `resource_wrapper.h` |
| `janecekvit/synchronization/` | `janecekvit::synchronization` | `concurrent.h`, `lock_owner.h`, `mirrored.h`, `signal.h`, `wait_for_multiple_signals.h` |
| `janecekvit/thread/` | `janecekvit::thread` | `async.h`, `sync_thread_pool.h` |
| `janecekvit/tracing/` | `janecekvit::tracing` | `trace.h` |
| `janecekvit/utility/` | `janecekvit::utility` | `container.h`, `conversions.h`, `finally.h`, `hash.h`, `lazy.h`, `property.h`, `tuple.h` |

A nested namespace is kept only where its names would otherwise meet a standard name: `synchronization::concurrent` (containers named `map`, `vector`, ...) and `synchronization::mirrored` (a second `resource_owner`), `thread::async` (`task`, `sync_wait` and `when_all`, the names of `std::execution` in C++26), `utility::tuple` (`generate`, `print` and `operator <<` for `std::tuple`) and `utility::conversions` (`to_string`, `to_wstring`).

## Migrating from 1.x

Version 2.0.0 moves every header and some names, with no forwarding headers. Replace the includes once, for example in your own umbrella include, then the qualified names below. Names not listed keep their namespace.

| 1.x include | 1.x name | 2.0 include | 2.0 name |
| --- | --- | --- | --- |
| `compatibility/compiler_support.h` | macros | `janecekvit/compatibility/compiler_support.h` | unchanged |
| `exception/exception.h` | `janecekvit::exception::*` | `janecekvit/exception/exception.h` | unchanged |
| `extensions/constraints.h` | `janecekvit::constraints::*` | `janecekvit/constraints/constraints.h` | unchanged |
| `extensions/extension_method.h` | `janecekvit::extensions::extension_method`, `extension_method_with_arguments` | `janecekvit/extensions/extension_method.h` | unchanged |
| `extensions/cloneable.h` | `janecekvit::extensions::cloneable` | `janecekvit/memory/cloneable.h` | `janecekvit::memory::cloneable` |
| `extensions/not_null_ptr.h` | `janecekvit::extensions::not_null_ptr`, `make_not_null_ptr`, `make_required`, `owning`, `owning_t`, `non_owning`, `non_owning_t` | `janecekvit/memory/not_null_ptr.h` | `janecekvit::memory::` + same name |
| `extensions/extensions.h` | `janecekvit::extensions::recast` | `janecekvit/memory/recast.h` | `janecekvit::memory::recast` |
| `extensions/extensions.h` | `janecekvit::extensions::execute_on_container` | `janecekvit/utility/container.h` | `janecekvit::utility::execute_on_container` |
| `extensions/extensions.h` | `janecekvit::extensions::tuple::generate`, `print`, `operator <<` | `janecekvit/utility/tuple.h` | `janecekvit::utility::tuple::` + same name |
| `extensions/extensions.h` | `janecekvit::extensions::hash::combine` | `janecekvit/utility/hash.h` | `janecekvit::utility::hash_combine` |
| `extensions/extensions.h` | `janecekvit::extensions::numeric::factorial` | removed | removed; a `constexpr` function does the same |
| `extensions/finally.h` | `janecekvit::extensions::final_action`, `make_finally` | `janecekvit/utility/finally.h` | `janecekvit::utility::` + same name |
| `extensions/lazy.h` | `janecekvit::extensions::lazy_action`, `make_lazy` | `janecekvit/utility/lazy.h` | `janecekvit::utility::` + same name |
| `extensions/property.h` | `janecekvit::extensions::property`, `public_access`, `public_access_v` | `janecekvit/utility/property.h` | `janecekvit::utility::` + same name |
| `utility/conversions.h` | `janecekvit::conversions::to_string`, `to_wstring` | `janecekvit/utility/conversions.h` | `janecekvit::utility::conversions::` + same name |
| `storage/heterogeneous_container.h` | `janecekvit::storage::heterogeneous_container` | `janecekvit/storage/heterogeneous_container.h` | unchanged |
| `storage/parameter_pack.h` | `janecekvit::storage::*` | `janecekvit/storage/parameter_pack.h` | unchanged |
| `storage/resource_wrapper.h` | `janecekvit::storage::*` | `janecekvit/storage/resource_wrapper.h` | unchanged |
| `synchronization/atomic_concurrent.h` | `janecekvit::experimental::synchronization::atomic_concurrent::*` | - | removed; for read-mostly data use `janecekvit/synchronization/mirrored.h` (`janecekvit::synchronization::mirrored::resource_owner`, see [Mirrored Resource Owner](#mirrored-resource-owner)) |
| `synchronization/concurrent.h` | `janecekvit::synchronization::concurrent::*` | `janecekvit/synchronization/concurrent.h` | unchanged |
| `synchronization/lock_owner.h` | `janecekvit::synchronization::*` | `janecekvit/synchronization/lock_owner.h` | unchanged |
| `synchronization/signal.h` | `janecekvit::synchronization::*` | `janecekvit/synchronization/signal.h` | unchanged |
| `synchronization/wait_for_multiple_signals.h` | `janecekvit::synchronization::*` | `janecekvit/synchronization/wait_for_multiple_signals.h` | unchanged |
| `thread/async.h` | `janecekvit::thread::async::create` | `janecekvit/thread/async.h` | removed; call `std::async(std::launch::async, ...)`, or use the coroutine tasks that replace it (see [Async](#async)) |
| `thread/sync_thread_pool.h` | `janecekvit::thread::sync_thread_pool` | `janecekvit/thread/sync_thread_pool.h` | unchanged |
| `tracing/trace.h` | `janecekvit::tracing::*` | `janecekvit/tracing/trace.h` | unchanged |
| none | none | `janecekvit/framework.h` | includes every header above |

The installed package moves from `<prefix>/include/framework/` to `<prefix>/include/`, and `find_package(framework 1.x)` no longer accepts 2.0.

## Features

### Exception Handling

This header file, `janecekvit/exception/exception.h` and provides a custom exception handling mechanism in C++. 

It extends the standard std::exception to include detailed error messages with `std::source_location` and `std::thread::id` information.
The `throw_exception` template class simplifies throwing exceptions with formatted messages.
`wide_exception` lives in `janecekvit/exception/wide_exception.h`; `exception.h` includes it, so one include gives both classes.

- **Custom exception class**: Extends std::exception for more informative error handling.
- **Formatted error messages**: Supports formatting error messages using std::format and std::vformat. The text is a format string only when arguments follow it; a text without arguments is kept as written, braces included.
- **Wide text**: `exception` takes narrow formats only. `wide_exception` derives from it, takes a wide format and keeps the wide text in `wide_error()`.

```cpp
#include "janecekvit/exception/exception.h"
#include <iostream>

using namespace janecekvit;

// With std::format support (C++20, requires macOS 13.3+ or Linux/Windows)
#if defined(JANECEKVIT_HAS_STD_FORMAT)
try
{
	throw exception::exception("Error code {}: {}", std::make_tuple(404, "Not Found"));
	throw exception::exception(std::source_location::current(), std::this_thread::get_id(), "Error code {}: {}", 404, "Not Found");
}
catch (const std::exception& ex)
{
	std::cerr << ex.what() << std::endl;
}
#else
// Without std::format support (macOS < 13.3) - use pre-formatted messages
try
{
	throw exception::exception("Error code 404: Not Found");
	throw exception::exception("Error code 404: Not Found", std::source_location::current(), std::this_thread::get_id());
}
catch (const std::exception& ex)
{
	std::cerr << ex.what() << std::endl;
}
#endif
```
\
Using `wide_exception` for wide text
```cpp
#include "janecekvit/exception/exception.h"
#include <iostream>

using namespace janecekvit;

try
{
	throw exception::wide_exception(L"Cannot open {}", std::make_tuple(std::wstring(L"report.txt")));
}
catch (const exception::wide_exception& ex)
{
	std::wcerr << ex.wide_error() << std::endl;
}
```

`wide_error()` holds the same location and thread as `what()`, followed by the text exactly as it was thrown. A `wide_exception` is an `exception`, so `catch (const exception::exception&)` and `what()` work for it as well: `what()` holds the text encoded as UTF-8, whatever the locale. `throw_exception` with a wide format throws a `wide_exception`.

\
Using `throw_exception` helper
```cpp
#include "janecekvit/exception/exception.h"
#include <iostream>

using namespace janecekvit;

// With std::format support (C++20)
#if defined(JANECEKVIT_HAS_STD_FORMAT)
try
{
	exception::throw_exception("Error code {}: {}", 404, "Not Found");
}
catch (const std::exception& ex)
{
	std::cerr << ex.what() << std::endl;
}
#else
// Without std::format support - use pre-formatted message
try
{
	exception::throw_exception("Error code 404: Not Found");
}
catch (const std::exception& ex)
{
	std::cerr << ex.what() << std::endl;
}
#endif
```

**Note:** Format string support requires `std::format` (C++20) with full floating-point support, which is available on:
- ✅ Linux with GCC 14+ or Clang 18+
- ✅ Windows with MSVC 2022+
- ✅ macOS 13.3 (Ventura) or later
- ❌ macOS < 13.3 - use pre-formatted strings instead

### Extension Methods
This header file, `janecekvit/extensions/extension_method.h` brings C#-style extension methods to any type, including standard and third-party types, through `operator |`.
`subject | extension` calls `extension(subject)` and reads left to right like `subject.Extension()`.

- **`extension_method`**: Wraps one callable taking the subject. Write the extension as a single lambda.
- **`extension_method_with_arguments`**: Wraps one callable taking the subject followed by further arguments. `extension(arguments...)` binds them after the subject and returns an `extension_method`.
- **Composition**: `extension1 | extension2` builds a new extension that applies `extension1`, then `extension2`.
- **Predicates**: `!extension`, `extension1 && extension2` and `extension1 || extension2` build new extensions, so a combined predicate is a value you can name and pass to algorithms without writing a lambda. They combine extensions only, so the built-in operators over `bool` stay untouched, and `&&` / `||` short-circuit when the predicate is applied.
- **Function objects**: Every extension is callable as `extension(subject)`, so it can be passed to `std::ranges` algorithms and views as a predicate or a projection.
- **Compile-time checks**: A subject the extension does not accept removes `operator |` from overload resolution ("no match for operator|") instead of failing inside the lambda. Application is `constexpr` and propagates `noexcept`, and a stateless extension is an empty object.

Example: `person` gets "methods" without touching its definition, and its `std::string` member takes a string extension.

```cpp
#include "janecekvit/extensions/extension_method.h"
#include <algorithm>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

using namespace janecekvit;

struct person
{
	std::string name;
	int age = 0;
	std::string email;
};

inline constexpr extensions::extension_method trim{ [](std::string_view text) noexcept
	{
		const auto first = text.find_first_not_of(' ');
		if (first == std::string_view::npos)
			return std::string_view{};

		return text.substr(first, text.find_last_not_of(' ') - first + 1);
	} };

inline constexpr extensions::extension_method is_adult{ [](const person& value) noexcept
	{
		return value.age >= 18;
	} };

inline constexpr extensions::extension_method_with_arguments has_email_domain{ [](const person& value, std::string_view domain) noexcept
	{
		return value.email.ends_with(domain);
	} };

const person alice{ "  Alice  ", 34, "alice@example.com" };
std::string_view name = alice.name | trim; // "Alice"
static_assert(("  Bob  " | trim) == "Bob");
bool colleague = alice | (is_adult && has_email_domain("@example.com")); // true

const auto is_external_adult = is_adult && !has_email_domain("@example.com");
std::vector<person> people{ alice, { "Bob", 16, "bob@mail.com" }, { "Carol", 41, "carol@mail.com" } };
auto external_adult_count = std::ranges::count_if(people, is_external_adult); // 1
auto external_adults = people | std::views::filter(is_external_adult);        // Carol
```

`|` applies an extension to a subject you already have. `!`, `&&` and `||` build a predicate before there is any subject, so `is_external_adult` is named once and passed to `count_if` or `filter` instead of a lambda such as `[](const person& value) { return (value | is_adult) && !(value | has_email_domain("@example.com")); }`.

Three rules to keep in mind:

- **Precedence**: `|` binds tighter than `&&` and `||`. `alice | is_adult && has_email_domain("@example.com")` parses as `(alice | is_adult) && has_email_domain("@example.com")` and does not compile. Write `alice | (is_adult && has_email_domain("@example.com"))`.
- **Lifetime of bound arguments**: `extension(arguments...)` decay-copies its arguments into the returned extension, so a `std::string` argument is owned by it. A non-owning argument such as `std::string_view` or `std::span` keeps pointing at its source; when you store the extension beyond the expression that builds it, bind an owning type (`has_email_domain(std::string{ domain })`) or make sure the source outlives the extension.
- **Generic extensions**: Constrain the lambda parameter with a concept or a concrete type. An unconstrained `auto` parameter with a deduced return type is instantiated while `operator |` checks its constraint, so a mismatch becomes a hard error instead of "no match for operator|". Take ranges by forwarding reference (`_Range&&`), because views such as `std::views::filter` cannot be iterated as `const`.

### Memory

#### Cloneable
This header file, `janecekvit/memory/cloneable.h` provides the clone pattern: a copy of an object made through its base class and owned by a `std::unique_ptr`.

- **`memory::cloneable<T>`**: the interface, the base of a hierarchy. It declares `std::unique_ptr<T> clone() const` and a virtual destructor.
- **`memory::cloneable<T, Base>`**: a class of the hierarchy. It derives from `Base` and implements `clone()` with the copy constructor of `T`, so the copy has the type and the state of `T`. It inherits the constructors of `Base`. A class derived further derives through `cloneable` again; a class that does not gets the clone of its base.

```cpp
#include "janecekvit/memory/cloneable.h"
#include <iostream>
#include <memory>

using namespace janecekvit;

struct shape : memory::cloneable<shape>
{
	virtual double area() const = 0;
};

struct circle : memory::cloneable<circle, shape>
{
	double radius = 1.0;

	double area() const override
	{
		return 3.14159 * radius * radius;
	}
};

circle original;
original.radius = 2.0;

const shape& base = original;
std::unique_ptr<shape> copy = base.clone();

std::cout << "Area of the copy: " << copy->area() << std::endl;
```

#### Not Null Pointer
This header file, `janecekvit/memory/not_null_ptr.h` provides simple wrapper around a pointer that ensures the contained pointer is never nullptr. 

The `not_null_ptr` ensures a consistent pointer state throughout its lifetime. 
It includes optimizations to ensure minimal performance impact and supports all common pointer operations.

- **Guarantees Non-Null**: Ensures the pointer is never `nullptr`.
- **Works with Raw and Smart Pointers**: Supports raw pointers, `std::shared_ptr`, and `std::unique_ptr`.
- **In-Place Allocation**: Supports in-place memory allocation using `make_not_null_ptr`.
- **Explicit raw pointer ownership**: A raw pointer is wrapped either as owning, `not_null_ptr<T*>(ptr, memory::owning)` or with a custom deleter, or as non-owning, `not_null_ptr<T*>(ptr, memory::non_owning)` (equivalent to passing `nullptr`). Copies of an owning `not_null_ptr` share the ownership, the deleter is called once by the last copy.
- **Deprecated single-argument raw constructor**: `not_null_ptr<T*>(ptr)` takes ownership and deletes `ptr` with `std::default_delete`, so wrapping the address of a stack object or of an object owned elsewhere is undefined behavior. It still compiles, with a deprecation warning; state the ownership explicitly instead.
- **`make_required`**: `make_required<T*>(ptr, memory::owning)`, `make_required<T*>(ptr, memory::non_owning)` and `make_required<T*>(ptr, deleter)` state the ownership like the constructors. `make_required<T*>(ptr)` takes ownership and is deprecated for the same reason.
- **Move semantics**: A moved-from raw or `std::shared_ptr` based `not_null_ptr` keeps its pointer. `not_null_ptr<std::unique_ptr<T>>` is neither copyable nor movable, because a moved-from `std::unique_ptr` would be null.
- **`get()` is for reading**: `get()` returns a const reference to the stored pointer, so the pointer cannot be replaced, reset or moved out through it (`ptr.get() = nullptr` and `ptr.get().reset()` do not compile). The pointee is reached by `*ptr` and `ptr->`.

```cpp
#include "janecekvit/memory/not_null_ptr.h"
#include <memory>
#include <iostream>

using namespace janecekvit;

auto intPtr = std::make_shared<int>(5);
memory::not_null_ptr<std::shared_ptr<int>> ptr(intPtr);
std::cout << "Pointer value: " << *ptr << std::endl;

// In-place allocation
auto ptr2 = memory::make_not_null_ptr<int>(42);
std::cout << "Pointer value: " << *ptr2 << std::endl;

// Raw pointers state their ownership
int stackValue = 7;
memory::not_null_ptr<int*> observer(&stackValue, memory::non_owning);
memory::not_null_ptr<int*> owner(new int(8), memory::owning);
```

#### Recast
This header file, `janecekvit/memory/recast.h` casts a `std::unique_ptr` to a base or derived form of its type. An empty pointer gives an empty pointer. It throws `std::bad_cast` when the object is not of the target type, and the source keeps its object in that case.

```cpp
#include "janecekvit/memory/recast.h"
#include <memory>

using namespace janecekvit;

struct Base
{
	virtual ~Base() = default;
};

struct Derived : Base
{
	int value = 10;
};

std::unique_ptr<Base> basePtr = std::make_unique<Derived>();
std::unique_ptr<Derived> derivedPtr = memory::recast<Base, Derived>(std::move(basePtr));
```

### Utility

#### Helpers
Small helpers over STL containers, tuples, hashes and strings, one header each:

- **`janecekvit/utility/container.h`**: `utility::execute_on_container` finds a key in a container and calls a callback with the found value; for a missing key it returns a value-initialized result, which looks like a result of the callback. `utility::try_execute_on_container` tells the two apart: it returns a `std::optional` of the result, empty for a missing key, and `bool` for a callback that returns nothing.
- **`janecekvit/utility/tuple.h`**: `utility::tuple::generate`, `utility::tuple::print` and `operator <<` for `std::tuple`. They stay in the nested `utility::tuple` namespace, so they do not meet `std::generate` and `std::print`, and the stream operator is opt-in.
- **`janecekvit/utility/hash.h`**: `utility::hash_combine` combines hashes of multiple values.
- **`janecekvit/utility/conversions.h`**: `utility::conversions::to_string` and `utility::conversions::to_wstring` convert between wide text and UTF-8, whatever the locale, and join containers; text that is not valid becomes U+FFFD. `utility::conversions::to_locale_string` and `utility::conversions::to_locale_wstring` convert by the current C locale and return an empty string for text that locale cannot convert. The nested namespace keeps them apart from `std::to_string` and `std::to_wstring`.

```cpp
#include "janecekvit/utility/container.h"
#include "janecekvit/utility/hash.h"
#include "janecekvit/utility/tuple.h"
#include <unordered_map>
#include <iostream>

using namespace janecekvit;

// Container operation
std::unordered_map<int, int> mapInts;
mapInts.emplace(5, 10);
auto result = utility::execute_on_container(mapInts, 5, [](int& value)
	{
		value += 1;
		return value;
	});
std::cout << "Container operation result: " << result << std::endl;

// Tuple manipulation
auto t = std::make_tuple(1, 2, 3);
std::stringstream ss = utility::tuple::print(t, ", ");
std::cout << "Tuple: " << ss.str() << std::endl;

// Hash computation
size_t hashValue = utility::hash_combine(1, 2.5, std::string("test"));
std::cout << "Combined hash: " << hashValue << std::endl;
```

#### Finally
This header file, `janecekvit/utility/finally.h` provide a mechanism to execute a callback function when an object goes out of scope.

It ensures that a specified callback function is executed when the scope ends, which is useful for resource cleanup.
This is similar to the "finally" block in other programming languages and is useful for ensuring that resources are released correctly.

- **Finally Semantics**: Ensures that a specified callback function is executed when the scope ends.
- **Exception Handling**: Optionally allows handling exceptions in the callback function via a custom exception callback.
- **Type Safety**: Uses C++ concepts and type traits to ensure that the callback function is invocable.

```cpp
#include "janecekvit/utility/finally.h"
#include <fstream>
#include <iostream>

std::fstream file("test.txt", std::ios::out);
auto cleanup = janecekvit::utility::make_finally([&]
	{
		file.close();
		std::cout << "Cleanup code executed." << std::endl;
	});

std::cout << "Function body." << std::endl;
// Cleanup code will be executed when `cleanup` goes out of scope
```
\
Using a custom exception callback:
```cpp
#include "janecekvit/utility/finally.h"
#include <fstream>
#include <iostream>
#include <stdexcept>

std::fstream file("test.txt", std::ios::out);
auto cleanup = janecekvit::utility::make_finally([&]
	{
		if (file.is_open())
		{
			file.close();
			std::cout << "Cleanup code executed." << std::endl;
		}
		else
			throw std::runtime_error("Exception in cleanup.");
	},
	[](const std::exception& ex)
	{
		std::cerr << "Exception caught: " << ex.what() << std::endl;
	});

std::cout << "Function body." << std::endl;
// Cleanup code will be executed when `cleanup` goes out of scope
```

#### Lazy
This header file, `janecekvit/utility/lazy.h` provides a lazy evaluation mechanism of stored callable functions in C++.

The `lazy_action` class template and the `make_lazy` function template provide a mechanism to store a callable function and its arguments, and to evaluate the function lazily when needed. 
- **Lazy Evaluation**: Stores a callable function and its arguments, and evaluates the function only when needed.
- **Called without arguments**: `action()` always uses the stored arguments; to vary one, pass an lvalue and change the variable before the call.
- **Argument Storage**: Rvalue arguments are stored by value, lvalue arguments by reference, so the evaluation sees their current value (they must outlive the `lazy_action`).
- **No type erasure**: `lazy_action<_F, _Args...>` holds the callable itself, so creating one allocates nothing; `make_lazy` and the constructor (`lazy_action action(callback, 5, 6)`) deduce both.
- **Trace argument**: a `lazy_action` passed to `trace::log` runs only when the line is written.

```cpp
#include "janecekvit/utility/lazy.h"
#include <iostream>

using namespace janecekvit;

auto multiply = [](int a, int b)
{
	return a * b;
};
int factor = 5;
auto lazyMultiply = utility::make_lazy(std::move(multiply), 2, factor);

// The function is not evaluated until this point
int result = lazyMultiply();
std::cout << "Result: " << result << std::endl; // Output: Result: 10

// factor is an lvalue, so it is stored by reference and the next call sees its new value
factor = 9;
int newResult = lazyMultiply();
std::cout << "New Result: " << newResult << std::endl; // Output: New Result: 18
```

#### Property
This header file, `janecekvit/utility/property.h` aa way to define properties with customizable getter and setter functions in C++.

It allows for controlled access to the internal value of a resource, enabling encapsulation and data hiding. 
The visibility of the getter and setter methods can be modified using access control types.

- **Getter/Setter Mechanism**: Provides a way to define properties with getter and setter functions, can be assign directly or using lambda functions.
- **Access Control**: Allows modifying the visibility of getter and setter methods using access control types by set visibility to parent class `property<T, public_access, public_access>`.
- **Type Safety**: Ensures that the getter and setter functions are invocable with the provided arguments.
- **Flexible Initialization**: Supports various ways to initialize the property, including direct value assignment and lambda functions for custom getter and setter logic.
- **Assignment from another property**: `a.value = b.value` copies the value together with the getter and setter of `b.value`. It follows the setter access: with a private setter only the owner can do it.
- **References write past the setter**: A reference or pointer taken from a property with a public setter (`int& r = prop`, `prop->member`, `&prop`) writes the value directly; only assignment and `set()` call the setter.
- **Private getter**: With a private getter the reference and the pointer to the value (`int& r = prop`, `prop->member`, `&prop`) are private to the owner as well, also when the setter is public; assignment and `set()` follow the setter access alone.
- **Exceptions**: An exception thrown by a getter or setter reaches the caller of the property.

```cpp
#include "janecekvit/utility/property.h"
#include <iostream>

using namespace janecekvit;

int hiddenValue = 10;
utility::property<int> property(
    [&]() -> const int& { return hiddenValue; },
    [&](const int& newValue) { hiddenValue = newValue * newValue; }
);

std::cout << "Initial value: " << static_cast<int>(property) << std::endl;

property = 5;
std::cout << "Updated value: " << static_cast<int>(property) << std::endl;
```
\
Property visibility control in parent class
```cpp
#include "janecekvit/utility/property.h"

using namespace janecekvit;

struct private_property
{ // private get and set
	utility::property<int, private_property, private_property> value = 20;
};

struct public_property
{ // public get and set
	utility::property<int> value = 20;
};

struct public_get_property
{ // public get and private set
	utility::property<int, public_get_property> value = 20;
};

struct public_set_property
{ // private get and public set
	utility::property<int, utility::public_access, public_set_property> value = 20;
};

private_property privProperty;
// privProperty.value = 10;
// auto valuePriv = privProperty.value;

public_property pubProperty;
pubProperty.value = 10;
auto valuePub = pubProperty.value;

public_get_property pubGetProperty;
// pubGetProperty.value = 10;
const int& valuePubGet = const_cast<const public_get_property&>(pubGetProperty).value;

public_set_property pubSetProperty;
pubSetProperty.value = 10;
```

### Storages

#### Heterogeneous Container
This header file, `janecekvit/storage/heterogeneous_container.h` and provides a utility for storing and managing copy-constructible objects of various types in a single container. 

It implements the lazy evaluation idiom to enable processing input arguments as late as possible. 
The container supports type-safe access to the stored objects and provides various methods for retrieving and manipulating the stored data.

- **Lazy Evaluation**: Enables processing input arguments as late as possible.
- **Type-Safe Access**: Provides type-safe access to the stored objects.
- **Known types**: Known types are optimized for performance and they are stored in `std::variant`
- **Unknown types**: Unknown types rest of types and there are internally stored in std::any.
- **User defined types**: Extended known types e.g. `storage::heterogeneous_container<my_custom_type>` to improve performance impact.
- **Iteration**: The container is a forward range of its `item`s, so range-based `for` and `std::ranges` algorithms work on it; `item::is_type<T>()` and `item::get<T>()` read one item.
- **Construction**: A single value does not convert to a container implicitly: write `heterogeneous_container<>(5)`. Several values still do, as in `heterogeneous_container<> values = { 1, 2.5 };`.
- **Missing types**: `size<T>()`, `empty<T>()`, `contains<T>()` and `clear<T>()` accept a type the container does not hold; `get<T>()`, `first<T>()`, `visit<T>()` and the `call` functions throw `bad_access` for a type that was never stored.
- **Arrays and pointers**: A string literal is stored as `const char*` and a pointer as the pointer it is; the container does not copy what they point to. An array with writable elements, such as a local `char buffer[16]`, does not compile, because it would be stored as a pointer into that buffer. Pass a `std::string`, or pass the pointer explicitly.

```cpp
#include "janecekvit/storage/heterogeneous_container.h"
#include <iostream>
#include <string>
#include <functional>

using namespace janecekvit;

storage::heterogeneous_container<> container;

container.emplace(42);
container.emplace(std::string("Hello World"));
container.emplace(3.14);
container.emplace(std::function<int(int)>([](int x)
	{
		return x * 2;
	}));

int intValue = container.first<int>();
auto strings = container.get<std::string>();
for (const auto& str : strings)
{
	std::cout << str.get() << std::endl;
}

int result = container.call_first<std::function<int(int)>>(21);
std::cout << "Result: " << result << std::endl;
```

#### Parameter Pack
This header file, `janecekvit/storage/parameter_pack.h` and provides a utility for managing variadic arguments using the parameter pack pattern. 

It implements the lazy evaluation idiom to enable processing input arguments as late as possible.
It could be used in virtual interface functions or in functions that require a variable number of arguments.

- **Lazy Evaluation**: Enables processing input arguments as late as possible.
- **Variadic Argument Handling**: Supports forwarding and storing variadic arguments.
- **Type-Safe Retrieval**: Allows retrieving packed parameters by type.
- **Exception Handling**: Throws `std::invalid_argument` when the number of arguments received in `get` methods is incorrect.
- **Arrays and pointers**: As in `heterogeneous_container`, a string literal is packed as `const char*`, and an array with writable elements does not compile.

```cpp
#include "janecekvit/storage/parameter_pack.h"
#include <iostream>
#include <string>

using namespace janecekvit;

// Create a parameter pack
storage::parameter_pack pack(42, std::string("Hello"), 3.14);

// Retrieve parameters as a tuple (C++20 and above)
auto [intValue, strValue, doubleValue] = pack.get_pack<int, std::string, double>();

// Print the retrieved values
std::cout << "Integer: " << intValue << std::endl;
std::cout << "String: " << strValue << std::endl;
std::cout << "Double: " << doubleValue << std::endl;
```

#### Resource Wrapper
This header file, `janecekvit/storage/resource_wrapper.h` provides a way to manage resources by the RAII pattern, ensuring that resources are properly released when the wrapper goes out of scope. 


- **RAII Pattern Implementation**: The template wraps resources and ensures they are properly released using a custom deleter when the wrapper goes out of scope.
- **Custom Deleters**: Allows specifying custom deleter functions to manage resources that require special cleanup procedures.
- **Exception Handling in Destructors**: Optionally allows handling exceptions in destructors via a custom exception callback, while being cautious of the risks involved.
- **Null resource**: As with `std::unique_ptr`, the deleter never runs for a resource that compares equal to `nullptr`: neither for one passed in, such as the result of a failed `fopen`, nor for the one `reset()` leaves behind.

```cpp
#include "janecekvit/storage/resource_wrapper.h"
#include <fstream>
#include <iostream>

using namespace janecekvit;

auto fileWrapper = storage::resource_wrapper(
	std::fstream("example.txt", std::ios::out),
	[](std::fstream& file)
	{
		if (file.is_open())
		{
			file.close();
		}
	});

if (fileWrapper->is_open())
	fileWrapper->clear();

fileWrapper.update([](std::fstream& file)
	{
		file << "Additional content." << std::endl;
	});
```
\
Using a custom exception callback:
```cpp
#include "janecekvit/storage/resource_wrapper.h"
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace janecekvit;

auto fileWrapperWithExceptionHandling = storage::resource_wrapper(
		std::fstream("example.txt", std::ios::out),
		[](std::fstream& file)
		{
			// Custom deleter logic that might throw
			if (file.bad())
			{
				throw std::runtime_error("File stream is in a bad state.");
			}
			if (file.is_open())
			{
				file.close();
			}
		},
		[](const std::exception& ex)
		{
			// Custom exception handling logic
			std::cerr << "Exception in resource deleter: " << ex.what() << std::endl;
		});
```


### Synchronization primitives

#### Concurrent Data Structures
This header file, `janecekvit/synchronization/concurrent.h` provides a set of thread-safe concurrent containers and synchronization mechanisms that uses RAII pattern. 

It includes wrappers around standard STL containers to make them thread-safe and provides methods for exclusive and concurrent access to resources.

It provides the following key components:

- **`resource_owner`**: A template class that owns a resource and provides thread-safe access to it via exclusive or concurrent holders.
- **Shallow copy**: A copy of a `resource_owner` shares the resource and its mutex with the original, like a copy of a `std::shared_ptr`. `set()` assigns into the shared resource, so every copy sees the new value. Assigning one owner to another is not synchronized: do not assign to an owner while one of its holders lives.
- **`exclusive_resource_holder`**: Grants exclusive (write) access to the resource, ensuring no other threads can access it concurrently.
- **`concurrent_resource_holder`**: Grants concurrent (read) access to the resource, allowing multiple threads to read the resource simultaneously. The access is read-only: it exposes const references and const iterators only, so use `at()` or `find()` instead of `operator[]` on maps.
- **Holder lifetime**: A reference, pointer or iterator taken from a holder is valid only while that holder lives. Taken from a temporary holder, as in `const auto& values = owner.concurrent().get();`, it outlives the lock. Clang reports this as `-Wdangling`; other compilers accept it silently. Keep the holder in a variable, or copy the value.
- **Debugging Support**: The build-dependent aliases track lock details (thread, time, `std::source_location`) unless `NDEBUG` or `SYNCHRONIZATION_NO_TRACKING` is defined, and switch to runtime-configurable tracking when `SYNCHRONIZATION_RUNTIME_TRACKING` is defined. These macros change the alias type, so every translation unit and library linked together must be built with the same setting; use the explicit `_debug` / `_release` / `_runtime` types to avoid the dependency. With MSVC the linker enforces it: objects built with different settings fail to link with `LNK2038` for `janecekvit_lock_tracking`.

```cpp
#include "janecekvit/synchronization/concurrent.h"
#include <unordered_map>
#include <iostream>

using namespace janecekvit::synchronization;

concurrent::resource_owner<std::unordered_map<int, int>> resourceMap;
concurrent::unordered_map<int, int> resourceMapAlias;

// Exclusive access to modify the resource
{
	auto&& exclusiveAccess = resourceMap.exclusive();
	exclusiveAccess->emplace(1, 42);
} // The resource is unlocked here

// Concurrent(shared) access to read the resource
{
	auto&& concurrentAccess = resourceMap.concurrent();
	int value = concurrentAccess->at(1);
	std::cout << "Value: " << value << std::endl;
} // Multiple threads can perform concurrent reads
```
\
Example for getting information about the locks in debug mode
```cpp
#include "janecekvit/synchronization/concurrent.h"
#include <unordered_map>

using namespace janecekvit::synchronization;

// Release version - no lock tracking
concurrent::resource_owner_release<std::unordered_map<int, int>> resourceMapRelease;

// Debug version - compile-time enabled lock tracking
concurrent::resource_owner_debug<std::unordered_map<int, int>> resourceMapDebug;

// Runtime version - runtime-configurable lock tracking with custom callbacks
concurrent::resource_owner_runtime<std::unordered_map<int, int>> resourceMapRuntime;

// Build-dependent alias
// debug tracking when NDEBUG is not defined (debug build)
// no tracking when NDEBUG is defined (release build) or SYNCHRONIZATION_NO_TRACKING is defined
// runtime tracking when SYNCHRONIZATION_RUNTIME_TRACKING is defined
concurrent::unordered_map<int, int> resourceMapAlias;

// Get the lock details for tracked resource owners
auto exclusiveDetails = resourceMapDebug.get_exclusive_lock_details();
auto concurrentDetails = resourceMapDebug.get_concurrent_lock_details();
```
\
Example for runtime policy with enable/disable and logging
```cpp
#include "janecekvit/synchronization/concurrent.h"
#include <unordered_map>
#include <iostream>

using namespace janecekvit::synchronization;

// Enable tracking
lock_tracking_runtime::enable_tracking();

// Register static logging callback for lock events
lock_tracking_runtime::set_logging_callback(
    [](const lock_information& info, const void* mutex_ptr)
    {
        std::cout << "Lock acquired at: "
		  		  << info.Location.file_name() << ":"
		  		  << info.Location.line() << " for mutex: "
		  		  << mutex_ptr << std::endl;
    });

// Create runtime policy resource owner
concurrent::resource_owner_runtime<std::unordered_map<int, int>> resourceMap;

// Lock operations will now trigger the logging callback
{
    auto exclusive = resourceMap.exclusive();
    exclusive->emplace(1, 42);
}

// Disable tracking and clear logging
lock_tracking_runtime::disable_tracking();
lock_tracking_runtime::clear_logging_callback();
```

The callback runs on the locking thread, under the lock it reports, so it must not lock the same owner. Locks that the callback takes on other tracked owners are not reported, so it may write into a `concurrent::` container or a `tracing::trace`. `set_logging_callback` and `clear_logging_callback` wait for a running callback to return; a lock acquired meanwhile does not wait for them and is not reported.

#### Mirrored Resource Owner
The header `janecekvit/synchronization/mirrored.h` provides `mirrored::resource_owner<T>`, an owner for read-mostly data that keeps two mirrored instances of `T` (the left-right algorithm of Ramalhete and Correia). Readers never wait for a writer's work; a writer applies every change to both instances, so a write neither copies `T` nor allocates.

- **`read(callable)`** calls the callable with the instance readers currently see and returns its result by value (a reference result is copied before the read ends). A read only counts itself in on a cache line of its own thread, so reads scale with the number of threads. A long read delays every writer until it returns, and `update()` from inside the callable deadlocks. So does a read that waits for something only the waiting writer can provide.
- **`update(callable)`**: writers are serialized by a mutex. The callable is applied to the instance readers do not see, readers are switched over to it, the writer waits until running reads have left the other instance, and the callable is applied there too. A writer that waits longer than a short spin sleeps, and the last reader it waits for wakes it on its way out; no other read pays more than one load of an atomic for that. It runs twice, so it must be deterministic: no random numbers, clocks, generated ids or moving out of captured state. A throw from the first run publishes nothing; a throw from the second keeps the change published; either way both instances end equal.
- `T` must be copy-constructible and copy-assignable, and the owner holds two instances of it for its whole lifetime. Aliases name the owner of a standard container: `mirrored::vector<int>`, `mirrored::unordered_map<std::string, int>`, `mirrored::array<int, 4>` and the like.
- Without `NDEBUG`, `update()` called from inside `read()` or `update()` of the same owner on the same thread throws `std::logic_error` instead of deadlocking; with `NDEBUG` the check costs nothing and the call deadlocks. Build every translation unit that shares an owner with the same `NDEBUG` setting.
- **When to use it.** It fits read-mostly data next to reads that must scale or keep a low latency, also a large `T` written often, such as a map with thousands of nodes: a write costs two applications of the change, never a copy of the whole `T`. A reader that needs a consistent snapshot beyond one call can keep a `std::shared_ptr<const X>` inside `T` and copy it out. A change that cannot run twice, writes running back to back, or a `T` that must not exist twice in memory stay with `std::mutex` or `concurrent::resource_owner`.

```cpp
#include "janecekvit/synchronization/mirrored.h"
#include <iostream>
#include <string>
#include <unordered_map>

using namespace janecekvit::synchronization;

mirrored::resource_owner<std::unordered_map<std::string, int>> settings;

// The change is applied to both instances, so it must be deterministic
settings.update([](std::unordered_map<std::string, int>& values)
	{
		values["timeout"] = 30;
	});

// The result comes back by value, never as a reference into an instance
const int timeout = settings.read([](const std::unordered_map<std::string, int>& values)
	{
		return values.at("timeout");
	});
std::cout << timeout << std::endl; // 30
```

#### Lock-owner Mechanisms
This header file, `janecekvit/synchronization/lock_owner.h` provides a set of synchronizing primitives for managing thread synchronization.
It provides detailed information about the locks usage including the thread ID, Timestamp and `std::source_location`.

It provides the following key components:
- **`lock_owner`**: Provides a mechanism to manage the ownership of locks, including exclusive and concurrent locks.
- **`exclusive_lock_owner`**: A class that provides exclusive ownership of a lock, allowing only one thread to hold the lock at a time.
- **`concurrent_lock_owner`**: A class that provides concurrent ownership of a lock, allowing multiple threads to hold the lock simultaneously.
- **Debugging Support**: The build-dependent aliases track lock details (thread, time, `std::source_location`) unless `NDEBUG` or `SYNCHRONIZATION_NO_TRACKING` is defined, and switch to runtime-configurable tracking when `SYNCHRONIZATION_RUNTIME_TRACKING` is defined. These macros change the alias type, so every translation unit and library linked together must be built with the same setting; use the explicit `_debug` / `_release` / `_runtime` types to avoid the dependency. With MSVC the linker enforces it: objects built with different settings fail to link with `LNK2038` for `janecekvit_lock_tracking`.

```cpp
#include "janecekvit/synchronization/lock_owner.h"

using namespace janecekvit::synchronization;

lock_owner<> lock;
bool nonThreadSafeLogic = false;

// Exclusive access
{
	auto&& exclusiveAccess = lock.exclusive();
	nonThreadSafeLogic = true; // Simulate some non-thread-safe logic
}

// Concurrent(shared) access
{
	auto&& concurrentAccess = lock.concurrent();
	auto result = nonThreadSafeLogic; // Simulate reading the resource
}
```
\
Example for getting information about the locks in debug mode
```cpp
#include "janecekvit/synchronization/lock_owner.h"

using namespace janecekvit::synchronization;

// Release version - no lock tracking
lock_owner_release<> lockRelease;

// Debug version - compile-time enabled lock tracking
lock_owner_debug<> lockDebug;

// Runtime version - runtime-configurable lock tracking with custom callbacks
lock_owner_runtime<> lockRuntime;

// Build-dependent alias
// debug tracking when NDEBUG is not defined (debug build)
// no tracking when NDEBUG is defined (release build) or SYNCHRONIZATION_NO_TRACKING is defined
// runtime tracking when SYNCHRONIZATION_RUNTIME_TRACKING is defined
lock_owner<> lockAlias;

// Get the lock details for tracked lock owners
auto exclusiveDetails = lockDebug.get_exclusive_lock_details();
auto concurrentDetails = lockDebug.get_concurrent_lock_details();
```
\
Example for runtime policy with enable/disable and logging
```cpp
#include "janecekvit/synchronization/lock_owner.h"
#include <iostream>

using namespace janecekvit::synchronization;

// Enable tracking
lock_tracking_runtime::enable_tracking();

// Register static logging callback for lock events
lock_tracking_runtime::set_logging_callback(
    [](const lock_information& info, const void* mutex_ptr)
    {
        std::cout << "Lock acquired at: "
		  		  << info.Location.file_name() << ":"
		  		  << info.Location.line() << " for mutex: "
		  		  << mutex_ptr << std::endl;
    });

// Create runtime policy lock owner
lock_owner_runtime<> lock;

bool nonThreadSafeLogic = false;

// Lock operations will now trigger the logging callback
{
    auto exclusive = lock.exclusive();
    nonThreadSafeLogic = true;
}

// Disable tracking and clear logging
lock_tracking_runtime::disable_tracking();
lock_tracking_runtime::clear_logging_callback();
```


#### Signalization
This header file, `janecekvit/synchronization/signal.h` provides a mechanism for thread synchronization. 
It allows threads to wait for a signal and can be configured to reset automatically after each wait or to require manual reset. 
It supports different synchronization primitives such as `std::condition_variable_any`, `std::condition_variable`, and `std::binary_semaphore`.
Manual reset works only with `std::condition_variable_any` and `std::condition_variable`.


- **Thread Synchronization**: Provides a mechanism for synchronizing threads using signals.
- **Auto-Reset**: `signalize()` releases one waiter and the signal is consumed. `signalize_all()` releases all current waiters; when nobody waits, the signal stays set for the next waiter.
- **Manual-Reset**: Behaves like a Windows manual-reset event. The signal stays set and releases every waiter until `reset()` is called. `reset()` does not release blocked waiters; waiters blocked at the time of `signalize()` are released even when `reset()` follows immediately.
- **Lifetime**: A waiter may destroy the signal as soon as its wait has returned with the signal; the `signalize()` that released it no longer touches the signal by then.
- **Flexible Synchronization Primitives**: Can be used with std::condition_variable_any, std::condition_variable, and std::binary_semaphore.
- **Predicate Support**: Allows waiting with a predicate to customize the wake-up condition.

Using `std::condition_variable_any` and `std::condition_variable`
```cpp
#include "janecekvit/synchronization/signal.h"
#include <condition_variable>
#include <mutex>
#include <thread>
#include <chrono>
#include <iostream>

using namespace janecekvit;

synchronization::signal<std::condition_variable, true> s; // manual reset = true

std::mutex mtx;
std::thread t([&]() mutable
	{
		std::unique_lock<std::mutex> lock(mtx);
		s.wait(lock);
		std::cout << "Worker thread signaled." << std::endl;
	});

std::this_thread::sleep_for(std::chrono::seconds(1));
s.signalize();

t.join();
```
\
Using `std::binary_semaphore`
```cpp
#include "janecekvit/synchronization/signal.h"
#include <semaphore>
#include <thread>
#include <chrono>
#include <iostream>

using namespace janecekvit;

synchronization::signal<std::binary_semaphore> s; // auto reset, manual reset is not supported with semaphores
std::thread t([&]() mutable
	{
		s.wait();
		std::cout << "Worker thread signaled." << std::endl;
	});

std::this_thread::sleep_for(std::chrono::seconds(1));
s.signalize();

t.join();
```

#### Wait for Multiple Signals
This header file, `janecekvit/synchronization/wait_for_multiple_signals.h` provides a mechanism for waiting on multiple signals in C++. 

Each value of the enum is an auto-reset signal of its own and one wait covers all of them, like `WaitForMultipleObjects` on Windows.
It supported synchronization primitives are, `std::condition_variable_any`, `std::condition_variable` and `std::binary_semaphore`.

- **Multiple Signal Waiting**: A wait returns one signaled state and resets it. The other signaled states stay signaled and are returned by the next waits, so no state is lost when several are signalized before a waiter runs.
- **Order**: When several states are signaled, a wait returns the one with the lowest value first, as `WaitForMultipleObjects` returns the lowest index. Put the state that must win, such as a stop request, first in the enum.
- **Auto-Reset**: Signalizing a state that is already signaled changes nothing; it releases one wait, not two.
- **Flexible Synchronization Primitives**: Can be used with std::condition_variable_any, std::condition_variable, and std::binary_semaphore.
- **Predicate Support**: Allows waiting with a predicate to customize the wake-up condition. A wait that its predicate ends while no state is signaled returns the state that was signalized last.
- **Timeout Support**: Supports waiting with timeouts using wait_for and wait_until methods; they return an empty `std::optional` when the time runs out.

Using `std::condition_variable_any` and `std::condition_variable`
```cpp
#include "janecekvit/synchronization/wait_for_multiple_signals.h"
#include <condition_variable>
#include <mutex>
#include <thread>
#include <chrono>
#include <iostream>

using namespace janecekvit;

enum class signal_state
{
	signal1,
	signal2
};

synchronization::wait_for_multiple_signals<signal_state, std::condition_variable> wfms;

std::mutex mtx;
std::thread t([&]() mutable
	{
		std::unique_lock<std::mutex> lock(mtx);
		signal_state state = wfms.wait(lock);
		std::cout << "Worker thread signaled with state: " << static_cast<int>(state) << std::endl;
	});

std::this_thread::sleep_for(std::chrono::seconds(1));
wfms.signalize(signal_state::signal1);

t.join();
```
\
Using `std::binary_semaphore`
```cpp
#include "janecekvit/synchronization/wait_for_multiple_signals.h"
#include <semaphore>
#include <thread>
#include <chrono>
#include <iostream>

using namespace janecekvit;

enum class signal_state
{
	signal1,
	signal2
};

synchronization::wait_for_multiple_signals<signal_state, std::binary_semaphore> wfms;
std::thread t([&]() mutable
	{
		signal_state state = wfms.wait();
		std::cout << "Worker thread signaled with state: " << static_cast<int>(state) << std::endl;
	});

std::this_thread::sleep_for(std::chrono::seconds(1));
wfms.signalize(signal_state::signal1);

t.join();
```

### Multi-threaded Extensions

#### Async
This header file, `janecekvit/thread/async.h` provides coroutine tasks in the style of `async` and `await`. A function that returns `async::task<T>` reads from top to bottom: `co_await` suspends it without blocking a thread and `co_return` hands the result to whoever awaits it.

- **`task<T>`**: Lazy and move-only. Calling the function only creates the task; it starts to run when it is awaited with `co_await` or passed to `sync_wait`, `start`, `spawn` or `when_all`. An exception that leaves the task is rethrown where the task is awaited.
- **`sync_wait(task)`**: Runs the task and blocks the calling thread until it finishes. It is the way out of coroutines into ordinary code, such as `main` or a test.
- **`start(task)`**: Starts the task on the calling thread, which runs it up to its first suspension, and returns a `std::future` of the result. The destructor of that future does not wait, so a task whose future is discarded keeps running on its own.
- **`spawn(task)`**: Starts the task the same way and returns a `spawned_task<T>` to `co_await` later, the way a C# `Task` runs from the call and is awaited afterwards. Awaiting it does not block a thread: the coroutine is suspended and continues on the thread where the task finishes, or at once when the task has already finished. A `spawned_task` is move-only and awaited once; when it is discarded, the task keeps running on its own.
- **`when_all(tasks...)`** and **`when_all(std::vector<task<T>>)`**: Start every task and finish when all of them have finished. The results come back in the order of the arguments, as a `std::tuple` (`std::monostate` for a `task<>`) or as a `std::vector`; a vector of `task<>` gives a `task<>`. The first exception in that order is rethrown once the remaining tasks have finished.
- **`run_on(pool, function)`** and **`co_await pool.schedule()`**: Move the work to a `sync_thread_pool`. A task runs on the thread that started it until it awaits something that changes the thread, and then continues on the thread that finished the awaited operation.
- **Cancellation**: A task takes a `std::stop_token` parameter, the way a C# method takes a `CancellationToken`, and the caller keeps the `std::stop_source`. `throw_if_stop_requested(token)` throws `async::operation_canceled`, which reaches the awaiting code like any other exception. `run_on(pool, function, token)` does not call the function when the stop was requested before a thread of the pool took it. `co_await pool.schedule()` throws `operation_canceled` as well when `pool.clear()` drops the coroutine from the queue; the coroutine then continues on the thread that called `clear()`.

| C# | `janecekvit::thread::async` |
| --- | --- |
| `async Task<int> F()` | `async::task<int> f()` with `co_return` |
| `await x` | `co_await x` |
| `Task.Run(fn)` | `async::run_on(pool, fn)` or `co_await pool.schedule()` |
| `task.GetAwaiter().GetResult()` | `async::sync_wait(std::move(task))` |
| `Task.WhenAll(a, b)` | `co_await async::when_all(a(), b())` |
| `var t = F(); ... await t;` | `auto t = async::spawn(f()); ... co_await std::move(t);` |
| a `Task` that is already running, in code that is not a coroutine | `async::start(std::move(task))` |
| `CancellationTokenSource`, `CancellationToken` | `std::stop_source`, `std::stop_token` |
| `token.ThrowIfCancellationRequested()` | `async::throw_if_stop_requested(token)` |
| `OperationCanceledException` | `async::operation_canceled` |
| `Task.Run(fn, token)` | `async::run_on(pool, fn, token)` |
| `ConfigureAwait(false)` | always |

```cpp
#include "janecekvit/thread/async.h"
#include <iostream>

using namespace janecekvit::thread;

async::task<int> square(sync_thread_pool& pool, int value)
{
	co_await pool.schedule();
	co_return value * value;
}

async::task<int> sum_of_squares(sync_thread_pool& pool)
{
	auto [first, second] = co_await async::when_all(square(pool, 3), square(pool, 4));
	co_return first + second;
}

sync_thread_pool pool(4);
int result = async::sync_wait(sum_of_squares(pool));
std::cout << "Task result: " << result << std::endl; // 25
```
\
Start now and await later with `spawn`
```cpp
async::task<int> sum_with_local_work(sync_thread_pool& pool)
{
	auto running = async::spawn(square(pool, 3)); // runs on the pool from now on
	const int local = 4 * 4; // meanwhile on this thread
	co_return co_await std::move(running) + local; // waits only for what is left
}
```
\
Cancellation with `std::stop_token`
```cpp
async::task<int> count_items(sync_thread_pool& pool, std::stop_token token)
{
	int count = 0;
	for (int batch = 0; batch < 10; ++batch)
	{
		async::throw_if_stop_requested(token);
		count += co_await async::run_on(pool, []()
			{
				return 100;
			},
			token);
	}

	co_return count;
}

std::stop_source source;
std::future<int> pending = async::start(count_items(pool, source.get_token()));
source.request_stop();

try
{
	int counted = pending.get(); // 1000 when the task finished before the stop
	std::cout << "Counted: " << counted << std::endl;
}
catch (const async::operation_canceled&)
{
	std::cout << "Canceled" << std::endl;
}
```

Rules that the compiler does not check:

- **No lock across `co_await`**: The coroutine may continue on another thread, and a mutex has to be unlocked by the thread that locked it. Release a holder of `concurrent::resource_owner` (`exclusive()`, `concurrent()`) and every `std::lock_guard` before the next `co_await`.
- **References and captures**: A task keeps a reference parameter as a reference. That is safe when the task is awaited in the expression that creates it (`co_await load(name)`) and dangles when the task outlives the argument, typically with `start`. The same holds for the pool passed to `run_on`, and for the captures of a lambda that is a coroutine: they live in the lambda object, not in the task.
- **`sync_wait` on a pool thread**: It blocks that worker. When every worker waits for tasks queued on the same pool, none of them can run.
- **A task is awaited once**: As an rvalue, `co_await std::move(pending)`.
- **GCC below `-O2`**: GCC 14 does not turn the hand-over between a task and its awaiter into a tail call there, so a loop that awaits a long run of tasks which finish without suspending grows the stack with every iteration. MSVC and Clang keep the stack flat without optimization too.


#### Sync Thread Pool
This header file, `janecekvit/thread/sync_thread_pool.h` provides a fixed-size thread pool that executes tasks from a queue. 

It supports adding tasks and waitable tasks, ensuring efficient task execution and synchronization.
The class uses various synchronization primitives to manage the task queue and worker threads.

- **Fixed-Size Thread Pool**: Manages a fixed number of worker threads to execute tasks. The size is given explicitly, `sync_thread_pool pool(4)`; a size of zero throws `std::invalid_argument`, because such a pool would never run a task.
- **Destruction**: The destructor runs every queued task before it returns. `clear()` drops the tasks no worker has taken yet; the future of a dropped waitable task throws `std::future_error`, and a coroutine that waited after `co_await pool.schedule()` continues on the thread that called `clear()`, where the `co_await` throws `operation_canceled`.
- **Task Queue**: Supports adding tasks to a queue for execution by worker threads. An exception thrown by a task added with `add_task` is caught and discarded; use `add_waitable_task` to observe it.
- **Waitable Tasks**: Allows adding tasks that return a future, enabling synchronization with task completion. An exception thrown by the task is rethrown by `future.get()`.
- **Exceptions when queuing**: `add_task` and `add_waitable_task` propagate exceptions thrown while copying the task or allocating the queue entry; nothing is queued then.
- **Move semantics**: Uses move semantics for tasks, ensuring efficient task management.
- **Coroutines**: `co_await pool.schedule()` continues the awaiting coroutine on a thread of the pool; see [Async](#async).

```cpp
#include "janecekvit/thread/sync_thread_pool.h"
#include <iostream>

using namespace janecekvit;

// Create a thread pool with 4 worker threads
thread::sync_thread_pool pool(4);

// Add a simple task to the thread pool
pool.add_task([]
	{
		std::cout << "Task executed." << std::endl;
	});

// Add a waitable task to the thread pool
auto future = pool.add_waitable_task([]
	{
		return 42;
	});

int result = future.get(); // Wait for the task to complete and get the result
std::cout << "Task result: " << result << std::endl;
```


#### Tracing and Logging

This header file, `janecekvit/tracing/trace.h`, provides level-filtered tracing without macros. A line whose level is off evaluates nothing it was given lazily, and the written lines wait in a thread-safe queue for a consumer.

- **Levels**: `tracing::level` follows syslog, the most important first: `emergency` (0), `alert` (25), `critical` (50), `error` (75), `warning` (100), `notice` (125), `info` (150) and `debug` (200). A line is written when its level is the one given to `set_level` or a more important one, that is when its value is not higher; a new trace writes down to `debug`, `disable()` nothing. A custom level takes a gap or a value beyond `debug`, for example `static_cast<tracing::level>(225)` as a verbose level, which is written only after `set_level` asks for it. `to_syslog_severity` maps a level to `tracing::syslog_severity`, whose eight values are syslog's 0 (emergency) to 7 (debug); a custom level counts as the next less important named level, one beyond `debug` as `debug`.
- **One line**: `trace.log(level, format, arguments...)` reads one atomic and returns before anything is formatted when the level is off.
- **Lazy arguments**: `log` calls an argument that takes no parameters and has no formatter (a lambda, a `utility::lazy_action`, a function) only when the line is written, left to right, and formats what it returns. A callable that has a formatter is printed, never called.
- **No hidden cost**: in C++ the arguments of a call are evaluated before the call, so `log` cannot skip them. It therefore rejects a temporary that is neither such a callable nor trivially copyable, such as a string returned by a function: wrap it in a lambda, store it in a variable first, or give its type a formatter. A cheap result of an expensive call (`int count_slow()`) still passes and still runs.
- **Scopes**: `trace.scope(level)` returns a `trace_scope` that converts to `false` when the level is off, so `if (auto scope = trace.scope(level))` skips a whole block. `scope.log` writes a line at once, as an event of its own, under the same argument rules as `trace.log`; what the block computed into a variable passes as it is, so the block needs no lambda. Every such event carries the time from the start of the scope to its `log` call as `duration()`: a scope started before an operation and logged after it measures the operation, and several lines of one scope time its steps. Text that belongs in one event is put together before the call. A scope is a small value that can be copied, also into another thread, and must not outlive its trace. An `extensions::extension_method` adds a reusable step: `scope | describe_request(request)`.
- **Compile-time format check**: the format string of both `log` members is checked like `std::format`'s, against what the lazy arguments return; a wrong placeholder count or specification does not compile.
- **Events**: each event carries its level, thread, `std::source_location` of the `log` call, `std::chrono::system_clock` time of the write, `duration()` (the time since its scope was started for a line of a scope, zero for a line of `trace.log`) and text, formatted on the calling thread. An exception thrown by a lazy argument or a formatter becomes the text of the line.
- **Text type**: a trace takes format strings and text arguments of its own character type only. `tracing::trace<>` is the wide `tracing::trace<std::wstring>`, `tracing::trace<std::string>` the narrow one; text of the other width does not compile, so the caller converts it, in a lambda when the line may be off. The one text a trace converts itself is the `what()` of an exception caught in a wide trace: it goes through `utility::conversions::to_wstring`, which reads it as UTF-8 and puts U+FFFD in place of bytes that are not valid UTF-8.
- **Consumers**: `get_next_trace`, `get_next_trace_wait` and `get_next_trace_wait_for` take the events in order; a derived class can override `_process` to handle them synchronously. `get_next_trace_wait(stop_token)` ends an endless wait: it returns an empty `std::optional` once a stop is requested and the queue is empty, so a `std::jthread` consumer stops with its thread.
- **Queue limit**: The queue grows without a limit while nobody consumes it. `set_queue_limit(n)` keeps at most `n` events: a line written to a full queue drops the oldest event, and `dropped_events()` counts them.

```cpp
#include "janecekvit/tracing/trace.h"
#include <chrono>
#include <iostream>
#include <string>

using namespace janecekvit;

// std::wstring lines; tracing::trace<std::string> is the narrow one
tracing::trace<> tracer;
tracer.set_level(tracing::level::info);

int user_id = 42;
tracer.log(tracing::level::info, L"User {} logged in", user_id);

// Not called: debug is off
tracer.log(tracing::level::debug, L"Report: {}", [&] { return build_report(); });

// The whole block is skipped while debug is off
if (auto scope = tracer.scope(tracing::level::debug))
{
	const auto report = build_report();
	scope.log(L"Report of {} characters: {}", report.size(), report);
}

// Started before the work: every line is an event of its own that carries the time since the start
const auto request_scope = tracer.scope(tracing::level::info);
load(request);
request_scope.log(L"Request {} loaded", request_id);
process(request);
request_scope.log(L"Request {} processed", request_id);

// A level of your own beyond debug; syslog sees it as debug
constexpr auto verbose = static_cast<tracing::level>(225);
tracer.set_level(verbose);
tracer.log(verbose, L"Cache holds {} items", cache_size);

while (auto event = tracer.get_next_trace_wait_for(std::chrono::seconds(1)))
	std::wcout << static_cast<int>(tracing::to_syslog_severity(event->line_level())) << L' ' << event->data() << L'\n';
```

## License

This project is licensed under the MIT License - see the [LICENSE](LICENSE) file for details.

## Author

- **Vít Janeček** - [Your Profile](https://github.com/janecekvit)

## Acknowledgments

- Inspired by modern C++ best practices and concurrency patterns
- Utilizes C++20 features for enhanced type safety and expressiveness