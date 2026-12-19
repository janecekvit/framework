# C++ Utility Library

This project provides a set of modern C++ utilities, including custom exception handling, thread-safe concurrent data structures, a heterogeneous container for storing and managing objects of various types, and a resource wrapper implementing the RAII pattern.

## Table of Contents

- [Introduction](#introduction)
- [Requirements](#requirements)
- [Installation](#installation)
- [Header layout](#header-layout)
- [Migrating from 1.x](#migrating-from-1x)
- [Examples](#examples)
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

Pulled in as a subproject, the framework builds no tests and no examples, adds no global compiler flags and generates no install rules (set `FRAMEWORK_INSTALL=ON` if you need them).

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
| `exception/exception.h` | `exception(format, std::make_tuple(arguments...))` | `janecekvit/exception/exception.h` | `exception(format, arguments...)`; a tuple left in an old call is now one argument, formatted as a tuple where the standard library formats tuples (C++23) and rejected elsewhere |
| `exception/exception.h` | `throw_exception(format, arguments...)` | `janecekvit/exception/exception.h` | removed: `throw exception(format, arguments...)`, `throw wide_exception(...)` for a wide format |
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

## Examples

The features whose use takes more than a few lines have an example in [`examples/`](examples): one file with one function that runs to the end and prints what it shows. A feature with several variants (a tracking policy, a synchronization primitive, an access tag) has one named case for each, and the line a case prints starts with the type it uses. All of them build into one program, `framework_examples`, when the framework is the top-level project (`FRAMEWORK_BUILD_EXAMPLES`, on by default). Without an argument it runs every example, with a name only that one. CTest runs each as `example.<name>`, so CI builds and runs them with every compiler.

```bash
cmake --preset cpp23-debug -B out/build/cpp23-debug
cmake --build out/build/cpp23-debug --config Debug --target framework_examples
out/build/cpp23-debug/bin/framework_examples property
ctest --test-dir out/build/cpp23-debug -C Debug -R "^example\."
```

| Example | Header under `janecekvit/` | Shows |
| --- | --- | --- |
| [`exception.cpp`](examples/exception.cpp) | `exception/exception.h` | an exception thrown with a format and its arguments, a wide one read as UTF-8, an exception type of your own that inherits the constructors |
| [`extension_method.cpp`](examples/extension_method.cpp) | `extensions/extension_method.h` | extensions over `std::string_view` and a struct, combined predicates in `std::ranges` |
| [`cloneable.cpp`](examples/cloneable.cpp) | `memory/cloneable.h` | a vector of shapes copied through the base class |
| [`not_null_ptr.cpp`](examples/not_null_ptr.cpp) | `memory/not_null_ptr.h` | shared, in-place, owning and non-owning pointers, a rejected null |
| [`property.cpp`](examples/property.cpp) | `utility/property.h` | a thermostat with one member for each kind: a stored value, a setter that clamps, a computed value, a private setter, a private getter |
| [`heterogeneous_container.cpp`](examples/heterogeneous_container.cpp) | `storage/heterogeneous_container.h` | values of several types in one container, read by type |
| [`parameter_pack.cpp`](examples/parameter_pack.cpp) | `storage/parameter_pack.h` | commands with one signature and different arguments |
| [`resource_wrapper.cpp`](examples/resource_wrapper.cpp) | `storage/resource_wrapper.h` | a handle closed by a deleter, a deleter that throws |
| [`concurrent.cpp`](examples/concurrent.cpp) | `synchronization/concurrent.h` | four threads writing one map, a copy that shares the map, the same resource behind `resource_owner_release`, `resource_owner_debug` and `resource_owner_runtime` with the logging callback |
| [`mirrored.cpp`](examples/mirrored.cpp) | `synchronization/mirrored.h` | a reader that keeps reading while the writer updates |
| [`lock_owner.cpp`](examples/lock_owner.cpp) | `synchronization/lock_owner.h` | `lock_owner_release`, `lock_owner_debug` and `lock_owner_runtime` side by side, the logging callback, an owner of a `std::mutex`, which has exclusive locks only |
| [`signal.cpp`](examples/signal.cpp) | `synchronization/signal.h` | an auto reset signal for one worker, a signal kept for a late waiter, a manual reset signal for all, a wait under a shared lock |
| [`wait_for_multiple_signals.cpp`](examples/wait_for_multiple_signals.cpp) | `synchronization/wait_for_multiple_signals.h` | a worker that serves requests in the order of the enum until it is stopped, a timeout, the condition variable variant |
| [`async.cpp`](examples/async.cpp) | `thread/async.h` | a task that runs when it is awaited, an exception rethrown by `co_await`, `when_all` over a pack and a vector, `spawn` with work before the `co_await`, `run` without a pool and with one, `co_await pool.schedule()`, a `std::stop_token` that cancels, `clear()` that cancels a queued coroutine |
| [`sync_thread_pool.cpp`](examples/sync_thread_pool.cpp) | `thread/sync_thread_pool.h` | waitable tasks, tasks finished by the destructor, a failing task whose future outlives the pool |
| [`trace.cpp`](examples/trace.cpp) | `tracing/trace.h` | levels, a lazy argument, scopes and a custom level, read back from the queue |

## Features

### Exception Handling

This header file, `janecekvit/exception/exception.h` and provides a custom exception handling mechanism in C++. 

It extends the standard std::exception to include detailed error messages with `std::source_location` and `std::thread::id` information.
`wide_exception` lives in `janecekvit/exception/wide_exception.h`; `exception.h` includes it, so one include gives both classes.

- **Custom exception class**: Extends std::exception for more informative error handling.
- **Formatted error messages**: The constructors take the text and then its arguments: `exception("Cannot open {}, error {}", path, code)`. The text is a `std::format` string only when arguments follow it; a text without arguments is kept as written, braces included. A format that fails does not throw: `what()` reports the failure and keeps the format.
- **Place of the throw**: The source location and the thread come with the text, in `exception::located_format`, which a text converts to at the place of the call. A derived exception keeps the place of its caller when it inherits the constructors (`using exception::exception;`) or takes a `located_format` and passes it on; one that takes the text as `const char*` reports the line of its own constructor. `exception(location, thread, format, arguments...)` sets both by hand.
- **A tuple is one argument**: `exception("{}", std::make_tuple(1, 2))` formats the tuple itself where the standard library has a formatter for it (C++23) and does not compile without one. To fill several placeholders, pass the elements as the arguments.
- **Wide text**: `exception` takes narrow formats only. `wide_exception` derives from it, takes a wide format and keeps the wide text in `wide_error()`.

Example: [`examples/exception.cpp`](examples/exception.cpp)

`wide_error()` holds the same location and thread as `what()`, followed by the text exactly as it was thrown. A `wide_exception` is an `exception`, so `catch (const exception::exception&)` and `what()` work for it as well: `what()` holds the text encoded as UTF-8, whatever the locale.

**Note:** Format string support requires `std::format` (C++20) with full floating-point support, which is available on:
- ✅ Linux with GCC 14+ or Clang 18+
- ✅ Windows with MSVC 2022+
- ✅ macOS 13.3 (Ventura) or later
- ❌ macOS < 13.3 - use pre-formatted strings instead

`JANECEKVIT_HAS_STD_FORMAT` (`janecekvit/compatibility/compiler_support.h`) is defined where the format strings work; the example tests it to choose between the two.

### Extension Methods
This header file, `janecekvit/extensions/extension_method.h` brings C#-style extension methods to any type, including standard and third-party types, through `operator |`.
`subject | extension` calls `extension(subject)` and reads left to right like `subject.Extension()`.

- **`extension_method`**: Wraps one callable taking the subject. Write the extension as a single lambda.
- **`extension_method_with_arguments`**: Wraps one callable taking the subject followed by further arguments. `extension(arguments...)` binds them after the subject and returns an `extension_method`.
- **Composition**: `extension1 | extension2` builds a new extension that applies `extension1`, then `extension2`.
- **Predicates**: `!extension`, `extension1 && extension2` and `extension1 || extension2` build new extensions, so a combined predicate is a value you can name and pass to algorithms without writing a lambda. They combine extensions only, so the built-in operators over `bool` stay untouched, and `&&` / `||` short-circuit when the predicate is applied.
- **Function objects**: Every extension is callable as `extension(subject)`, so it can be passed to `std::ranges` algorithms and views as a predicate or a projection.
- **Compile-time checks**: A subject the extension does not accept removes `operator |` from overload resolution ("no match for operator|") instead of failing inside the lambda. Application is `constexpr` and propagates `noexcept`, and a stateless extension is an empty object.

Example: [`examples/extension_method.cpp`](examples/extension_method.cpp) gives `person` "methods" without touching its definition, and its `std::string` member takes a string extension.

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

Example: [`examples/cloneable.cpp`](examples/cloneable.cpp)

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

Example: [`examples/not_null_ptr.cpp`](examples/not_null_ptr.cpp)

#### Recast
This header file, `janecekvit/memory/recast.h` casts a `std::unique_ptr` to a base or derived form of its type. An empty pointer gives an empty pointer. It throws `std::bad_cast` when the object is not of the target type, and the source keeps its object in that case.

```cpp
std::unique_ptr<base> item = std::make_unique<derived>();
std::unique_ptr<derived> typed = memory::recast<base, derived>(std::move(item));
```

### Utility

#### Helpers
Small helpers over STL containers, tuples, hashes and strings, one header each:

- **`janecekvit/utility/container.h`**: `utility::execute_on_container` finds a key in a container and calls a callback with the found value; for a missing key it returns a value-initialized result, which looks like a result of the callback. `utility::try_execute_on_container` tells the two apart: it returns a `std::optional` of the result, empty for a missing key, and `bool` for a callback that returns nothing.
- **`janecekvit/utility/tuple.h`**: `utility::tuple::generate`, `utility::tuple::print` and `operator <<` for `std::tuple`. They stay in the nested `utility::tuple` namespace, so they do not meet `std::generate` and `std::print`, and the stream operator is opt-in.
- **`janecekvit/utility/hash.h`**: `utility::hash_combine` combines hashes of multiple values.
- **`janecekvit/utility/conversions.h`**: `utility::conversions::to_string` and `utility::conversions::to_wstring` convert between wide text and UTF-8, whatever the locale, and join containers; text that is not valid becomes U+FFFD. `utility::conversions::to_locale_string` and `utility::conversions::to_locale_wstring` convert by the current C locale and return an empty string for text that locale cannot convert. The nested namespace keeps them apart from `std::to_string` and `std::to_wstring`.

```cpp
int count = utility::execute_on_container(stock, key, [](int& value) { return ++value; });
std::size_t hash = utility::hash_combine(route.from, route.to);
std::wstring wide = utility::conversions::to_wstring(utf8_text);
```

#### Finally
This header file, `janecekvit/utility/finally.h` provide a mechanism to execute a callback function when an object goes out of scope.

It ensures that a specified callback function is executed when the scope ends, which is useful for resource cleanup.
This is similar to the "finally" block in other programming languages and is useful for ensuring that resources are released correctly.

- **Finally Semantics**: Ensures that a specified callback function is executed when the scope ends.
- **Exception Handling**: Optionally allows handling exceptions in the callback function via a custom exception callback.
- **Type Safety**: Uses C++ concepts and type traits to ensure that the callback function is invocable.

```cpp
const auto cleanup = utility::make_finally(
	[&] { connection.close(); },
	[](const std::exception& error) { std::cerr << error.what(); });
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
int tax_percent = 21;
auto total = utility::make_lazy(price_with_tax, 200, tax_percent);
tax_percent = 10;
int result = total(); // computed here, with a tax of 10
```

#### Property
This header file, `janecekvit/utility/property.h`, gives a member the get and set access of a C# property. It has two types:

- `property<T>` holds the value itself and is as large as `T`.
- `accessor_property<T>` holds a getter and a setter; the value lives elsewhere or is computed.

The second and the third template parameter choose who may write and who may read: `public_access` (the default) or the owner type, which makes that side private to the owner. `accessor_property` takes the same parameters.

| Declaration | Read | Write |
| --- | --- | --- |
| `property<int>` | anyone | anyone |
| `property<int, owner>` | anyone | `owner` |
| `property<int, utility::public_access, owner>` | `owner` | anyone |
| `property<int, owner, owner>` | `owner` | `owner` |

`property`
- **Read and write**: Read by conversion (`int x = obj.value`), write by assignment or `set()`.
- **Direct access**: With a public setter and getter the value is also reachable as a reference and a pointer (`int& r = prop`, `prop->member`, `&prop`).
- **Private getter**: With a private getter the reference and the pointer to the value are private to the owner as well, also when the setter is public; assignment and `set()` follow the setter access alone.
- **Assignment from another property**: It follows the setter access: with a private setter only the owner can do it.
- **Reading with a private setter**: `int x = obj.value` on a non-const `obj` selects the conversion to a mutable reference, which is private to the owner then, and does not compile. Read through a const view: `std::as_const(obj).value`.

`accessor_property`
- **Getter and setter**: Every read calls the getter and every write calls the setter. There is no reference or pointer to write through; `prop->member` reads a member of the value the getter returned.
- **Computed values**: The getter returns by value, so it may compute its result.
- **Not copied or moved**: The accessors usually capture the object the property belongs to, and a copy would keep reading and writing the original. A type with an `accessor_property` member therefore needs its own copy constructor. `a.value = b.value` writes the value of `b.value` through the setter of `a.value`.
- **Exceptions**: An exception thrown by a getter or setter reaches the caller of the property.

Example: [`examples/property.cpp`](examples/property.cpp)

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

Example: [`examples/heterogeneous_container.cpp`](examples/heterogeneous_container.cpp)

#### Parameter Pack
This header file, `janecekvit/storage/parameter_pack.h` and provides a utility for managing variadic arguments using the parameter pack pattern. 

It implements the lazy evaluation idiom to enable processing input arguments as late as possible.
It could be used in virtual interface functions or in functions that require a variable number of arguments.

- **Lazy Evaluation**: Enables processing input arguments as late as possible.
- **Variadic Argument Handling**: Supports forwarding and storing variadic arguments.
- **Type-Safe Retrieval**: Allows retrieving packed parameters by type.
- **Exception Handling**: Throws `std::invalid_argument` when the number of arguments received in `get` methods is incorrect.
- **Arrays and pointers**: As in `heterogeneous_container`, a string literal is packed as `const char*`, and an array with writable elements does not compile.

Example: [`examples/parameter_pack.cpp`](examples/parameter_pack.cpp)

#### Resource Wrapper
This header file, `janecekvit/storage/resource_wrapper.h` provides a way to manage resources by the RAII pattern, ensuring that resources are properly released when the wrapper goes out of scope. 

- **RAII Pattern Implementation**: The template wraps resources and ensures they are properly released using a custom deleter when the wrapper goes out of scope.
- **Custom Deleters**: Allows specifying custom deleter functions to manage resources that require special cleanup procedures.
- **Exception Handling in Destructors**: Optionally allows handling exceptions in destructors via a custom exception callback, while being cautious of the risks involved.
- **Null resource**: As with `std::unique_ptr`, the deleter never runs for a resource that compares equal to `nullptr`: neither for one passed in, such as the result of a failed `fopen`, nor for the one `reset()` leaves behind.

Example: [`examples/resource_wrapper.cpp`](examples/resource_wrapper.cpp)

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
- **Aliases**: `concurrent::vector<T>`, `concurrent::map<K, V>`, `concurrent::unordered_map<K, V>` and the like name the owner of a standard container.
- **Runtime tracking**: With the `_runtime` types `lock_tracking_runtime::enable_tracking()` and `disable_tracking()` switch the tracking for the whole process, and `set_logging_callback` gets every tracked lock. A lock taken while the tracking is off stays untracked. `get_exclusive_lock_details()` and `get_concurrent_lock_details()` tell who holds the lock now. [`examples/lock_owner.cpp`](examples/lock_owner.cpp) shows it.

Example: [`examples/concurrent.cpp`](examples/concurrent.cpp)

The callback runs on the locking thread, under the lock it reports, so it must not lock the same owner. Locks that the callback takes on other tracked owners are not reported, so it may write into a `concurrent::` container or a `tracing::trace`. `set_logging_callback` and `clear_logging_callback` wait for a running callback to return; a lock acquired meanwhile does not wait for them and is not reported.

#### Mirrored Resource Owner
The header `janecekvit/synchronization/mirrored.h` provides `mirrored::resource_owner<T>`, an owner for read-mostly data that keeps two mirrored instances of `T` (the left-right algorithm of Ramalhete and Correia). Readers never wait for a writer's work; a writer applies every change to both instances, so a write neither copies `T` nor allocates.

- **`read(callable)`** calls the callable with the instance readers currently see and returns its result by value (a reference result is copied before the read ends). A read only counts itself in on a cache line of its own thread, so reads scale with the number of threads. A long read delays every writer until it returns, and `update()` from inside the callable deadlocks. So does a read that waits for something only the waiting writer can provide.
- **`update(callable)`**: writers are serialized by a mutex. The callable is applied to the instance readers do not see, readers are switched over to it, the writer waits until running reads have left the other instance, and the callable is applied there too. A writer that waits longer than a short spin sleeps, and the last reader it waits for wakes it on its way out; no other read pays more than one load of an atomic for that. It runs twice, so it must be deterministic: no random numbers, clocks, generated ids or moving out of captured state. A throw from the first run publishes nothing; a throw from the second keeps the change published; either way both instances end equal.
- `T` must be copy-constructible and copy-assignable, and the owner holds two instances of it for its whole lifetime. Aliases name the owner of a standard container: `mirrored::vector<int>`, `mirrored::unordered_map<std::string, int>`, `mirrored::array<int, 4>` and the like.
- Without `NDEBUG`, `update()` called from inside `read()` or `update()` of the same owner on the same thread throws `std::logic_error` instead of deadlocking; with `NDEBUG` the check costs nothing and the call deadlocks. Build every translation unit that shares an owner with the same `NDEBUG` setting.
- **When to use it.** It fits read-mostly data next to reads that must scale or keep a low latency, also a large `T` written often, such as a map with thousands of nodes: a write costs two applications of the change, never a copy of the whole `T`. A reader that needs a consistent snapshot beyond one call can keep a `std::shared_ptr<const X>` inside `T` and copy it out. A change that cannot run twice, writes running back to back, or a `T` that must not exist twice in memory stay with `std::mutex` or `concurrent::resource_owner`.

Example: [`examples/mirrored.cpp`](examples/mirrored.cpp)

#### Lock-owner Mechanisms
This header file, `janecekvit/synchronization/lock_owner.h` provides a set of synchronizing primitives for managing thread synchronization.
It provides detailed information about the locks usage including the thread ID, Timestamp and `std::source_location`.

It provides the following key components:
- **`lock_owner`**: Provides a mechanism to manage the ownership of locks, including exclusive and concurrent locks.
- **`exclusive_lock_owner`**: A class that provides exclusive ownership of a lock, allowing only one thread to hold the lock at a time.
- **`concurrent_lock_owner`**: A class that provides concurrent ownership of a lock, allowing multiple threads to hold the lock simultaneously.
- **Debugging Support**: The build-dependent aliases track lock details (thread, time, `std::source_location`) unless `NDEBUG` or `SYNCHRONIZATION_NO_TRACKING` is defined, and switch to runtime-configurable tracking when `SYNCHRONIZATION_RUNTIME_TRACKING` is defined. These macros change the alias type, so every translation unit and library linked together must be built with the same setting; use the explicit `_debug` / `_release` / `_runtime` types to avoid the dependency. With MSVC the linker enforces it: objects built with different settings fail to link with `LNK2038` for `janecekvit_lock_tracking`.
- **Mutex type**: `lock_owner<>` owns a `std::shared_mutex`. `lock_owner<std::mutex>`, `std::timed_mutex` and `std::shared_timed_mutex` work as well; an owner of a mutex that is not shared has `exclusive()` only. `concurrent::resource_owner` always uses `std::shared_mutex`.
- **Runtime tracking**: With the `_runtime` types `lock_tracking_runtime::enable_tracking()` and `disable_tracking()` switch the tracking for the whole process, and `set_logging_callback` gets every tracked lock. A lock taken while the tracking is off stays untracked. `get_exclusive_lock_details()` and `get_concurrent_lock_details()` tell who holds the lock now.

Example: [`examples/lock_owner.cpp`](examples/lock_owner.cpp)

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

Example: [`examples/signal.cpp`](examples/signal.cpp)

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

Example: [`examples/wait_for_multiple_signals.cpp`](examples/wait_for_multiple_signals.cpp)

### Multi-threaded Extensions

#### Async
This header file, `janecekvit/thread/async.h` provides coroutine tasks in the style of `async` and `await`. A function that returns `async::task<T>` reads from top to bottom: `co_await` suspends it without blocking a thread and `co_return` hands the result to whoever awaits it.

- **`task<T>`**: Lazy and move-only. Calling the function only creates the task; it starts to run when it is awaited with `co_await` or passed to `sync_wait`, `start`, `spawn` or `when_all`. An exception that leaves the task is rethrown where the task is awaited.
- **`sync_wait(task)`**: Runs the task and blocks the calling thread until it finishes. It is the way out of coroutines into ordinary code, such as `main` or a test.
- **`start(task)`**: Starts the task on the calling thread, which runs it up to its first suspension, and returns a `std::future` of the result. The destructor of that future does not wait, so a task whose future is discarded keeps running on its own.
- **`spawn(task)`**: Starts the task the same way and returns a `spawned_task<T>` to `co_await` later, the way a C# `Task` runs from the call and is awaited afterwards. It suits a task that waits for something without holding a thread, such as an awaitable of a network library: many of them wait side by side without a thread for each. A function that computes or blocks belongs in `run`. Awaiting a `spawned_task` does not block a thread: the coroutine is suspended and continues on the thread where the task finishes, or at once when the task has already finished. A `spawned_task` is move-only and awaited once; when it is discarded, the task keeps running on its own.
- **`when_all(tasks...)`** and **`when_all(std::vector<task<T>>)`**: Start every task and finish when all of them have finished. A `spawned_task` is accepted next to a `task`, as it is by `start` and `sync_wait`. The results come back in the order of the arguments, as a `std::tuple` (`std::monostate` for a `task<>`) or as a `std::vector`; a vector of `task<>` gives a `task<>`. The first exception in that order is rethrown once the remaining tasks have finished.
- **`run(function)`**: Starts to call the function on another thread at once, like `Task.Run`, and returns the same `spawned_task<T>` as `spawn`: `co_await async::run(f)` waits for the result right away, `auto running = async::run(f);` lets the caller work in the meantime. An exception of the function is rethrown at the `co_await`, and so is the `std::system_error` of a thread that could not be started; when the result is discarded, the function still runs and its exception is lost. The captures of the function are destroyed before its result arrives. The thread is started through `std::async`: every call starts a thread of its own, which costs more than a pool that reuses its threads; MSVC gives `std::async` a thread of the Windows thread pool instead.
- **`run(pool, function)`**: The same on a thread of a `sync_thread_pool`.
- **`co_await pool.schedule()`**: Moves the coroutine itself to a thread of the pool. A task runs on the thread that started it until it awaits something that changes the thread, and then continues on the thread that finished the awaited operation.
- **Cancellation**: A task takes a `std::stop_token` parameter, the way a C# method takes a `CancellationToken`, and the caller keeps the `std::stop_source`. `throw_if_stop_requested(token)` throws `async::operation_canceled`, which reaches the awaiting code like any other exception. `run(function, token)` and `run(pool, function, token)` do not call the function when the stop was requested before its thread got to it; the `co_await` then throws `operation_canceled`. `pool.clear()` cancels in the same way what still waits in the queue, a function of `run(pool, function)` as well as a coroutine after `co_await pool.schedule()`; the coroutine then continues on the thread that called `clear()`.

| C# | `janecekvit::thread::async` |
| --- | --- |
| `async Task<int> F()` | `async::task<int> f()` with `co_return` |
| `await x` | `co_await x` |
| `Task.Run(fn)` | `async::run(fn)`, or `async::run(pool, fn)` with a pool |
| `task.GetAwaiter().GetResult()` | `async::sync_wait(std::move(task))` |
| `Task.WhenAll(a, b)` | `co_await async::when_all(a(), b())` |
| `var t = Task.Run(fn); ... await t;` | `auto t = async::run(fn); ... co_await std::move(t);` |
| `var t = F(); ... await t;` | `auto t = async::spawn(f()); ... co_await std::move(t);` |
| a `Task` that is already running, in code that is not a coroutine | `async::start(std::move(task))` |
| `CancellationTokenSource`, `CancellationToken` | `std::stop_source`, `std::stop_token` |
| `token.ThrowIfCancellationRequested()` | `async::throw_if_stop_requested(token)` |
| `OperationCanceledException` | `async::operation_canceled` |
| `Task.Run(fn, token)` | `async::run(fn, token)` or `async::run(pool, fn, token)` |
| `ConfigureAwait(false)` | always |

Rules that the compiler does not check:

- **No lock across `co_await`**: The coroutine may continue on another thread, and a mutex has to be unlocked by the thread that locked it. Release a holder of `concurrent::resource_owner` (`exclusive()`, `concurrent()`) and every `std::lock_guard` before the next `co_await`.
- **References and captures**: A task keeps a reference parameter as a reference. That is safe when the task is awaited in the expression that creates it (`co_await load(name)`) and dangles when the task outlives the argument, typically with `start`. The same holds for what a function passed to `run` captures by reference, because the function runs beside the caller, and for the captures of a lambda that is a coroutine: they live in the lambda object, not in the task. Such a lambda does not belong in `run`, which hands back the task it returned without running it.
- **`sync_wait` on a pool thread**: It blocks that worker. When every worker waits for tasks queued on the same pool, none of them can run.
- **`start` and `spawn` add no thread**: They run the task on the calling thread up to its first suspension, and the task reaches another thread only where it awaits `pool.schedule()` or a `run` that has not finished yet. A task that never suspends has run to its end when `start` or `spawn` returns, so nothing ran beside the caller. To run a function beside the caller, pass it to `run`.
- **`co_await async::run(function)` may stay on its thread**: When the function has already finished, the coroutine continues at once on the thread it runs on; otherwise it continues on the thread of the function. Await `pool.schedule()` where the coroutine itself has to move.
- **No object owns the threads of `run`**: Without a pool they belong to the program, which waits for every one of them when it ends, so a function that never returns keeps the program from ending. Where the threads have to be finished by a certain point, use a `sync_thread_pool`: its destructor waits for them.
- **A task is awaited once**: As an rvalue, `co_await std::move(pending)`.
- **GCC below `-O2`**: GCC 14 does not turn the hand-over between a task and its awaiter into a tail call there, so a loop that awaits a long run of tasks which finish without suspending grows the stack with every iteration. MSVC and Clang keep the stack flat without optimization too.

Example: [`examples/async.cpp`](examples/async.cpp)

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

Example: [`examples/sync_thread_pool.cpp`](examples/sync_thread_pool.cpp)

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

Example: [`examples/trace.cpp`](examples/trace.cpp)

## License

This project is licensed under the MIT License - see the [LICENSE](LICENSE) file for details.

## Author

- **Vít Janeček** - [Your Profile](https://github.com/janecekvit)

## Acknowledgments

- Inspired by modern C++ best practices and concurrency patterns
- Utilizes C++20 features for enhanced type safety and expressiveness