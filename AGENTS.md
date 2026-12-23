# janecekvit framework - agent rules

Rules for coding agents and contributors working in this repository. They describe the current state; history belongs to `git log`.

## What the library is

- Header-only C++ library, namespace `janecekvit`, version in `project()` of `CMakeLists.txt`. One CMake target, `framework` (alias `framework::framework`), `INTERFACE`, requires `cxx_std_20` and links `Threads::Threads`.
- Headers live in `include/janecekvit/<area>/<name>.h`, one area per sub-namespace: `compatibility`, `constraints`, `exception`, `extensions`, `memory`, `storage`, `synchronization`, `thread`, `tracing`, `utility` (`janecekvit::<area>`). `include/janecekvit/framework.h` is the umbrella header and includes every public header.
- Includes are quoted and rooted at `include/`: `#include "janecekvit/utility/finally.h"`.
- Supported: C++20 and C++23 on MSVC (VS 2026), GCC 14, Clang 18 and Apple Clang. C++20 gets fallbacks where the standard library lacks a feature, detected by feature-test macros (`compatibility/compiler_support.h`: `JANECEKVIT_HAS_JTHREAD`, `JANECEKVIT_HAS_STD_FORMAT`; `thread/sync_thread_pool.h`: its own `move_only_function` without `__cpp_lib_move_only_function`).
- Consumers are external projects that are not visible here. A header must compile on its own, warning-free under `/W4 /WX` and `-Wall -Wextra -Wpedantic -Werror -Wshadow`.

## C++ rules

Follow the [C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines). The rules below are the ones that change how code here is written.

### Design and resources

- RAII for every resource. Rule of Zero by default; once any copy, move or destructor is declared (defined, `= default` or `= delete`), declare all five (C.21). On an existing public type, adding the missing ones changes behavior (moves start to move), so it is listed like an API change. No owning raw pointer, no naked `new` / `delete` outside low-level internals.
- Single-argument constructors are `explicit`. Values are always initialized; a scalar member gets an in-class default.
- A function that takes a format and its arguments ends with the parameter pack and takes no tuple. Its call site comes with the format, in a type the text converts to implicitly and that checks a string literal against the arguments at compile time (`exception::located_format`, `tracing::details::trace_format`); that converting constructor is the one that is not `explicit`.
- `noexcept` only where nothing inside can throw: a move, `swap`, a destructor. A function that allocates, locks a mutex or runs a user callback is not `noexcept`.
- `[[nodiscard]]` on factories and on functions whose result must not be dropped; `[[deprecated("use X")]]` before a public API changes meaning or goes away.
- New templates are constrained with concepts (`template <std::invocable _F>`), not SFINAE. An existing `enable_if` template parameter on a public function is part of its signature: convert it only on constructors, otherwise list it as an API change. `if constexpr` over template metaprogramming. `constexpr` whatever can be.
- A constraint tests the expression that the body uses, with its constness and value category: a callable that a `const` member calls is checked as `std::is_invocable_v<const _F&>`, an element that the body converts is checked by that conversion. A constraint that accepts more than the body compiles makes `std::is_constructible` and overload resolution lie.
- No C-style casts, `(void) expr` included: discard a result with `std::ignore = expr;` or `static_cast<void>(expr)`. `reinterpret_cast` only with a stated reason.
- `final` only where the repo already uses it.
- Unused parameters are unnamed, never commented out, also in `= delete` declarations and lambdas (`void f(int, const foo&)`).
- User-defined move assignment guards self-move with `this != std::addressof(other)`; `&other` breaks on types that overload `operator&`.
- Before writing a helper, search `include/` for one. Duplicated internals are merged into one; variants that behave differently get different names.
- A header includes what it uses. Removing an include it no longer needs can break consumers that rely on it, so that is an API change.
- A header never has `using namespace` at file or namespace scope; function scope is fine.
- Every macro a header defines, even one it `#undef`s again, is `JANECEKVIT_SCREAMING_CASE`. Library code tests `JANECEKVIT_HAS_*`; the unprefixed `HAS_*` aliases exist only for consumers.
- A name that a platform header defines as a function-like macro is never followed by `(`: `_T` (`<tchar.h>`), `min` and `max` (`<windows.h>` without `NOMINMAX`). A template parameter `_T` builds its value through an alias (`using value_type = _T;`), and the functions are called as `(std::max)(a, b)` and `(std::numeric_limits<int>::max)()`.

### Standard library traps

- `std::string_view` / `std::span` bound to a temporary dangles; never return one into a local or a by-value result.
- `return local;`, never `return std::move(local);` (blocks NRVO). `std::move` of a `const` object copies.
- `auto x = m[k];` copies, `auto& x = m[k];` aliases. Bind proxy ranges (`std::vector<bool>`, `views::transform`) with `auto&&`.
- Iterators: `vector` / `string` insertion may invalidate all of them; node containers keep them. Use `std::erase_if`.
- `emplace` / `emplace_back` / `try_emplace` over `insert` / `push_back`.
- `std::chrono` types for every duration, `steady_clock` for intervals.

### Concurrency

- Assume every type is used from several threads. Every piece of shared mutable data has a mutex or is an atomic; declare the mutex next to the data it guards.
- Locks only through RAII (`std::lock_guard`, `std::scoped_lock`, `std::unique_lock`); `std::scoped_lock` for several mutexes. Never plain `lock()` / `unlock()`.
- Do not call unknown code (callbacks, virtuals, user functors) under a lock unless running it under the lock is the documented contract (`concurrent` accessors).
- Never hand out a reference into guarded data that outlives the lock; return values.
- An accessor of a lock holder that returns a reference, pointer or iterator into the guarded data is marked `JANECEKVIT_LIFETIMEBOUND` (`compatibility/compiler_support.h`), so Clang reports a result that outlives a temporary holder.
- `std::condition_variable::wait` always with a predicate. A `std::future` from `std::async` blocks in its destructor.
- `std::atomic` for a single flag or counter, or for values written under a mutex and read lock-free one at a time; any other shared invariant takes a mutex. Prefer `a = x` / `if (a)` over `store` / `load` unless the memory order is a deliberate choice.
- No `detach()`. A thread owner joins (or stops a `std::jthread`) before the members the thread uses are destroyed; keep the thread as the last member.

### Formatting and source

- `.clang-format` at the root: Allman braces (lambdas too), tabs of width 4, no column limit, `{ 1, 2 }` with inner spaces, `Type* p`, no namespace indentation, access specifiers at column 0. Format only the lines you change.
- ASCII only in source and comments.

## Naming

STL style, not the C++ Core Guidelines naming examples.

- Types, functions, variables, namespaces and files: `snake_case`.
- Private and protected data members: `_member`. Private methods: `_private_method()`. Public data members: plain `snake_case`.
- Protected and public members are API: new ones follow these rules, existing ones keep their names (`lock_information::Location`, `lock_holder_base::_resourceType`).
- Template parameters: `_Template` (`_T`, `_F`, `_Args`), and only template parameters. Type aliases (`using x = ...`), member or local, are `snake_case` like any type (`result_type`, `element_type`).
- No `C` / `I` / `S` type prefixes, no `m_`, no PascalCase, no Hungarian prefixes (`p`, `b`, `n`, `sz`).
- Locals carry descriptive names; a one-letter name only for a loop index.

## Comments

No explanatory comments in code or tests. A comment earns its place only with a fact the code cannot show: an invariant outside the type system, a known quirk, a non-obvious choice. At most two lines.

- Public API gets XML doc comments (`///`), not Doxygen. Every public type has a one- or two-line `<summary>` and nothing more: no `<example>`, `<typeparam>` or `<exception>`. A function gets `<summary>`, `<param>`, `<returns>` only where the name and signature do not say it. A member function gets one only for a contract that is more than its name (a throw, a precedence trap, what a binding copies); a fact that fits the `<summary>` of its class goes there instead. Namespaces and aliases: a one-line `<summary>` or none.
- `<summary>` tags sit on their own lines, also for a one-line text. A doc comment sits directly above its declaration, never above an `#if`. No HTML entities (`&lt;`); write `<` as is.
- Nothing on private helpers, trivial code, constructors, overrides, `#include` lines or test bodies.
- Overloads that differ only by the access they are enabled for keep a marker on their access specifier (`public: // public setter`, `private: // private setter`), as in `utility/property.h`.
- No history ("used to", "previously"), no issue or PR numbers, no dates, no `// ===` banners.
- `assert(condition && "contract")`, not `assert(condition); // explanation`.

## Tests

GoogleTest only; GMock is disabled and the configure fails if it gets built.

- One file per component: `tests/test_<component>.cpp`, fixture `class test_<component> : public ::testing::Test`, tests as `TEST_F`. Register the file in `TEST_SOURCES` in `CMakeLists.txt`.
- File layout: includes, then `using namespace` lines, then `namespace framework_tests` with one anonymous namespace that holds the whole file: helpers, then the fixture, then the tests.
- Assertions: `ASSERT_*` (the family this repo uses), one family per test. Comparisons with `ASSERT_EQ` / `ASSERT_NE`, never `ASSERT_TRUE(a == b)`; `ASSERT_TRUE` / `ASSERT_FALSE` only for predicates.
- Test names: `snake_case`, saying what is proven, not narrating; no `_` at either end and no `__`. GoogleTest joins the fixture and the test name into a class name (`test_trace` and `syslog_level` give the same one as `test_trace_syslog` and `level`). The anonymous namespace keeps such a pair in two files apart, and in one file the compiler rejects it.
- Every test names the defect it catches: if the code under test were wrong, an assertion fails. Every bug fix gets a regression test that fails on the old code - run it against the old code to prove it.
- One behavior per test. Cases that differ only by input and expectation become one `TEST_P` table.
- Not worth a test: the standard library, a trivial mapping, pure forwarding, a duplicate of a test through the public API.
- No empty `SetUp()` / `TearDown()` overrides. State a test installs process-wide (a logging callback, a tracking switch) is restored by an RAII guard or the fixture's `TearDown`, so a failed assertion cannot leak it into later tests. Declare the locals a callback captures before any object whose destructor can call it.
- Deterministic: wait on a primitive with a 10 s timeout (`std::latch`, `std::promise` / `std::future::wait_for`, condition variable) and assert that it did not time out; never sleep to order threads. No `DISABLED_` or commented-out tests, no machine-dependent `GTEST_SKIP`, no `assert` (the Release run checks nothing).
- A helper that can fail returns `::testing::AssertionResult`; a helper that asserts itself is called through `ASSERT_NO_FATAL_FAILURE`.
- A diagnostic the compiler or the linker must give is tested from the component's own test file: code that has to fail to compile sits there under `#if defined(JANECEKVIT_TEST_<CASE>)`, a target excluded from `all` builds the file with that macro, and an `add_test` named `test_<component>.<case>` builds the target and matches the message with `PASS_REGULAR_EXPRESSION`. Each runs only with the toolchain that gives the diagnostic. Every one carries `RESOURCE_LOCK build_tree`: two builds of one tree at a time fail, and `ctest --parallel` would start them together.

## Examples

- A feature whose use takes more than a few lines has an example: `examples/<name>.cpp` with one function, `examples::run_<name>()`, declared in `examples/examples.h` and listed in `examples/main.cpp` and in `EXAMPLE_NAMES` of `CMakeLists.txt`. The README links it.
- A feature with variants (a tracking policy, a synchronization primitive, an access tag) gets one case for each: a function in the anonymous namespace named by what it does, called from `run_<name>()`, whose output line starts with the type it uses.
- All examples build into one program, `framework_examples`, with the warnings of the tests. Without an argument it runs every example, with a name that one; CTest runs each as `example.<name>`.
- An example uses the public headers only, runs to the end without input, files or network, and prints what it shows. Its output is its explanation, so it carries no comments.
- Deterministic like a test: threads are ordered by a primitive, never by a sleep, and the output does not depend on timing.
- The README shows C++ only for a feature that fits in a few lines. Anything longer goes into an example, which is compiled; the README describes the behavior and links it.
- Targets show in IDE folders: the tests that must fail to build in `Diagnostics`, googletest in `ThirdParty`, the custom targets in `Tools`. A new target of such a kind is created while `CMAKE_FOLDER` names its folder.
- `examples/trace.cpp` compiles to a notice without `JANECEKVIT_HAS_STD_FORMAT`, because `trace.h` needs `std::format`.

## Public API

- Consumers are external, so zero references in this repo does not make an API unused. Do not delete or rename public API for that reason.
- Justified API changes (bug fix, safety, performance) are fine; list each one in the summary and the PR.
- Internal duplicates and helpers added in a change may be merged freely.

## Build and test

CMake 4.2+ is required for the `Visual Studio 18 2026` generator (toolset v145) used by the presets and CI. The one bundled with VS 2026 works: `C:/Program Files/Microsoft Visual Studio/18/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe`.

```bash
cmake --preset cpp23-debug -B out/build/cpp23-debug
cmake --build out/build/cpp23-debug --config Debug
out/build/cpp23-debug/bin/framework_tests.exe --gtest_brief=1
```

- Run all three presets before declaring done: `cpp23-debug`, `cpp23-release` (`--config Release`), `cpp20-debug`. C++20 exercises the fallbacks.
- Threaded suites race only under repetition; run them 100 times:

  ```bash
  out/build/cpp23-debug/bin/framework_tests.exe --gtest_brief=1 --gtest_repeat=100 --gtest_filter="test_signal.*:test_wait_for_multiple_signals.*:test_lock_owner.*:test_sync_thread_pool.*:test_concurrent.*:test_trace.*:test_mirrored.*:test_async.*"
  ```

- CI builds with GCC 14, Clang 18 and Apple Clang under `-Werror`. Check a test file locally with clang (LLVM in `C:/Program Files/LLVM/bin`, gtest from the configured build):

  ```bash
  clang++ -std=c++20 -fsyntax-only -Wall -Wextra -Wpedantic -Werror -Iinclude -isystem out/build/cpp23-debug/_deps/googletest-src/googletest/include tests/test_finally.cpp
  ```

  Repeat with `-std=c++23`.
- CI runs the tests with GCC 14 (C++23 Debug) under AddressSanitizer with UndefinedBehaviorSanitizer (`-DENABLE_SANITIZERS=ON`) and under ThreadSanitizer (`-DENABLE_THREAD_SANITIZER=ON`); both options are for Linux and macOS. A report fails the test. Under WSL build and run the ThreadSanitizer variant through `setarch -R`, or it stops with `unexpected memory mapping`.
- ThreadSanitizer does not see the reference count that libstdc++ keeps for an exception. It reports a race when one thread reads an exception (`what()`) and another thread, which still holds its `std::exception_ptr` (the task behind a `std::future`), releases it afterwards; that depends on timing, and `taskset -c 0` makes it likely. A test or an example reads an exception that came from another thread only after that thread has let go of it, as `examples/sync_thread_pool.cpp` does once its pool is gone.
- CI measures the coverage of `include/janecekvit` with GCC 14 (`-DENABLE_COVERAGE=ON`, then `gcovr`) and sends it to Codecov, where it never fails a check (`codecov.yml`). A template that no test instantiates generates no code, so the report does not count it as uncovered.
- Mutation testing runs on Linux with Clang and the [Mull](https://github.com/mull-project/mull) package for the same LLVM version. `-DENABLE_MUTATION_TESTING=ON` builds the tests with the Mull plugin, and `mull.yml` limits the mutants to `include/janecekvit`. Each mutant is one run of the whole test program, about 15 minutes in all on 20 workers:

  ```bash
  cmake -S . -B out/build/mutation -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_STANDARD=23 -DCMAKE_CXX_COMPILER=clang++-18 -DENABLE_MUTATION_TESTING=ON
  cmake --build out/build/mutation --target framework_tests
  mull-runner --allow-surviving --timeout 60000 --reporters IDE out/build/mutation/bin/framework_tests
  ```

  A surviving mutant is a missing assertion, a missing scenario or a change no test can observe. The build has no coverage instrumentation on purpose: with it Mull skips mutants on lines it takes for not executed, and it takes inline functions of a header for that although the tests run them.
- Format only changed lines. `git-clang-format` is a Python script; on Windows its `python3` shebang hits the Microsoft Store alias, so call it through Python:

  ```bash
  python "C:/Program Files/LLVM/bin/git-clang-format" --diff HEAD -- include tests examples
  ```

  Without Python: `clang-format -style=file -i --lines=<first>:<last> <file>` on each changed range.
- Performance-sensitive changes: compare against `master` with an allocation-counting benchmark outside the repo (MSVC `/O2`, alternating runs, median).

## Consumer view

- Everything except the `framework` target and the install rules sits under `if(PROJECT_IS_TOP_LEVEL)`. A consumer using `add_subdirectory` or FetchContent gets no tests, no examples, no global flags and no install rules; `FRAMEWORK_INSTALL` defaults to `PROJECT_IS_TOP_LEVEL`.
- A new public header goes into `FRAMEWORK_HEADERS` and into `include/janecekvit/framework.h`. `framework_tests` compiles every header of `FRAMEWORK_HEADERS` in its own translation unit (`header_check/` in the build tree), so a header that misses an include fails the build. One more unit there, `platform_macros.cpp`, compiles `framework.h` after the macros `_T`, `_TEXT`, `__T` and, on Windows, `min` and `max`.
- Without `JANECEKVIT_HAS_STD_FORMAT` the umbrella header leaves `tracing/trace.h` out, and a direct include of it stops with an `#error`.
- `tests/package` is a minimal consumer. CI builds it against the installed package (`find_package(framework 2.0)`) and as a subproject (`-DFRAMEWORK_SOURCE_DIR=<checkout>`), and runs its program through `ctest` both times.

## Workflow

- GitHub only: `github.com/janecekvit/framework`, GitHub Actions is the only CI. Track the work as a GitHub issue; the pull request closes it. The retired Azure DevOps repository (remote `ado` in older clones) gets no pushes and no PRs.
- Actions in `.github/workflows` and googletest in `CMakeLists.txt` are pinned to a commit hash with the version in a trailing comment (`uses: actions/checkout@<hash> # v7.0.1`); change the hash and the comment together. Dependabot proposes newer actions once a month, in one pull request; googletest is raised by hand. The workflow token is read-only (`permissions: contents: read`); a job that uploads results adds only the permission it needs.
- Commit messages in English, imperative mood. Commits are signed. No `Co-Authored-By` trailer and no AI attribution in commits, PRs or issues.
- Leave changes uncommitted for review unless asked to commit.
- Git stores LF; the working copy is CRLF (`core.autocrlf=true`, `.clang-format` `LineEnding: CRLF`). Never mix line endings in one file.
