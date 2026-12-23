# C++ Utility Library

[![Build and Test](https://github.com/janecekvit/framework/actions/workflows/cmake-multi-platform.yml/badge.svg?branch=master)](https://github.com/janecekvit/framework/actions/workflows/cmake-multi-platform.yml)
[![Security](https://github.com/janecekvit/framework/actions/workflows/security.yml/badge.svg?branch=master)](https://github.com/janecekvit/framework/actions/workflows/security.yml)
[![codecov](https://codecov.io/gh/janecekvit/framework/graph/badge.svg)](https://codecov.io/gh/janecekvit/framework)
[![OpenSSF Scorecard](https://api.scorecard.dev/projects/github.com/janecekvit/framework/badge)](https://scorecard.dev/viewer/?uri=github.com/janecekvit/framework)
[![Latest release](https://img.shields.io/github/v/release/janecekvit/framework?sort=semver)](https://github.com/janecekvit/framework/releases/latest)
[![C++20 | C++23](https://img.shields.io/badge/C%2B%2B-20%20%7C%2023-blue.svg)](#requirements)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

Header-only C++ library of small building blocks: exceptions with formatted text and their place of throw, thread-safe containers, coroutine tasks and a thread pool, signals, tracing, properties, extension methods and resource wrappers.

## Table of Contents

- [Requirements](#requirements)
- [Installation](#installation)
- [Header layout](#header-layout)
- [Examples](#examples)
- [Features](#features)
  - [Exception Handling](#exception-handling)
  - [Extension Methods](#extension-methods)
  - [Memory](#memory): [Cloneable](#cloneable), [Not Null Pointer](#not-null-pointer), [Recast](#recast)
  - [Utility](#utility): [Helpers](#helpers), [Finally](#finally), [Lazy](#lazy), [Property](#property)
  - [Storages](#storages): [Type Map](#type-map), [Parameter Pack](#parameter-pack), [Resource Wrapper](#resource-wrapper)
  - [Synchronization primitives](#synchronization-primitives): [Concurrent Data Structures](#concurrent-data-structures), [Mirrored Resource Owner](#mirrored-resource-owner), [Lock-owner Mechanisms](#lock-owner-mechanisms), [Signalization](#signalization), [Wait for Multiple Signals](#wait-for-multiple-signals)
  - [Multi-threaded Extensions](#multi-threaded-extensions): [Async](#async), [Sync Thread Pool](#sync-thread-pool)
  - [Tracing and Logging](#tracing-and-logging)
- [Migrating from 2.4](#migrating-from-24)
- [Migrating from 2.3](#migrating-from-23)
- [Migrating from 2.2](#migrating-from-22)
- [Migrating from 2.0](#migrating-from-20)
- [Migrating from 1.x](#migrating-from-1x)
- [Contributing](#contributing)
- [License](#license)

## Requirements

C++20 or C++23. CI builds and tests the library with MSVC (Visual Studio 2026), GCC 14, Clang 18 and Apple Clang. An older language version is reported by an `#error`. RTTI has to be on (no `-fno-rtti`, no `/GR-`), because lock tracking, `type_map`, `resource_wrapper`, `recast` and tracing use `typeid` or `dynamic_cast`.

Two parts depend on the standard library, and a macro from `janecekvit/compatibility/compiler_support.h` tells whether they are there:

- `JANECEKVIT_HAS_STD_FORMAT`: `std::format`, missing when the deployment target is macOS before 13.3. Without it `framework.h` leaves tracing out, a direct include of `tracing/trace.h` stops with an error, and an exception takes only text that is already formatted.
- `JANECEKVIT_HAS_JTHREAD`: `std::jthread` and `std::stop_token`. Without it there is no `sync_thread_pool` and no function that takes a pool or a `std::stop_token`.

On Windows the headers compile after `<windows.h>` and `<tchar.h>`, with or without `NOMINMAX`.

## Installation

Link the CMake target `framework::framework`; it carries the include path, the C++20 requirement and the thread library. Include one component, for example `#include "janecekvit/synchronization/concurrent.h"`, or everything with `#include "janecekvit/framework.h"`.

### FetchContent

```cmake
include(FetchContent)
FetchContent_Declare(
    framework
    GIT_REPOSITORY https://github.com/janecekvit/framework.git
    GIT_TAG        v2.5.0 # pin a release tag or a commit
)
FetchContent_MakeAvailable(framework)

target_link_libraries(my_app PRIVATE framework::framework)
```

As a subproject, the framework builds no tests and no examples, adds no global compiler flags and generates no install rules (set `FRAMEWORK_INSTALL=ON` if you need them).

### Installed package

```bash
cmake -S framework -B framework-build -DBUILD_TESTING=OFF
cmake --install framework-build --prefix <prefix>
```

```cmake
find_package(framework 2.5 REQUIRED)
target_link_libraries(my_app PRIVATE framework::framework)
```

The headers install to `<prefix>/include/janecekvit/`. The package accepts a request for the same major version only.

## Header layout

A header `janecekvit/<area>/<name>.h` declares the namespace `janecekvit::<area>`.

| Folder | Headers |
| --- | --- |
| `janecekvit/compatibility/` | `compiler_support.h` (macros only) |
| `janecekvit/constraints/` | `constraints.h` |
| `janecekvit/exception/` | `exception.h`, `wide_exception.h` |
| `janecekvit/extensions/` | `extension_method.h` |
| `janecekvit/memory/` | `cloneable.h`, `not_null_ptr.h`, `recast.h` |
| `janecekvit/storage/` | `parameter_pack.h`, `resource_wrapper.h`, `type_map.h` |
| `janecekvit/synchronization/` | `concurrent.h`, `lock_owner.h`, `mirrored.h`, `signal.h`, `wait_for_multiple_signals.h` |
| `janecekvit/thread/` | `async.h`, `sync_thread_pool.h` |
| `janecekvit/tracing/` | `trace.h` |
| `janecekvit/utility/` | `container.h`, `conversions.h`, `finally.h`, `hash.h`, `lazy.h`, `property.h`, `tuple.h` |

Names that would meet a standard one have a namespace of their own: `synchronization::concurrent`, `synchronization::mirrored`, `thread::async`, `utility::tuple` and `utility::conversions`.

## Examples

Every feature whose use takes more than a few lines has an example in [`examples/`](examples), linked from its section below. All of them build into one program, `framework_examples`, when the framework is the top-level project (`FRAMEWORK_BUILD_EXAMPLES`, on by default). Without an argument it runs every example, with a name only that one. The presets are for Windows with Visual Studio 2026; elsewhere configure without one.

```bash
cmake --preset cpp23-debug -B out/build/cpp23-debug
cmake --build out/build/cpp23-debug --config Debug --target framework_examples
out/build/cpp23-debug/bin/framework_examples async
```

## Features

### Exception Handling

`janecekvit/exception/exception.h` extends `std::exception` with a formatted text, the `std::source_location` of the throw and the thread.

```cpp
throw exception::exception("Cannot open {}, error {}", path, code);
```

- **Format**: The text is a `std::format` string only when arguments follow it; without arguments it is kept as written, braces included. A string literal is checked against its arguments at compile time, as `std::format` checks it. Other text (a `std::string`, a `const char*`) is checked when the exception is built, and a format that fails then does not throw: `what()` reports the failure and keeps the format.
- **Place of the throw**: The source location comes with the text, in `exception::located_format`, to which a text converts at the place of the call; the thread is the one that builds the exception. A derived exception keeps the place of its caller when it inherits the constructors (`using exception::exception;`) or takes a `located_format` and passes it on: `located_format<char, std::type_identity_t<_Args>...>` keeps the check of a literal, `located_format<char>` leaves every format to the check at run time. One that takes the text as `const char*` reports its own constructor. `exception(location, thread, format, arguments...)` sets both by hand and checks its format at run time.
- **Tuples**: A `std::tuple` after the format is one argument. It is formatted as a tuple where the standard library can do it (C++23) and does not compile elsewhere; to fill several placeholders, pass the elements.
- **Copies**: An exception and its copies share one text, so a copy cannot throw, as `std::exception` asks; a move is such a copy.
- **Wide text**: `wide_exception` (`wide_exception.h`, included by `exception.h`) takes a wide format. It derives from `exception`, so one `catch` handles both: `what()` gives the text as UTF-8, whatever the locale, and `wide_error()` gives the same place and thread followed by the text as it was thrown.

Example: [`examples/exception.cpp`](examples/exception.cpp)

### Extension Methods

`janecekvit/extensions/extension_method.h` brings C#-style extension methods to any type, including standard and third-party types: `subject | extension` calls `extension(subject)`.

- **`extension_method`** wraps a callable that takes the subject. **`extension_method_with_arguments`** wraps one that takes further arguments as well; `extension(arguments...)` binds them and returns an `extension_method`.
- **Composition**: `first | second` is a new extension that applies `first`, then `second`. When `first` gives a temporary and `second` a reference, the composition returns a copy, because the reference could point into the temporary. A pointer or a borrowed range given by `first`, such as a `std::span`, keeps the reference.
- **Predicates**: `!extension`, `first && second` and `first || second` are new extensions, so a combined predicate has a name and can be passed to algorithms without a lambda. `&&` and `||` short-circuit when the predicate is applied.
- **Function objects**: Every extension can be called as `extension(subject)`, so it works as a predicate or a projection in `std::ranges`.
- **Compile-time checks**: A subject that the extension does not accept gives "no match for operator|" instead of an error inside the lambda. Application is `constexpr` and propagates `noexcept`; a stateless extension is an empty object.

Rules to keep in mind:

- **Precedence**: `|` binds tighter than `&&` and `||`. Write `alice | (is_adult && has_email_domain("@example.com"))`; without the parentheses it does not compile.
- **Lifetime of bound arguments**: A bound `std::string` is owned by the extension, a bound `std::string_view` or `std::span` keeps pointing at its source. Bind an owning type when you store the extension.
- **Generic extensions**: Constrain the lambda parameter with a concept or a concrete type; with an unconstrained `auto` a mismatch is a hard error. Take ranges by forwarding reference (`_Range&&`), because views such as `std::views::filter` cannot be iterated as `const`.

Example: [`examples/extension_method.cpp`](examples/extension_method.cpp)

### Memory

#### Cloneable

`janecekvit/memory/cloneable.h` copies an object through its base class into a `std::unique_ptr`.

- **`memory::cloneable<T>`** is the base of a hierarchy. It declares `std::unique_ptr<T> clone() const` and a virtual destructor.
- **`memory::cloneable<T, Base>`** is a class of the hierarchy. It derives from `Base`, inherits its constructors and implements `clone()` with the copy constructor of `T`. A class derived further derives through `cloneable` again; one that does not gets the clone of its base.

Example: [`examples/cloneable.cpp`](examples/cloneable.cpp)

#### Not Null Pointer

`janecekvit/memory/not_null_ptr.h` wraps a raw pointer, a `std::shared_ptr` or a `std::unique_ptr` that is never `nullptr`; building one from null throws `exception::exception`. `make_not_null_ptr` creates the object in place.

- **Ownership of a raw pointer**: State it: `not_null_ptr<T*>(ptr, memory::owning)`, `not_null_ptr<T*>(ptr, memory::non_owning)`, or a custom deleter. Copies of an owning pointer share the ownership, and the last one calls the deleter. `make_required` takes the same arguments.
- **Deprecated**: `not_null_ptr<T*>(ptr)` and `make_required<T*>(ptr)` take ownership silently and delete `ptr`, which is undefined behavior for an object that is on the stack or owned elsewhere.
- **Conversion**: A `not_null_ptr` converts to one of another pointer type where the pointers convert, such as derived to base: raw to raw, sharing the ownership, and smart to smart.
- **Moving**: A moved-from raw or `std::shared_ptr` based pointer keeps its value. `not_null_ptr<std::unique_ptr<T>>` cannot be copied or moved, because the source would be null.
- **`get()`** returns a const reference, so the stored pointer cannot be replaced, reset or moved out through it.

Example: [`examples/not_null_ptr.cpp`](examples/not_null_ptr.cpp)

#### Recast

`janecekvit/memory/recast.h` casts a `std::unique_ptr` to a base or derived type. An empty pointer gives an empty pointer. When the object is not of the target type, it throws `std::bad_cast` and the source keeps its object. A cast that `dynamic_cast` cannot make, such as one down from a type without virtual functions or one that drops `const`, does not compile.

```cpp
std::unique_ptr<base> item = std::make_unique<derived>();
std::unique_ptr<derived> typed = memory::recast<base, derived>(std::move(item));
```

### Utility

#### Helpers

- **`janecekvit/utility/container.h`**: `utility::execute_on_container` finds a key and calls a callback with its value: the mapped value of a container that has a `mapped_type`, the whole element of any other. It returns the result by value, a copy of what a returned reference refers to, and a value-initialized one for a missing key. `utility::try_execute_on_container` tells a missing key apart: it returns a `std::optional`, or `bool` for a callback that returns nothing.
- **`janecekvit/utility/tuple.h`**: `utility::tuple::generate`, `utility::tuple::print` and `operator <<` for `std::tuple`.
- **`janecekvit/utility/hash.h`**: `utility::hash_combine` combines the hashes of several values.
- **`janecekvit/utility/conversions.h`**: `utility::conversions::to_string` and `to_wstring` convert between wide text and UTF-8, whatever the locale, and join containers; text that is not valid becomes U+FFFD. `to_locale_string` and `to_locale_wstring` use the current C locale and return an empty string for text it cannot convert.

```cpp
int count = utility::execute_on_container(stock, key, [](int& value) { return ++value; });
std::size_t hash = utility::hash_combine(route.from, route.to);
std::wstring wide = utility::conversions::to_wstring(utf8_text);
```

#### Finally

`janecekvit/utility/finally.h` calls a function when the scope ends. The optional second callback gets a `std::exception` that the first one throws; an exception that the second one throws is swallowed. A callback passed as a temporary is stored; one passed as a variable is held by reference and has to outlive the action.

```cpp
const auto cleanup = utility::make_finally(
	[&] { connection.close(); },
	[](const std::exception& error) { std::cerr << error.what(); });
```

#### Lazy

`janecekvit/utility/lazy.h` stores a callable with its arguments and calls it later, without an allocation. Rvalue arguments are stored by value. Lvalue arguments are stored by reference, so the call sees their current value and they must outlive the `lazy_action`.

```cpp
int tax_percent = 21;
auto total = utility::make_lazy(price_with_tax, 200, tax_percent);
tax_percent = 10;
int result = total(); // computed here, with a tax of 10
```

#### Property

`janecekvit/utility/property.h` gives a member the get and set access of a C# property:

- **`property<T>`** holds the value itself and is as large as `T`.
- **`accessor_property<T>`** holds a getter and a setter; the value lives elsewhere or is computed.

The second and the third template parameter of both choose who may write and who may read, `public_access` (the default) or the owner type:

| Declaration | Read | Write |
| --- | --- | --- |
| `property<int>` | anyone | anyone |
| `property<int, owner>` | anyone | `owner` |
| `property<int, utility::public_access, owner>` | `owner` | anyone |
| `property<int, owner, owner>` | `owner` | `owner` |

`property` is read by conversion (`int x = obj.value`) and written by assignment or `set()`. A conversion that is explicit for `T` stays explicit: a `property<std::vector<int>>` does not take `= 5`.

- **Reference and pointer**: With public access on both sides the value can be reached directly (`int& r = prop`, `prop->member`, `&prop`). With a private getter these belong to the owner, even when the setter is public.
- **Reading with a private setter**: On a non-const object `int x = obj.value` selects the mutable reference, which is private then, and does not compile. Read through `std::as_const(obj).value`.

`accessor_property` calls the getter for every read and the setter for every write; an exception from either reaches the caller.

- **No reference to write through**: `prop->member` reads a member of the value that the getter returned.
- **Not copied or moved**: The accessors usually capture the object that the property belongs to, so a type with an `accessor_property` member needs its own copy constructor. `a.value = b.value` writes the value through the setter of `a`.

Example: [`examples/property.cpp`](examples/property.cpp)

### Storages

#### Type Map

`janecekvit/storage/type_map.h` is a bag of values that the code storing them and the code reading them find by their type alone; the code between them does not need to know the types. It fits when nobody knows all the types in one place and a missing value is normal. When they are known, as in a configuration, use a `struct`.

```cpp
storage::type_map contributions;
contributions.emplace(menu_item{ "Orders" });
contributions.emplace<order_created>([](order& placed) { placed.total += 10; });

for (const auto& item : contributions.get<menu_item>())
	menu.add(item.title);
contributions.call_all<order_created>(placed);

storage::type_map context;
context.set<timeout>(timeout{ 5 });
if (const auto* limit = context.find<timeout>())
	connection.wait(limit->seconds);
```

- **Many values of a type**, such as the contributions of versions and modules of an application: `emplace` adds, `get<T>()` gives a `std::span<T>` of all and `call_all<T>()` calls all, in order of insertion. Between types there is no order.
- **One value of a type**, such as the context of a request: `set<T>(value)` replaces, `find<T>()` returns a pointer or `nullptr`. `first<T>()` returns the oldest value, not the last one added.
- **The key is the exact type**, so give every meaning its own: `struct timeout { int seconds; };`, not an `int`. A bare lambda is found only by its own type, and an alias of `std::function` is shared by everything with that signature. Name an event with `struct order_created : std::function<void(order&)> { using function::function; };`; `emplace<order_created>(...)` constructs one value from all its arguments. Without a constructor that takes them all, only the first argument becomes the named type and the others are stored on their own.
- **Missing types**: An operation over all values finds nothing when no `T` is stored, for a mistaken type as well; `contains<T>()` tells. `first<T>()`, `get<T>(position)`, `call_first<T>()` and `call<T>(position)` need a value and throw `bad_access`.
- **Removal**: `erase_if<T>(predicate)` removes single values and returns their number, `clear<T>()` removes all of a type. A contribution can carry a version or a module id to select by.
- **Changes** invalidate references, pointers and spans of the type that changes. A `set` or an `erase_if` that throws leaves the values as they were. A callback must not add to the container or remove from it.
- **Threads**: The container is not synchronized; share it as `synchronization::concurrent::resource_owner<storage::type_map>`. Callbacks called through a holder run under its lock and must not ask the owner for another one.
- **Values** have to be copyable. Those of one type lie next to each other in a `std::vector`. A `bool` does not compile, because a `std::vector<bool>` has no references to give: wrap it, as in `struct dark_mode { bool enabled; };`.
- **Construction**: A `std::tuple` or a `std::initializer_list` is stored as its elements; `emplace<std::tuple<int, int>>(1, 2)` keeps a tuple whole. Several values convert implicitly (`type_map values = { 1, 2.5 };`), a single one does not: write `type_map(5)`.
- **Arrays and pointers**: A string literal is stored as `const char*`, a pointer as it is; what they point to is not copied. A writable array, such as a local `char buffer[16]`, does not compile: pass a `std::string`, or the pointer explicitly.

Example: [`examples/type_map.cpp`](examples/type_map.cpp)

#### Parameter Pack

`janecekvit/storage/parameter_pack.h` packs any number of arguments into one object, for example for a virtual function whose overrides take different arguments, and gives them back by type, as copies. `get_pack<Types...>()` takes no reference types and throws `std::invalid_argument` when the number or a type of the arguments does not match. Arrays and pointers behave as in `type_map`.

Example: [`examples/parameter_pack.cpp`](examples/parameter_pack.cpp)

#### Resource Wrapper

`janecekvit/storage/resource_wrapper.h` releases a resource with a custom deleter when the last copy of the wrapper goes out of scope. An optional callback gets the exception of a deleter that throws. As with `std::unique_ptr`, the deleter never runs for a resource equal to `nullptr`, such as the result of a failed `fopen`. `reset()` leaves a value-initialized resource in the wrapper and releases the old one at once, unless a copy of the wrapper still holds it. A move or an assignment of a wrapper takes the deleter and the callback along with the resource, also those without an assignment of their own, such as a lambda that captures; their move then has to be `noexcept`. A wrapper that cannot be created, because an allocation or the copy of the deleter or the callback fails, releases the resource it was given. A wrapper that was moved from holds no resource: it converts to `false`, and until another wrapper is assigned to it only its conversion to `bool`, assignment and destruction may be used. A constant wrapper iterates over constant elements. The callback may be left out even when its type is a `std::function`, and an exception that it throws is swallowed.

Example: [`examples/resource_wrapper.cpp`](examples/resource_wrapper.cpp)

### Synchronization primitives

#### Concurrent Data Structures

`janecekvit/synchronization/concurrent.h` guards a resource so that it can be reached only under its lock. `concurrent::resource_owner<T>` owns it; `exclusive()` returns a holder for writing and `concurrent()` one for reading by several threads at once. `concurrent::vector<T>`, `concurrent::map<K, V>` and the like name the owner of a standard container.

- **Reading** gives const references and const iterators only; on maps use `at()` or `find()` instead of `operator[]`.
- **Holder lifetime**: A reference, pointer or iterator from a holder is valid only while the holder lives. `const auto& values = owner.concurrent().get();` outlives the lock; Clang reports it as `-Wdangling`, other compilers stay silent. Keep the holder in a variable, or copy the value.
- **Construction**: An owner takes a resource to move in, or `std::in_place` and the arguments to build it from: `concurrent::vector<int> numbers(std::in_place, 3, 7);`. The second also holds a resource that cannot be moved. Both constructors are explicit: a resource does not turn into an owner by itself.
- **Shallow copy**: A copy of an owner shares the resource and its mutex, like a copy of a `std::shared_ptr`, and `set()` is seen by every copy. A move is such a copy as well: the source keeps the resource. Assigning one owner to another is not synchronized: do not assign to an owner while one of its holders lives. A holder may outlive the copy of the owner that it came from, as long as another copy lives.
- **Who holds the lock**: See lock tracking in [Lock-owner Mechanisms](#lock-owner-mechanisms).

Example: [`examples/concurrent.cpp`](examples/concurrent.cpp)

#### Mirrored Resource Owner

`janecekvit/synchronization/mirrored.h` is for data that is read much more often than written. `mirrored::resource_owner<T>` keeps two instances of `T` (the left-right algorithm of Ramalhete and Correia): readers never wait for a writer, and a write neither copies `T` nor allocates. `mirrored::vector<int>`, `mirrored::unordered_map<std::string, int>` and the like name the owner of a standard container.

- **`read(callable)`** calls the callable with the instance that readers see and returns its result by value. Return a copy of the data: a `std::string_view`, a `std::span`, an iterator or a pointer into the instance is invalid once `read` has returned, because a writer changes the instance in place. Reads scale with the number of threads. A long read delays every writer.
- **`update(callable)`** applies the change to one instance, switches the readers over to it, waits for the running reads to leave the other one and applies the change there too. The callable runs twice, so it must be deterministic: no random numbers, clocks, generated ids or moving out of captured state. A throw from the first run publishes nothing, a throw from the second keeps the change; both instances end equal either way.
- **Deadlock**: `update()` from inside `read()` or `update()` of the same owner deadlocks, and so does a read that waits for something only the waiting writer can provide. Without `NDEBUG` the nested `update()` throws `std::logic_error` instead. Build everything that is linked together and includes `mirrored.h` with the same `NDEBUG` setting, also when no owner is shared: the linker keeps one of the two variants. MSVC refuses to link a mix (`LNK2038` for `janecekvit_mirrored_checks`).
- **When not to use it**: for a change that cannot run twice, for writes that run back to back, or for a `T` that must not exist twice in memory. Use `concurrent::resource_owner` or a `std::mutex` there.

`T` must be copy-constructible and copy-assignable. A reader that needs a snapshot beyond one call can keep a `std::shared_ptr<const X>` inside `T` and copy it out.

Example: [`examples/mirrored.cpp`](examples/mirrored.cpp)

#### Lock-owner Mechanisms

`janecekvit/synchronization/lock_owner.h` owns a mutex and can tell who holds it. `lock_owner<>` owns a `std::shared_mutex` and gives exclusive and concurrent locks; `lock_owner<std::mutex>` and other mutexes that are not shared give exclusive ones only.

**Lock tracking** records the thread, the time and the `std::source_location` of a lock. `lock_owner` and `concurrent::resource_owner` share it, and the suffix of the type chooses it:

| Suffix | Tracks |
| --- | --- |
| `_debug` | always |
| `_release` | never |
| `_runtime` | between `lock_tracking_runtime::enable_tracking()` and `disable_tracking()`, for the whole process; a lock taken while it is off stays untracked |

- **Reading it**: `get_exclusive_lock_details()` and `get_concurrent_lock_details()` tell who holds the lock now; a holder that waits on a condition variable does not hold it and is not listed until its wait returns. Copies of an owner share the mutex and tell the same, and a moved owner is such a copy. The `_release` types do not have them.
- **Without a suffix**: The name means `_runtime` with `SYNCHRONIZATION_RUNTIME_TRACKING`, otherwise `_release` with `NDEBUG` or `SYNCHRONIZATION_NO_TRACKING`, otherwise `_debug`. Build everything that is linked together with the same setting, or use the names with a suffix; MSVC refuses to link a mix (`LNK2038` for `janecekvit_lock_tracking`).
- **Logging**: `set_logging_callback` gets every tracked lock. The callback runs on the locking thread under the lock it reports, so it must not lock the same owner. Locks that it takes on other owners are not reported, but a tracked owner that it writes into reports to it every lock taken elsewhere, also the one of the code that reads the log, and the callback then waits for the lock it runs under. Write into an owner that is not tracked, `concurrent::resource_owner_release`, or into a `tracing::trace`. `set_logging_callback` and `clear_logging_callback` replace the callback at once and return when no call of a replaced one is running any more. Called from the callback itself, they take effect once it returns and wait for no other thread. The callback is released when the program ends. In a DLL on Windows, call `clear_logging_callback` before the process exits: Windows stops the threads first, and the release would wait forever for a call that one of them had not finished. A lock taken later, in the destructor of a static object, is not reported.

Example: [`examples/lock_owner.cpp`](examples/lock_owner.cpp)

#### Signalization

`janecekvit/synchronization/signal.h` lets threads wait for a signal, with a timeout or a predicate if needed. It works over `std::condition_variable_any`, `std::condition_variable` or `std::binary_semaphore`.

- **Auto reset**: `signalize()` releases one waiter, `signalize_all()` (condition variables only) all current ones. Several calls release as many waiters as there are; when nobody waits, one signal stays set for the next waiter. A thread waits from its call of `wait` until that call returns.
- **Predicate**: A wait with a predicate also ends once the predicate is true, and takes no signal then: a waiter that a signal woke and that leaves through its predicate passes the signal of `signalize()` on to another waiter, or leaves it set when nobody else waits. The predicate runs under the lock of the caller only, never under a lock of the signal, so it may take the locks that the thread calling `signalize()` holds.
- **Manual reset** (condition variables only): The signal stays set and releases every waiter until `reset()`, like a Windows manual-reset event. Waiters blocked at the time of `signalize()` are released even when `reset()` follows at once.
- **Lifetime**: A waiter may destroy the signal as soon as its wait has returned with the signal.

Example: [`examples/signal.cpp`](examples/signal.cpp)

#### Wait for Multiple Signals

`janecekvit/synchronization/wait_for_multiple_signals.h` waits for any of several signals, like `WaitForMultipleObjects` on Windows. Each value of an enum is an auto-reset signal of its own. It works over the same primitives as `signal`.

- **One state per wait**: A wait returns one signaled state and resets it; the others stay signaled for the next waits. Signalizing a state that is already signaled changes nothing.
- **Order**: The state with the lowest value comes first. Put the one that must win, such as a stop request, first in the enum.
- **Predicate**: A wait that its predicate ends while no state is signaled returns the state signalized last, and the value 0 of the enum when none ever was. Where that has to be told apart, give the enum a value 0 that is never signalized.
- **Timeout**: `wait_for` and `wait_until` return an empty `std::optional` when the time runs out.
- **Lifetime**: A waiter may destroy the object as soon as its wait has returned with a state.

Example: [`examples/wait_for_multiple_signals.cpp`](examples/wait_for_multiple_signals.cpp)

### Multi-threaded Extensions

#### Async

`janecekvit/thread/async.h` brings `async` and `await` from C#. A function that returns `async::task<T>` is a coroutine: `co_await` waits for a result without blocking the thread and `co_return` gives the result back.

```cpp
async::task<std::string> build_page(network& source, sync_thread_pool& pool)
{
	auto news = async::spawn(download(source, "/news"));      // waits for the network
	auto chart = async::run(pool, draw_chart, 800, 600);      // computes on a thread of the pool
	const std::string menu = draw_menu();                     // meanwhile, here

	co_return menu + co_await std::move(news) + co_await std::move(chart);
}
```

What to call depends on what the work does:

| Work | Write | Where it runs | C# |
| --- | --- | --- | --- |
| a task whose result is needed now | `co_await f()` | here | `await F()` |
| a task that **waits**, for a network or a timer | `async::spawn(f())` | here, up to its first wait | `var t = F();` |
| a result that a **callback** gives | `co_await done.get_task()` of an `async::completion_source<int> done` | continues where `done.set_value(1)` is called | `TaskCompletionSource<int>` |
| a function that **computes or blocks** | `async::run(compute, 1)` | on another thread | `Task.Run(() => Compute(1))` |
| a **coroutine** that has to start on another thread | `async::run([&]() -> async::task<int> { ... })` | on another thread, up to its first wait | `Task.Run(async () => ...)` |
| **many** such functions, or a limit on threads | `async::run(pool, compute, 1)` | on a thread of the pool | `Task.Run(() => Compute(1))` |
| several tasks together | `co_await async::when_all(f(), g())` | as each of them | `await Task.WhenAll(F(), G())` |
| a task, from code that is not a coroutine | `async::sync_wait(f())` | here, and blocks the thread | `F().GetAwaiter().GetResult()` |
| the same, with the result later in a `std::future` | `async::start(f())` | here, up to its first wait | `var t = F();` |

`spawn` and `run` start the work at once and return a `spawned_task<T>` to await later: `co_await std::move(news)`. Choosing the wrong one costs time: `spawn` of a task that only computes returns after it has computed everything, and `run` of a function that only waits keeps a thread for each wait. To wait without a thread, a task needs something to await, typically from a network library; `co_await` accepts every type with `await_ready`, `await_suspend` and `await_resume`. Where the library reports through a callback, `async::completion_source<T>` turns the callback into a task:

```cpp
async::task<std::string> download(network& source, std::string address)
{
	async::completion_source<std::string> response;
	auto content = response.get_task();
	source.get(std::move(address), [response = std::move(response)](std::string received) mutable
		{
			response.set_value(std::move(received));
		});

	co_return co_await std::move(content);
}
```

How it behaves:

- **A `task` is lazy**: Calling the function runs nothing; the task starts when it is awaited or passed to `spawn`, `start` or `sync_wait`. `when_all` gives a lazy task as well; to start it now, write `async::spawn(async::when_all(...))`. `task` and `spawned_task` are move-only and awaited once.
- **`run` takes the function and its arguments**, or a lambda. In `run(compute(1))` the calling thread would compute first and pass only the result. The arguments are copied before `run` returns; `std::ref(value)` passes a reference. A task that the function returns, as a lambda that is a coroutine does, runs as part of the call, and `run` gives its result.
- **Exceptions** are rethrown at the `co_await`, including the `std::system_error` of a thread that `run` could not start.
- **A discarded `spawned_task` or `std::future`** leaves the work running and loses its exception.
- **`completion_source<T>`** gives its task with `get_task()` and finishes it with `set_value(...)` or `set_exception(error)`. The source and its copies give the task once; a second `get_task()` throws `std::future_error`. Copies finish the same task, so a `std::function` can hold one. The first result wins, whichever copy and thread it comes from; a later call returns `false`, changes nothing and leaves its arguments as they were. The value is built inside `set_value`, and a call from another thread waits for it; the constructor of the value must not call the same source. When the last copy is destroyed without a result, the `co_await` throws `operation_canceled`. Move the source into the callback for that: a copy kept by the awaiting coroutine would never be destroyed. A source that was moved from has no task: its `get_task()`, `set_value(...)` and `set_exception(error)` throw `std::future_error`.
- **No reference as a result**: `task<T&>` and `completion_source<T&>` do not compile. Return a pointer or a `std::reference_wrapper<T>`.
- **No over-aligned result**: The compilers allocate the frame of a coroutine without regard to an alignment above `__STDCPP_DEFAULT_NEW_ALIGNMENT__`. Keep such a value and other over-aligned locals behind a `std::unique_ptr`.
- **`when_all`** takes `task` and `spawned_task`, as arguments or in a `std::vector`, and gives the results in that order, `std::monostate` for a `task<>` among the arguments. The first exception in that order is rethrown once everything has finished.
- **The thread after `co_await`** is the one that finished the awaited work, or the same one when the work had finished before. To move a coroutine for certain, write `co_await pool.schedule()`.
- **`run` without a pool** calls `std::async` every time. That starts a new thread, which costs more than a pool; MSVC takes a thread of the Windows thread pool instead. The program waits for these threads when it ends; where they have to finish sooner, use a pool, whose destructor waits for them. In a DLL on Windows that wait never ends while a function still runs, because Windows stops the threads before it destroys the objects of the DLL; there, use a pool or wait for the work before the process exits.

**Cancellation** works as in C#, with `std::stop_source` for `CancellationTokenSource` and `std::stop_token` for `CancellationToken`. A task asks `token.stop_requested()` and ends by throwing `async::operation_canceled`. `run(function, token)` and `run(pool, function, token)` do not call the function when the stop was requested before its thread got to it; a function that takes the token itself gets it and is always called. `pool.clear()` drops the functions and coroutines that still wait in the queue. Where the function was not called, the `co_await` throws `operation_canceled`.

Rules that the compiler does not check:

- **No lock across `co_await`**: The coroutine may continue on another thread, and a mutex has to be unlocked by the thread that locked it. Release every `std::lock_guard` and every holder of a `concurrent::resource_owner` first.
- **References have to outlive the work**: A task keeps a reference parameter as a reference, and a function passed to `run` keeps what it captured by reference. That is safe when the work is awaited in the same expression, and dangles when the work outlives the object.
- **A lambda that is a coroutine** keeps its captures in the lambda, not in the task, so the lambda has to outlive the task. `run` keeps the lambda and the copies of its arguments until the task has finished; anywhere else, keep the lambda in a variable for that long.
- **No `sync_wait` on a pool thread**: It blocks that worker. When every worker waits for work queued on the same pool, none can do it.
- **No lock around `set_value`**: `set_value`, `set_exception` and the destructor of the last copy of a `completion_source` run the awaiting coroutine before they return, so a lock held around them stays held for all of that.
- **GCC below `-O2`**: A loop that awaits a long run of tasks which finish without waiting grows the stack with every iteration, because GCC 14 makes no tail call there. MSVC and Clang do not need optimization for it.

Example: [`examples/async.cpp`](examples/async.cpp) uses every row of the table.

#### Sync Thread Pool

`janecekvit/thread/sync_thread_pool.h` runs queued tasks on a fixed number of threads, `sync_thread_pool pool(4)`. A size of zero throws `std::invalid_argument`.

- **`add_task`** queues a task; an exception it throws is discarded. **`add_waitable_task`** returns a `std::future` with the result or the exception. Both throw when the task cannot be copied or queued, or when it is a `std::packaged_task` without a task in it (`std::future_error`), and queue nothing then.
- **`co_await pool.schedule()`** moves a coroutine to a thread of the pool, and `async::run(pool, function)` calls a function there; see [Async](#async).
- **Destruction** runs every queued task first, also one that a running task queues meanwhile. A task must not destroy its own pool, for example as the last holder of a `std::shared_ptr` to it. **`clear()`** drops those that no worker has taken yet: the future of a dropped task throws `std::future_error`, and a dropped coroutine continues on the thread that called `clear()`, where its `co_await` throws `operation_canceled`.

Example: [`examples/sync_thread_pool.cpp`](examples/sync_thread_pool.cpp)

### Tracing and Logging

`janecekvit/tracing/trace.h` provides level-filtered tracing without macros. `tracing::trace` filters and formats the lines and hands each to a function that a derived class implements; `tracing::queued_trace` is the one that keeps them in a thread-safe queue for a consumer. `trace<>` and `queued_trace<>` take wide text, `queued_trace<std::string>` narrow text; text of the other width does not compile.

- **Levels** follow syslog, the most important first: `emergency` (0), `alert` (25), `critical` (50), `error` (75), `warning` (100), `notice` (125), `info` (150) and `debug` (200). After `set_level` a trace writes the given level and the more important ones; a new trace writes down to `debug`, `disable()` writes nothing. A custom level takes a value between or beyond them, such as `static_cast<tracing::level>(225)`. `to_syslog_severity` maps a level to syslog's 0 to 7, a custom one as the next less important named level.
- **One line**: `trace.log(level, format, arguments...)` formats nothing when the level is off. The format string is checked at compile time.
- **Lazy arguments**: A callable without parameters and without a formatter (a lambda, a `utility::lazy_action`, a function) is called only when the line is written, left to right. C++ evaluates the other arguments before the call, so `log` rejects a temporary that is not trivially copyable, such as a string returned by a function: wrap it in a lambda, or store it in a variable first. An expensive call with a cheap result (`int count_slow()`) still passes and still runs.
- **Scopes**: `if (auto scope = trace.scope(level))` skips a whole block when the level is off. Each `scope.log` writes an event of its own and records the time since the scope started, so several lines of one scope time its steps. A scope can be copied, also into another thread, and must not outlive its trace. An `extensions::extension_method` adds a reusable step: `scope | describe_request(request)`.
- **Events** carry the level, thread, source location, time, `duration()` (empty outside a scope) and the text. A `std::exception` thrown by a lazy argument or a formatter becomes the text of the line; a wide trace reads its `what()` as UTF-8.
- **Consumers** of a `queued_trace`: `get_next_trace`, `get_next_trace_wait` and `get_next_trace_wait_for` take the events in order. `get_next_trace_wait(stop_token)` returns an empty `std::optional` once a stop is requested and the queue is empty. A class that overrides `get_next_trace_wait()` hides that overload, as C++ does with every overloaded name, unless it declares `using queued_trace::get_next_trace_wait;`.
- **A trace of your own** derives from `trace` and overrides `_process(event&&)`, which gets every event on the thread that wrote it, at once and without a queue. Several threads may be in it at the same time, so it guards what they share; an exception that it throws leaves `log`. Overriding `_accepts(level)` lets a host refuse a level that passes `set_level`, before the line is formatted.
- **Optional trace**: `tracing::log(pointer, level, format, arguments...)` writes through a pointer to a trace and does nothing for a null one, so a component logs in one line into a trace it may not have.
- **Queue limit**: The queue of a `queued_trace` grows without a limit unless `set_queue_limit(n)` is set; a full queue then drops its oldest event, and `dropped_events()` counts them.

Example: [`examples/trace.cpp`](examples/trace.cpp)

## Migrating from 2.4

Version 2.5 changes these signatures and behaviors:

| 2.4 | 2.5 |
| --- | --- |
| a value converts to a `utility::property<T>` also by an explicit constructor of `T` | only where it converts to `T`; otherwise write `property = T(value)` |
| `first \| second` of two extensions returns a reference that may point into the temporary result of `first` | it returns a copy; a type that cannot be copied does not compile. Let `first` return a pointer to keep the reference |
| `storage::resource_wrapper` compares every resource that it can with `nullptr` | not a range or a type built from characters, such as `std::string`: the comparison would take `nullptr` for text. Its deleter always runs |
| `operator bool`, `begin()`, `end()` and `size()` of `storage::resource_wrapper` are `noexcept` | only where the resource has them `noexcept`; a wrapper that was moved from converts to `false` |
| `lock()` of a holder whose tracking cannot allocate throws and keeps the lock | it throws and releases the lock |
| `set_logging_callback` and `clear_logging_callback` called from the callback deadlock | they take effect once the callback returns |
| a holder waits with a `std::stop_token` on any condition variable | on `std::condition_variable_any` only; the other one did not compile |
| files that include `mirrored.h` or `framework.h` link with a mix of `NDEBUG` settings | MSVC refuses to link them, also when none uses `mirrored` |
| `storage::parameter_pack::get_pack<const T&>()` returns a dangling reference | it does not compile; ask for a `T` |
| `to_locale_string` and `to_locale_wstring` stop at an embedded zero | they convert the whole text |
| Two calls of `signal::signalize()` close together release one of two waiters | they release both |
| a task calls the protected `sync_thread_pool::_work` with a stopped token while the pool is destroyed, and it returns | it waits for the running tasks, its caller included, and never returns |
| `sync_thread_pool::add_task` drops an empty `std::packaged_task<int()>` | it throws `std::future_error`, as for `void()` |
| `utility::property<T>` of a `T` without a default constructor, or of one that cannot be moved, seems to have the missing operation | the type traits tell the truth |
| `memory::not_null_ptr<std::unique_ptr<T>>` seems to convert to `std::unique_ptr<T>` | it does not |
| `thread::async::start` and `sync_wait` of a `task<const T>` give a `const T` | a `T` |
| the protected `_owner` of a lock holder | `_records`, the state that the copies of an owner share |
| the CMake option `ENABLE_CPPCHECK` | removed, it never ran |

Constraints of `async::run`, `type_map::call_all`, `conversions::to_string`, `finally`, `signal`, `wait_for_multiple_signals`, `sync_thread_pool`, `container.h`, `recast`, `concurrent` and `not_null_ptr` now test what the function does with its arguments. They refuse calls that did not compile before, and accept a callable that can be called only as an lvalue.

## Migrating from 2.3

Version 2.4 changes these signatures and behaviors:

| 2.3 | 2.4 |
| --- | --- |
| a waiter of an auto-reset `synchronization::signal` that leaves through its predicate keeps the signal set while another thread waits | it passes the signal on, and the other waiter is released |
| the predicate of a `signal` over a condition variable runs under a lock of the signal | under the lock of the caller only |
| a concurrent holder that waits on a condition variable stays in `get_concurrent_lock_details()` | it is not listed until its wait returns, like an exclusive one |
| the destruction of the last copy of a tracked `lock_owner` or `concurrent::resource_owner` reports a lock to the logging callback | it reports none |
| `utility::execute_on_container` over a `std::set` of pairs passes `.second` of the element | the whole element; only a container with a `mapped_type` passes the mapped value |
| a constant `storage::resource_wrapper` iterates over writable elements | over constant ones |
| `std::is_constructible_v<utility::property<int>, std::string>` is true and the constructor then does not compile | it is false |
| `storage::type_map()` and the constructor of `storage::resource_wrapper<...>::deleter_missing_exception` are `noexcept` | `type_map()` only where the default constructor of `std::unordered_map` is, the other not: both may allocate |
| `concurrent::resource_owner<T> owner = std::move(value);` and a `T` passed where an owner is expected | the constructor is `explicit`: `concurrent::resource_owner<T> owner(std::move(value));` |
| a `completion_source::set_value` made while another thread builds a value returns `false` at once, and the task has no result when that value fails to build | it waits, and sets its own value when the first one fails to build |

## Migrating from 2.2

Version 2.3 changes these signatures and behaviors:

| 2.2 | 2.3 |
| --- | --- |
| `tracing::trace::event::duration()` returns a duration, zero outside a scope | a `std::optional`, empty outside a scope: `duration().value_or(std::chrono::steady_clock::duration::zero())` gives the old value |
| `tracing/trace.h` without `std::format` is empty and warns | it stops with an `#error` and `framework.h` leaves it out: test `JANECEKVIT_HAS_STD_FORMAT` before a direct include |
| `tracing::trace` keeps a queue: `get_next_trace`, `size`, `flush`, `set_queue_limit` | `tracing::queued_trace`; `trace` is its base without a queue, and its `_process` is pure virtual |
| `trace::enabled` and `trace::scope` are `noexcept` | not `noexcept`: they call `_accepts` |
| assigning a `storage::resource_wrapper` to another keeps the exception callback of the target | takes the callback of the source, as a move does |
| an exception built from a string literal whose arguments do not fit it reports the failure in `what()` | it does not compile |
| a format in a `char` array that is no constant where the exception is built, with arguments: a local buffer, a literal that a constructor took as a deduced `_Fmt&&` | it does not compile: take `exception::located_format<char, std::type_identity_t<_Args>...>` in that constructor, or pass `std::string_view(format)` for the check at run time |
| `exception::located_format` has a member `thread_id` and takes the thread as its third argument | it carries the text and the location; the thread is the one that builds the exception |
| a second `get_task()` of an `async::completion_source`, or of a copy of it, gives a task that never finishes or that finishes without a result | it throws `std::future_error`, and `get_task()` is not `noexcept` |

## Migrating from 2.0

Version 2.1 changes these names and signatures:

| 2.0 | 2.1 |
| --- | --- |
| `exception(format, std::make_tuple(arguments...))` | `exception(format, arguments...)`; a tuple left in an old call is one argument |
| `exception` with wide text | `wide_exception` in `exception/wide_exception.h` |
| `throw_exception(format, arguments...)` | removed: `throw exception(format, arguments...)`, or `throw wide_exception(...)` for a wide format |
| `trace_event`, `trace::create`, `event::priority` | `trace::log` with a `tracing::level`; `event::line_level` |
| `utility::property` with a getter and a setter | `utility::accessor_property`; its getter returns by value |
| `utility::lazy_action<_Ret, _Args...>` spelled by hand, `action(5, 9)` | `utility::make_lazy`; the action is called without arguments |
| `thread::async::create` | removed: `thread::async::run`, or `std::async(std::launch::async, ...)` |
| `memory::not_null_ptr::get()` as a writable reference | a const reference |
| `utility/numeric.h`, `utility::factorial` | removed |
| `constraints::format_outout` | `constraints::format_output` |
| `synchronization/atomic_concurrent.h` | removed: `synchronization::mirrored::resource_owner` |
| `storage::parameter_pack_legacy` | removed: `storage::parameter_pack` |
| `conversions::to_string`, `to_wstring` in the encoding of the C locale | UTF-8; `to_locale_string`, `to_locale_wstring` keep the old behavior |

`storage::heterogeneous_container` is now `storage::type_map` in `storage/type_map.h`, and keeps the values of one type in a `std::vector` of that type. The old header and the old name are removed:

| 2.0 | 2.1 |
| --- | --- |
| `heterogeneous_container<>`, `heterogeneous_container<my_type>` | `type_map`; every type is stored without a wrapper |
| `for (auto& value : values.get<T>()) value.get()` | `for (auto& value : values.get<T>()) value`; `get<T>()` returns a `std::span<T>` |
| a `bool` as a value | does not compile: wrap it in a type of your own |
| `begin()`, `end()`, `item`, `iterator` | removed: ask for the types by `get<T>()` |
| `known_types`, `default_known_types`, `is_known_type` | removed |
| `bad_access` from `get<T>()`, `visit<T>()` and `call_all<T>()` for a type never stored | an empty result; `contains<T>()` tells |
| `synchronization/concurrent.h` included by `storage/heterogeneous_container.h` | include it where it is used |

## Migrating from 1.x

Version 2.0 puts every header under `janecekvit/`: `synchronization/signal.h` becomes `janecekvit/synchronization/signal.h`. There are no forwarding headers. Where only that prefix changes, the names stay as they were. These headers or names change further:

| 1.x | Header under `janecekvit/` | Name under `janecekvit::` |
| --- | --- | --- |
| `extensions/constraints.h`: `constraints::format_outout` | `constraints/constraints.h` | `constraints::format_output`; the other names are unchanged |
| `extensions/cloneable.h`: `extensions::cloneable` | `memory/cloneable.h` | `memory::cloneable` |
| `extensions/not_null_ptr.h`: `extensions::not_null_ptr`, `make_not_null_ptr`, `make_required` | `memory/not_null_ptr.h` | `memory::` + same name |
| `extensions/extensions.h`: `extensions::recast` | `memory/recast.h` | `memory::recast` |
| `extensions/extensions.h`: `extensions::execute_on_container` | `utility/container.h` | `utility::execute_on_container` |
| `extensions/extensions.h`: `extensions::tuple::generate`, `print`, `operator <<` | `utility/tuple.h` | `utility::tuple::` + same name |
| `extensions/extensions.h`: `extensions::hash::combine` | `utility/hash.h` | `utility::hash_combine` |
| `extensions/extensions.h`: `extensions::numeric::factorial` | - | removed |
| `extensions/finally.h`: `extensions::final_action`, `make_finally` | `utility/finally.h` | `utility::` + same name |
| `extensions/lazy.h`: `extensions::lazy_action`, `make_lazy` | `utility/lazy.h` | `utility::` + same name |
| `extensions/property.h`: `extensions::property`, `public_access`, `public_access_v` | `utility/property.h` | `utility::` + same name; a property with a getter and a setter is `utility::accessor_property` |
| `utility/conversions.h`: `conversions::to_string`, `to_wstring` | `utility/conversions.h` | `utility::conversions::` + same name |
| `exception/exception.h`: `exception(format, std::make_tuple(arguments...))` | `exception/exception.h` | `exception(format, arguments...)`; a tuple left in an old call is one argument |
| `exception/exception.h`: `exception` with wide text | `exception/wide_exception.h` | `wide_exception` |
| `exception/exception.h`: `throw_exception(format, arguments...)` | `exception/exception.h` | removed: `throw exception(format, arguments...)`, or `throw wide_exception(...)` for a wide format |
| `synchronization/atomic_concurrent.h`: `experimental::synchronization::atomic_concurrent` | `synchronization/mirrored.h` | removed: use `synchronization::mirrored::resource_owner` |
| `thread/async.h`: `thread::async::create` | `thread/async.h` | removed: use `thread::async::run`, or `std::async(std::launch::async, ...)` |
| `tracing/trace.h`: `trace_event`, `trace::create`, `event::priority` | `tracing/trace.h` | `trace::log` with a `tracing::level`; `event::line_level` |

The installed package moves from `<prefix>/include/framework/` to `<prefix>/include/`, and `find_package(framework 1.x)` does not accept 2.0.

## Contributing

Defects and ideas go into an [issue](https://github.com/janecekvit/framework/issues), changes into a pull request as [CONTRIBUTING.md](CONTRIBUTING.md) describes. Report a vulnerability privately, see [SECURITY.md](SECURITY.md).

## License

MIT, see [LICENSE](LICENSE). Author: [Vít Janeček](https://github.com/janecekvit).
