cmake_minimum_required(VERSION 3.25)
project(Framework VERSION 2.5.0 LANGUAGES CXX)

option(FRAMEWORK_INSTALL "Generate the framework install rules" ${PROJECT_IS_TOP_LEVEL})

find_package(Threads REQUIRED)

# Framework library

set(FRAMEWORK_HEADERS
    include/janecekvit/framework.h
    include/janecekvit/compatibility/compiler_support.h
    include/janecekvit/constraints/constraints.h
    include/janecekvit/exception/exception.h
    include/janecekvit/exception/wide_exception.h
    include/janecekvit/extensions/extension_method.h
    include/janecekvit/memory/cloneable.h
    include/janecekvit/memory/not_null_ptr.h
    include/janecekvit/memory/recast.h
    include/janecekvit/storage/parameter_pack.h
    include/janecekvit/storage/resource_wrapper.h
    include/janecekvit/storage/type_map.h
    include/janecekvit/synchronization/concurrent.h
    include/janecekvit/synchronization/lock_owner.h
    include/janecekvit/synchronization/mirrored.h
    include/janecekvit/synchronization/signal.h
    include/janecekvit/synchronization/wait_for_multiple_signals.h
    include/janecekvit/thread/async.h
    include/janecekvit/thread/sync_thread_pool.h
    include/janecekvit/tracing/trace.h
    include/janecekvit/utility/container.h
    include/janecekvit/utility/conversions.h
    include/janecekvit/utility/finally.h
    include/janecekvit/utility/hash.h
    include/janecekvit/utility/lazy.h
    include/janecekvit/utility/property.h
    include/janecekvit/utility/tuple.h
)

add_library(framework INTERFACE)
add_library(framework::framework ALIAS framework)

target_sources(framework INTERFACE
    FILE_SET HEADERS
    BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/include
    FILES ${FRAMEWORK_HEADERS}
)

target_compile_features(framework INTERFACE cxx_std_20)
target_link_libraries(framework INTERFACE Threads::Threads)

if(PROJECT_IS_TOP_LEVEL)
    if(NOT DEFINED CMAKE_CXX_STANDARD)
        set(CMAKE_CXX_STANDARD 23)
    endif()
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)

    message(STATUS "Using C++${CMAKE_CXX_STANDARD} standard")

    # Options
    option(BUILD_TESTING "Build tests" ON)
    option(FRAMEWORK_BUILD_EXAMPLES "Build the examples" ON)
    option(BUILD_SHARED_LIBS "Build shared libraries" OFF)
    option(ENABLE_COVERAGE "Enable code coverage" OFF)
    option(ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
    option(ENABLE_THREAD_SANITIZER "Enable ThreadSanitizer" OFF)
    option(ENABLE_MUTATION_TESTING "Build the tests with the Mull plugin (Clang)" OFF)
    option(ENABLE_CLANG_TIDY "Enable clang-tidy" ON)
    option(ENABLE_CLANG_FORMAT "Enable clang-format targets" ON)

    # Set output directories
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

    # For multi-config generators, set per-configuration output directories
    foreach(OUTPUTCONFIG ${CMAKE_CONFIGURATION_TYPES})
        string(TOUPPER ${OUTPUTCONFIG} OUTPUTCONFIG)
        set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${OUTPUTCONFIG} ${CMAKE_BINARY_DIR}/bin)
        set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_${OUTPUTCONFIG} ${CMAKE_BINARY_DIR}/lib)
        set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_${OUTPUTCONFIG} ${CMAKE_BINARY_DIR}/lib)
    endforeach()

    # Set default build type
    if(NOT CMAKE_BUILD_TYPE)
        set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Build type" FORCE)
    endif()

    # Debug information settings
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
            add_compile_options(-g -O0)
            message(STATUS "Debug build (Linux): enabled debug symbols and disabled optimizations")
        elseif(WIN32 AND MSVC)
            add_compile_options(/Zi /Od)
            add_link_options(/DEBUG)
            message(STATUS "Debug build (Windows): enabled debug symbols and disabled optimizations")
        endif()
    endif()

    # Platform-specific settings (basic compiler setup only)
    if(WIN32)
        add_compile_definitions(_WIN32_WINNT=0x0601)
        add_compile_options(/utf-8 /permissive- /Zc:__cplusplus /MP)
    elseif(UNIX)
        # Enable sanitizers globally if requested
        if(ENABLE_SANITIZERS AND ENABLE_THREAD_SANITIZER)
            message(FATAL_ERROR "ENABLE_SANITIZERS and ENABLE_THREAD_SANITIZER cannot be combined")
        endif()

        if(ENABLE_SANITIZERS)
            add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
            add_link_options(-fsanitize=address,undefined)
            message(STATUS "AddressSanitizer and UndefinedBehaviorSanitizer enabled")
        endif()

        if(ENABLE_THREAD_SANITIZER)
            add_compile_options(-fsanitize=thread -fno-omit-frame-pointer)
            add_link_options(-fsanitize=thread)
            message(STATUS "ThreadSanitizer enabled")
        endif()

        if(ENABLE_MUTATION_TESTING)
            if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
                message(FATAL_ERROR "ENABLE_MUTATION_TESTING needs Clang and the Mull plugin built for its LLVM version")
            endif()

            string(REGEX MATCH "^[0-9]+" MULL_LLVM_VERSION "${CMAKE_CXX_COMPILER_VERSION}")
            find_file(MULL_FRONTEND NAMES mull-ir-frontend-${MULL_LLVM_VERSION} PATHS /usr/lib /usr/local/lib REQUIRED)
            add_compile_options(-fpass-plugin=${MULL_FRONTEND} -g -O0 -grecord-command-line)
            message(STATUS "Mutation testing enabled with ${MULL_FRONTEND}")
        endif()

        # Enable coverage for GCC
        if(CMAKE_CXX_COMPILER_ID MATCHES "GNU" AND ENABLE_COVERAGE)
            add_compile_options(--coverage -fprofile-update=atomic)
            add_link_options(--coverage)
            message(STATUS "Coverage enabled for GCC")
        endif()
    endif()

    # Define strict warnings for our code
    function(add_strict_warnings TARGET_NAME)
        target_compile_options(${TARGET_NAME} PRIVATE
            # MSVC warnings
            $<$<CXX_COMPILER_ID:MSVC>:
                /W4 /WX                                   # High warning level + warnings as errors
                /we4189 /we4100 /we4101                   # Unused variables/parameters
                /we4701 /we4703                           # Uninitialized variables
                /we4456 /we4457 /we4458                   # Variable shadowing
            >

            # GCC warnings
            $<$<CXX_COMPILER_ID:GNU>:
                -Wall -Wextra -Wpedantic -Werror         # Base warnings + errors
                -Wunused-variable -Wunused-parameter     # Unused variables/parameters
                -Wunused-but-set-variable                # GCC specific: set but not used
                -Wuninitialized                          # Uninitialized variables
                -Wshadow                                 # Variable shadowing
                -Wno-missing-field-initializers          # Disable problematic warning
            >

            # Clang and Apple Clang warnings
            $<$<CXX_COMPILER_ID:Clang,AppleClang>:
                -Wall -Wextra -Wpedantic -Werror         # Base warnings + errors
                -Wunused-lambda-capture                  # Unused lambda captures
                -Wunused-const-variable                  # Unused const variables
                -Wuninitialized                          # Uninitialized variables
                -Wshadow                                 # Variable shadowing
                -Wno-gnu-zero-variadic-macro-arguments   # Disable GNU extension warning
            >
        )
    endfunction()

    # Group the targets into folders in IDEs
    set_property(GLOBAL PROPERTY USE_FOLDERS ON)

    # Create a custom target to show headers in IDEs
    add_custom_target(framework_headers SOURCES ${FRAMEWORK_HEADERS})

    # Organize headers in IDE project explorers (Visual Studio, Xcode, CLion, etc.)
    foreach(HEADER ${FRAMEWORK_HEADERS})
        get_filename_component(HEADER_DIR ${HEADER} DIRECTORY)
        string(REPLACE "/" "\\" GROUP_NAME ${HEADER_DIR})
        source_group("${GROUP_NAME}" FILES ${HEADER})
    endforeach()

    ## Source files for static analysis
    file(GLOB_RECURSE SOURCE_FILES
        ${CMAKE_SOURCE_DIR}/include/*.h
        ${CMAKE_SOURCE_DIR}/tests/*.cpp
        ${CMAKE_SOURCE_DIR}/tests/*.h
        ${CMAKE_SOURCE_DIR}/examples/*.cpp
        ${CMAKE_SOURCE_DIR}/examples/*.h
    )

    # Testing
    if(BUILD_TESTING)
        enable_testing()

        include(FetchContent)

        # Variables MUST be set BEFORE FetchContent_Declare
        cmake_policy(SET CMP0077 NEW)

        # Disable everything gmock related
        set(BUILD_GMOCK OFF)
        set(gmock_build_tests OFF)
        set(gtest_build_tests OFF)
        set(gtest_build_samples OFF)
        set(INSTALL_GTEST OFF)
        set(INSTALL_GMOCK OFF)
        set(BUILD_SHARED_LIBS OFF)
        set(gtest_force_shared_crt OFF)

        FetchContent_Declare(
            googletest
            GIT_REPOSITORY https://github.com/google/googletest.git
            GIT_TAG        063de7e9578f82b369302001269680b4b1553359 # v1.18.0
        )

        set(CMAKE_FOLDER "ThirdParty")
        FetchContent_MakeAvailable(googletest)
        unset(CMAKE_FOLDER)

        # Manual check - fail if GMock exists
        if(TARGET gmock OR TARGET gmock_main)
            message(FATAL_ERROR "GMock was built despite BUILD_GMOCK=OFF!")
        endif()

        set(TEST_SOURCES
            tests/test_async.cpp
            tests/test_cloneable.cpp
            tests/test_compiler_support.cpp
            tests/test_constraints.cpp
            tests/test_conversions.cpp
            tests/test_property.cpp
            tests/test_signal.cpp
            tests/test_concurrent.cpp
            tests/test_container.cpp
            tests/test_hash.cpp
            tests/test_recast.cpp
            tests/test_tuple.cpp
            tests/test_sync_thread_pool.cpp
            tests/test_exception.cpp
            tests/test_finally.cpp
            tests/test_lazy.cpp
            tests/test_mirrored.cpp
            tests/test_parameter_pack.cpp
            tests/test_resource_wrapper.cpp
            tests/test_trace.cpp
            tests/test_type_map.cpp
            tests/test_wait_for_multiple_signals.cpp
            tests/test_not_null_ptr.cpp
            tests/test_lock_owner.cpp
            tests/test_extension_method.cpp
        )

        foreach(HEADER ${FRAMEWORK_HEADERS})
            string(REGEX REPLACE "^include/" "" HEADER_INCLUDE_PATH ${HEADER})
            string(MAKE_C_IDENTIFIER ${HEADER_INCLUDE_PATH} HEADER_IDENTIFIER)
            set(HEADER_CHECK_SOURCE ${CMAKE_BINARY_DIR}/header_check/${HEADER_IDENTIFIER}.cpp)
            if(HEADER_INCLUDE_PATH STREQUAL "janecekvit/tracing/trace.h")
                file(CONFIGURE OUTPUT ${HEADER_CHECK_SOURCE} CONTENT "#include \"janecekvit/compatibility/compiler_support.h\"\n#if defined(JANECEKVIT_HAS_STD_FORMAT)\n#include \"${HEADER_INCLUDE_PATH}\"\n#endif\n")
            else()
                file(CONFIGURE OUTPUT ${HEADER_CHECK_SOURCE} CONTENT "#include \"${HEADER_INCLUDE_PATH}\"\n")
            endif()
            list(APPEND HEADER_CHECK_SOURCES ${HEADER_CHECK_SOURCE})
        endforeach()

        # framework.h after the function-like macros of <tchar.h> and <windows.h>
        set(PLATFORM_MACROS_SOURCE ${CMAKE_BINARY_DIR}/header_check/platform_macros.cpp)
        file(CONFIGURE OUTPUT ${PLATFORM_MACROS_SOURCE} CONTENT "#define __T(x) L##x\n#define _T(x) __T(x)\n#define _TEXT(x) __T(x)\n#if defined(_WIN32)\n#define min(a, b) (((a) < (b)) ? (a) : (b))\n#define max(a, b) (((a) > (b)) ? (a) : (b))\n#endif\n#include \"janecekvit/framework.h\"\n")
        list(APPEND HEADER_CHECK_SOURCES ${PLATFORM_MACROS_SOURCE})
        source_group("Header checks" FILES ${HEADER_CHECK_SOURCES})

        add_executable(framework_tests ${TEST_SOURCES} ${HEADER_CHECK_SOURCES})

        # Apply strict warnings only to our test code
        add_strict_warnings(framework_tests)

        target_link_libraries(framework_tests
            PRIVATE
                framework
                gtest
                gtest_main
        )

        target_include_directories(framework_tests PRIVATE tests)

        # Organize test files in IDE project explorers
        foreach(TEST_FILE ${TEST_SOURCES})
            source_group("Tests" FILES ${TEST_FILE})
        endforeach()

        # Add tests to CTest
        include(GoogleTest)
        gtest_discover_tests(framework_tests)

        # Targets that must fail to build with the stated diagnostic
        set(CMAKE_FOLDER "Diagnostics")
        if(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND NOT MSVC)
            add_library(holder_reference_outlives_lock OBJECT EXCLUDE_FROM_ALL tests/test_concurrent.cpp)
            target_link_libraries(holder_reference_outlives_lock PRIVATE framework gtest)
            target_compile_definitions(holder_reference_outlives_lock PRIVATE JANECEKVIT_TEST_HOLDER_REFERENCE_OUTLIVES_LOCK)
            target_compile_options(holder_reference_outlives_lock PRIVATE -Werror=dangling)

            add_test(NAME test_concurrent.holder_reference_outliving_lock_is_reported
                COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target holder_reference_outlives_lock --config $<CONFIG>)
            set_tests_properties(test_concurrent.holder_reference_outliving_lock_is_reported PROPERTIES
                PASS_REGULAR_EXPRESSION "will be destroyed at the end of the full-expression"
                TIMEOUT 300
                RESOURCE_LOCK build_tree)
        endif()

        add_library(raw_pointer_make_required_is_deprecated OBJECT EXCLUDE_FROM_ALL tests/test_not_null_ptr.cpp)
        target_link_libraries(raw_pointer_make_required_is_deprecated PRIVATE framework gtest)
        target_compile_definitions(raw_pointer_make_required_is_deprecated PRIVATE JANECEKVIT_TEST_RAW_POINTER_MAKE_REQUIRED_IS_DEPRECATED)
        target_compile_options(raw_pointer_make_required_is_deprecated PRIVATE $<IF:$<CXX_COMPILER_ID:MSVC>,/we4996,-Werror=deprecated-declarations>)

        add_test(NAME test_not_null_ptr.raw_pointer_make_required_is_deprecated
            COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target raw_pointer_make_required_is_deprecated --config $<CONFIG>)
        set_tests_properties(test_not_null_ptr.raw_pointer_make_required_is_deprecated PROPERTIES
            PASS_REGULAR_EXPRESSION "make_required\\(raw\\) deletes the pointer"
            TIMEOUT 300
            RESOURCE_LOCK build_tree)

        add_library(literal_format_is_checked OBJECT EXCLUDE_FROM_ALL tests/test_exception.cpp)
        target_link_libraries(literal_format_is_checked PRIVATE framework gtest)
        target_compile_definitions(literal_format_is_checked PRIVATE JANECEKVIT_TEST_LITERAL_FORMAT_IS_CHECKED)

        add_test(NAME test_exception.literal_format_that_misses_argument_is_rejected
            COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target literal_format_is_checked --config $<CONFIG>)
        set_tests_properties(test_exception.literal_format_that_misses_argument_is_rejected PROPERTIES
            PASS_REGULAR_EXPRESSION "located_format[^\n]*is not a constant expression"
            SKIP_REGULAR_EXPRESSION "an exception checks no format without std::format"
            TIMEOUT 300
            RESOURCE_LOCK build_tree)

        add_library(include_without_std_format OBJECT EXCLUDE_FROM_ALL tests/test_trace.cpp)
        target_link_libraries(include_without_std_format PRIVATE framework gtest)
        target_compile_definitions(include_without_std_format PRIVATE JANECEKVIT_TEST_INCLUDE_WITHOUT_STD_FORMAT)

        add_test(NAME test_trace.include_without_std_format_is_rejected
            COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target include_without_std_format --config $<CONFIG>)
        set_tests_properties(test_trace.include_without_std_format_is_rejected PROPERTIES
            PASS_REGULAR_EXPRESSION "trace.h requires std::format"
            TIMEOUT 300
            RESOURCE_LOCK build_tree)

        add_library(bool_value_is_rejected OBJECT EXCLUDE_FROM_ALL tests/test_type_map.cpp)
        target_link_libraries(bool_value_is_rejected PRIVATE framework gtest)
        target_compile_definitions(bool_value_is_rejected PRIVATE JANECEKVIT_TEST_BOOL_VALUE_IS_REJECTED)

        add_test(NAME test_type_map.bool_value_is_rejected
            COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target bool_value_is_rejected --config $<CONFIG>)
        set_tests_properties(test_type_map.bool_value_is_rejected PROPERTIES
            PASS_REGULAR_EXPRESSION "type_map stores no bool"
            TIMEOUT 300
            RESOURCE_LOCK build_tree)

        add_library(move_only_value_is_rejected OBJECT EXCLUDE_FROM_ALL tests/test_type_map.cpp)
        target_link_libraries(move_only_value_is_rejected PRIVATE framework gtest)
        target_compile_definitions(move_only_value_is_rejected PRIVATE JANECEKVIT_TEST_MOVE_ONLY_VALUE_IS_REJECTED)

        add_test(NAME test_type_map.move_only_value_is_rejected
            COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target move_only_value_is_rejected --config $<CONFIG>)
        set_tests_properties(test_type_map.move_only_value_is_rejected PROPERTIES
            PASS_REGULAR_EXPRESSION "type_map stores only values that can be copied"
            TIMEOUT 300
            RESOURCE_LOCK build_tree)

        add_library(move_only_pack_value_is_rejected OBJECT EXCLUDE_FROM_ALL tests/test_parameter_pack.cpp)
        target_link_libraries(move_only_pack_value_is_rejected PRIVATE framework gtest)
        target_compile_definitions(move_only_pack_value_is_rejected PRIVATE JANECEKVIT_TEST_MOVE_ONLY_PACK_VALUE_IS_REJECTED)

        add_test(NAME test_parameter_pack.move_only_value_is_rejected
            COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target move_only_pack_value_is_rejected --config $<CONFIG>)
        set_tests_properties(test_parameter_pack.move_only_value_is_rejected PROPERTIES
            PASS_REGULAR_EXPRESSION "parameter_pack stores only values that can be copied"
            TIMEOUT 300
            RESOURCE_LOCK build_tree)

        add_library(task_of_reference_is_rejected OBJECT EXCLUDE_FROM_ALL tests/test_async.cpp)
        target_link_libraries(task_of_reference_is_rejected PRIVATE framework gtest)
        target_compile_definitions(task_of_reference_is_rejected PRIVATE JANECEKVIT_TEST_TASK_OF_REFERENCE_IS_REJECTED)

        add_test(NAME test_async.task_of_reference_is_rejected
            COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target task_of_reference_is_rejected --config $<CONFIG>)
        set_tests_properties(test_async.task_of_reference_is_rejected PROPERTIES
            PASS_REGULAR_EXPRESSION "task gives no reference"
            TIMEOUT 300
            RESOURCE_LOCK build_tree)

        add_library(completion_source_of_reference_is_rejected OBJECT EXCLUDE_FROM_ALL tests/test_async.cpp)
        target_link_libraries(completion_source_of_reference_is_rejected PRIVATE framework gtest)
        target_compile_definitions(completion_source_of_reference_is_rejected PRIVATE JANECEKVIT_TEST_COMPLETION_SOURCE_OF_REFERENCE_IS_REJECTED)

        add_test(NAME test_async.completion_source_of_reference_is_rejected
            COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target completion_source_of_reference_is_rejected --config $<CONFIG>)
        set_tests_properties(test_async.completion_source_of_reference_is_rejected PROPERTIES
            PASS_REGULAR_EXPRESSION "completion_source takes no reference"
            TIMEOUT 300
            RESOURCE_LOCK build_tree)

        add_library(assignment_needs_move_that_cannot_throw OBJECT EXCLUDE_FROM_ALL tests/test_resource_wrapper.cpp)
        target_link_libraries(assignment_needs_move_that_cannot_throw PRIVATE framework gtest)
        target_compile_definitions(assignment_needs_move_that_cannot_throw PRIVATE JANECEKVIT_TEST_ASSIGNMENT_NEEDS_MOVE_THAT_CANNOT_THROW)

        add_test(NAME test_resource_wrapper.assignment_of_callback_moved_only_by_throwing_constructor_is_rejected
            COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target assignment_needs_move_that_cannot_throw --config $<CONFIG>)
        set_tests_properties(test_resource_wrapper.assignment_of_callback_moved_only_by_throwing_constructor_is_rejected PROPERTIES
            PASS_REGULAR_EXPRESSION "resource_wrapper assigns a deleter or a callback without an assignment only when its move cannot throw"
            TIMEOUT 300
            RESOURCE_LOCK build_tree)

        if(MSVC)
            add_library(lock_tracking_default OBJECT EXCLUDE_FROM_ALL tests/test_lock_owner.cpp)
            target_link_libraries(lock_tracking_default PRIVATE framework gtest)

            add_library(lock_tracking_runtime OBJECT EXCLUDE_FROM_ALL tests/test_lock_owner.cpp)
            target_link_libraries(lock_tracking_runtime PRIVATE framework gtest)
            target_compile_definitions(lock_tracking_runtime PRIVATE SYNCHRONIZATION_RUNTIME_TRACKING)

            add_executable(lock_tracking_mismatch EXCLUDE_FROM_ALL
                $<TARGET_OBJECTS:lock_tracking_default>
                $<TARGET_OBJECTS:lock_tracking_runtime>)
            target_link_libraries(lock_tracking_mismatch PRIVATE gtest gtest_main)

            add_test(NAME test_lock_owner.mixed_lock_tracking_is_rejected_by_linker
                COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target lock_tracking_mismatch --config $<CONFIG>)
            set_tests_properties(test_lock_owner.mixed_lock_tracking_is_rejected_by_linker PROPERTIES
                PASS_REGULAR_EXPRESSION "mismatch detected for 'janecekvit_lock_tracking'"
                TIMEOUT 300
                RESOURCE_LOCK build_tree)

            add_library(mirrored_checks_enabled OBJECT EXCLUDE_FROM_ALL tests/test_mirrored.cpp)
            target_link_libraries(mirrored_checks_enabled PRIVATE framework gtest)
            target_compile_options(mirrored_checks_enabled PRIVATE /UNDEBUG)

            add_library(mirrored_checks_disabled OBJECT EXCLUDE_FROM_ALL tests/test_mirrored.cpp)
            target_link_libraries(mirrored_checks_disabled PRIVATE framework gtest)
            target_compile_definitions(mirrored_checks_disabled PRIVATE NDEBUG)

            add_executable(mirrored_checks_mismatch EXCLUDE_FROM_ALL
                $<TARGET_OBJECTS:mirrored_checks_enabled>
                $<TARGET_OBJECTS:mirrored_checks_disabled>)
            target_link_libraries(mirrored_checks_mismatch PRIVATE gtest gtest_main)

            add_test(NAME test_mirrored.mixed_checks_are_rejected_by_linker
                COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target mirrored_checks_mismatch --config $<CONFIG>)
            set_tests_properties(test_mirrored.mixed_checks_are_rejected_by_linker PROPERTIES
                PASS_REGULAR_EXPRESSION "mismatch detected for 'janecekvit_mirrored_checks'"
                TIMEOUT 300
                RESOURCE_LOCK build_tree)
        endif()
        unset(CMAKE_FOLDER)

        message(STATUS "Testing enabled with strict warnings")
    endif()

    # Examples
    if(FRAMEWORK_BUILD_EXAMPLES)
        set(EXAMPLE_NAMES
            async
            cloneable
            concurrent
            exception
            extension_method
            lock_owner
            mirrored
            not_null_ptr
            parameter_pack
            property
            resource_wrapper
            signal
            sync_thread_pool
            trace
            type_map
            wait_for_multiple_signals
        )

        set(EXAMPLE_SOURCES examples/main.cpp examples/examples.h)
        foreach(EXAMPLE_NAME ${EXAMPLE_NAMES})
            list(APPEND EXAMPLE_SOURCES examples/${EXAMPLE_NAME}.cpp)
        endforeach()
        source_group("Examples" FILES ${EXAMPLE_SOURCES})

        add_executable(framework_examples ${EXAMPLE_SOURCES})
        add_strict_warnings(framework_examples)
        target_link_libraries(framework_examples PRIVATE framework::framework)

        if(BUILD_TESTING)
            foreach(EXAMPLE_NAME ${EXAMPLE_NAMES})
                add_test(NAME example.${EXAMPLE_NAME} COMMAND framework_examples ${EXAMPLE_NAME})
                set_tests_properties(example.${EXAMPLE_NAME} PROPERTIES TIMEOUT 60)
            endforeach()
        endif()

        message(STATUS "Examples enabled")
    endif()

    # ======================
    #     CUSTOM TARGETS
    # ======================
    set(CMAKE_FOLDER "Tools")

    # Clear target
    add_custom_target(CLEAN_BUILD
        COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target clean
        COMMENT "Cleaning build artifacts..."
        VERBATIM
    )

    # Framework target
    if(BUILD_TESTING)
        add_custom_target(BUILD_FRAMEWORK
            DEPENDS framework framework_tests
            COMMENT "Building framework and tests"
            VERBATIM
        )
    else()
        add_custom_target(BUILD_FRAMEWORK
            DEPENDS framework
            COMMENT "Building framework only"
            VERBATIM
        )
    endif()

    # Static analysis
    if(ENABLE_CLANG_TIDY)
        find_program(CLANG_TIDY_EXE NAMES "clang-tidy")
        if(CLANG_TIDY_EXE)
            message(STATUS "Found clang-tidy: ${CLANG_TIDY_EXE}")

            # Manual clang-tidy check target
            add_custom_target(STATIC_ANALYSIS_CHECK
                COMMAND ${CLANG_TIDY_EXE}
                    --config-file=${CMAKE_SOURCE_DIR}/.clang-tidy
                    --header-filter=.*
                    ${SOURCE_FILES}
                    --
                    -std=c++${CMAKE_CXX_STANDARD}
                    -I${CMAKE_SOURCE_DIR}/include
                    $<$<PLATFORM_ID:Windows>:-D_WIN32_WINNT=0x0601>
                WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                COMMENT "Running clang-tidy analysis"
                VERBATIM
            )

            # Manual clang-tidy fix target
            add_custom_target(STATIC_ANALYSIS_FIX
                COMMAND ${CLANG_TIDY_EXE}
                    --config-file=${CMAKE_SOURCE_DIR}/.clang-tidy
                    --header-filter=.*
                    --fix
                    --fix-errors
                    ${SOURCE_FILES}
                    --
                    -std=c++${CMAKE_CXX_STANDARD}
                    -I${CMAKE_SOURCE_DIR}/include
                    $<$<PLATFORM_ID:Windows>:-D_WIN32_WINNT=0x0601>
                WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                COMMENT "Running clang-tidy with automatic fixes (USE WITH CAUTION!)"
                VERBATIM
            )

            message(STATUS "Static analysis targets enabled")
        else()
            message(STATUS "clang-tidy not found, static analysis targets are disabled")
        endif()
    endif()

    # Clang-Format integration
    if(ENABLE_CLANG_FORMAT)
        find_program(CLANG_FORMAT_EXE NAMES "clang-format")
        if(CLANG_FORMAT_EXE)
            message(STATUS "Found clang-format: ${CLANG_FORMAT_EXE}")

            # Format target - applies formatting
            add_custom_target(FORMAT
                COMMAND ${CLANG_FORMAT_EXE} -i -style=file ${SOURCE_FILES}
                WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                COMMENT "Formatting code with clang-format"
                VERBATIM
            )

            # Show diff in console
            add_custom_target(FORMAT_CHECK
                COMMAND ${CMAKE_COMMAND}
                    -D CLANG_FORMAT_EXE=${CLANG_FORMAT_EXE}
                    -D SOURCE_DIR=${CMAKE_SOURCE_DIR}
                    -D OUTPUT_DIR=${CMAKE_BINARY_DIR}
                    -P ${CMAKE_SOURCE_DIR}/cmake/formatShowDiff.cmake
                WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                COMMENT "Showing formatting differences and saving to ${CMAKE_BINARY_DIR}/formatting.diff"
                VERBATIM
            )

            message(STATUS "Code formatting targets enabled")
        else()
            message(STATUS "clang-format not found, formatting targets are disabled")
        endif()
    endif()
    unset(CMAKE_FOLDER)
endif()

# Installation

if(FRAMEWORK_INSTALL)
    include(GNUInstallDirs)
    include(CMakePackageConfigHelpers)

    install(TARGETS framework
        EXPORT frameworkTargets
        FILE_SET HEADERS
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    )

    install(EXPORT frameworkTargets
        FILE frameworkTargets.cmake
        NAMESPACE framework::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/framework
    )

    configure_package_config_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/frameworkConfig.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/frameworkConfig.cmake"
        INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/framework
        PATH_VARS CMAKE_INSTALL_INCLUDEDIR
    )

    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/frameworkConfigVersion.cmake"
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion
        ARCH_INDEPENDENT
    )

    install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/frameworkConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/frameworkConfigVersion.cmake"
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/framework
    )
endif()
