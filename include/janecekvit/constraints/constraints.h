/*
Copyright (c) 2020 Vit Janecek. All rights reserved.

constraints.h
Purpose:	header file contains set of extended constraints to describe stl containers

@author:  Vit Janecek
@mailto:  <mailto:janecekvit@outlook.com>
@version: 1.16 15/10/2020
*/

#pragma once
#include "janecekvit/compatibility/compiler_support.h"

#include <algorithm>
#include <any>
#include <concepts>
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <iterator>
#include <limits>
#include <list>
#include <memory>
#include <mutex>
#include <optional>
#include <ranges>
#include <semaphore>
#include <shared_mutex>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <typeindex>
#include <variant>

namespace janecekvit::constraints
{
/// <summary>
/// Tag for final_action without an exception callback.
/// </summary>
class default_exception_callback
{
};

/// <summary>
/// Always false; makes a static_assert in a discarded if constexpr branch depend on a template parameter.
/// </summary>
template <typename>
inline constexpr bool always_false_v = false;

/// <summary>
/// Whether _T is a std::shared_ptr.
/// </summary>
template <class _T>
struct is_shared_ptr_helper : std::false_type
{
};

template <class _T>
struct is_shared_ptr_helper<std::shared_ptr<_T>> : std::true_type
{
};

template <class _T>
struct is_shared_ptr : is_shared_ptr_helper<typename std::remove_cv<_T>::type>
{
};
template <class _T>
inline constexpr bool is_shared_ptr_v = is_shared_ptr<_T>::value;

/// <summary>
/// Whether _T is a std::weak_ptr.
/// </summary>
template <class _T>
struct is_weak_ptr_helper : std::false_type
{
};

template <class _T>
struct is_weak_ptr_helper<std::weak_ptr<_T>> : std::true_type
{
};

template <class _T>
struct is_weak_ptr : is_weak_ptr_helper<typename std::remove_cv<_T>::type>
{
};
template <class _T>
inline constexpr bool is_weak_ptr_v = is_weak_ptr<_T>::value;

/// <summary>
/// Whether _T is a std::unique_ptr with any deleter.
/// </summary>
template <class _T>
struct is_unique_ptr_helper : std::false_type
{
};

template <class _T, class _Deleter>
struct is_unique_ptr_helper<std::unique_ptr<_T, _Deleter>> : std::true_type
{
};

template <class _T>
struct is_unique_ptr : is_unique_ptr_helper<typename std::remove_cv<_T>::type>
{
};

template <class _T>
inline constexpr bool is_unique_ptr_v = is_unique_ptr<_T>::value;

/// <summary>
/// Whether _T is a raw pointer, a std::shared_ptr or a std::unique_ptr.
/// </summary>
template <class _T>
struct is_any_pointer : std::disjunction<is_shared_ptr<_T>, is_unique_ptr<_T>, std::is_pointer<_T>>
{
};

template <class _T>
inline constexpr bool is_any_pointer_v = is_any_pointer<_T>::value;

/// <summary>
/// Whether the type is a std::pair.
/// </summary>
template <class... _Args>
struct is_pair_helper : std::false_type
{
};

template <class... _Args>
struct is_pair_helper<std::pair<_Args...>> : std::true_type
{
};

template <class... _Args>
struct is_pair : is_pair_helper<typename std::remove_cv<_Args...>::type>
{
};
template <class _T>
inline constexpr bool is_pair_v = is_pair<_T>::value;

/// <summary>
/// Whether _T has a member find(_U) comparable with end(), as associative containers and strings do.
/// </summary>
template <class _T, class _U, class = void>
struct is_foundable_helper : std::false_type
{
};

template <class _T, class _U>
struct is_foundable_helper<_T, _U, std::void_t<decltype(std::declval<_T&>().find(std::declval<_U>()) == std::declval<_T&>().end())>> : std::true_type
{
};

template <class _T, class _U>
struct is_foundable : is_foundable_helper<typename std::remove_cv<_T>::type, typename std::remove_cv<_U>::type>
{
};
template <class _T, class _U>
inline constexpr bool is_foundable_v = is_foundable<_T, _U>::value;

/// <summary>
/// Whether _T has begin(), end() and size().
/// </summary>
template <class _T, class = void, class = void, class = void>
struct is_container_helper : std::false_type
{
};

template <class _T>
struct is_container_helper<_T, std::void_t<decltype(std::declval<_T>().begin())>, std::void_t<decltype(std::declval<_T>().end())>, std::void_t<decltype(std::declval<_T>().size())>> : std::true_type
{
};

template <class _T>
struct is_container : is_container_helper<typename std::remove_cv<_T>::type>
{
};

template <class _T>
inline constexpr bool is_container_v = is_container<_T>::value;

/// <summary>
/// Whether _T has concurrent() and exclusive() accessors, as synchronization::concurrent containers do.
/// </summary>
template <class _T, class = void, class = void>
struct is_concurrent_container_helper : std::false_type
{
};

template <class _T>
struct is_concurrent_container_helper<_T, std::void_t<decltype(std::declval<_T>().concurrent())>, std::void_t<decltype(std::declval<_T>().exclusive())>> : std::true_type
{
};

template <class _T>
struct is_concurrent_container : is_concurrent_container_helper<typename std::remove_cv<_T>::type>
{
};

template <class _T>
inline constexpr bool is_concurrent_container_v = is_concurrent_container<_T>::value;

/// <summary>
/// Whether _T satisfies std::input_or_output_iterator.
/// </summary>
template <class _T>
struct is_iterator : std::bool_constant<std::input_or_output_iterator<typename std::remove_cv<_T>::type>>
{
};

template <class _T>
inline constexpr bool is_iterator_v = is_iterator<_T>::value;

template <typename _T>
struct is_tuple_helper : std::false_type
{
};

template <typename... _Args>
struct is_tuple_helper<std::tuple<_Args...>> : std::true_type
{
};

/// <summary>
/// Whether _T is a std::tuple, cv qualifier ignored.
/// </summary>
template <typename _T>
struct is_tuple : is_tuple_helper<std::remove_cv_t<_T>>
{
};

template <typename _T>
inline constexpr bool is_tuple_v = is_tuple<_T>::value;

/// <summary>
/// Whether _T is one of the element types of the std::tuple _Tuple.
/// </summary>
template <typename _T, typename _Tuple>
struct is_type_in_tuple;

template <typename _T, typename... _Types>
struct is_type_in_tuple<_T, std::tuple<_Types...>> : std::disjunction<std::is_same<_T, _Types>...>
{
};

template <typename _T, typename _Tuple>
inline constexpr bool is_type_in_tuple_v = is_type_in_tuple<_T, _Tuple>::value;

/// <summary>
/// Whether _T is one of the alternatives of the std::variant _Variant.
/// </summary>
template <typename _T, typename _Variant>
struct is_type_in_variant;

template <typename _T, typename... _Types>
struct is_type_in_variant<_T, std::variant<_Types...>> : std::disjunction<std::is_same<_T, _Types>...>
{
};

template <typename _T, typename _Variant>
inline constexpr bool is_type_in_variant_v = is_type_in_variant<_T, _Variant>::value;

/// <summary>
/// The std::variant of the alternatives of both variants, each alternative once, in order of first appearance.
/// </summary>
template <class... _Args>
struct unify_variant;

template <class _Variant, class... _Types>
struct variant_append_unique
{
	using type = _Variant;
};

template <class... _Types1, class _Head, class... _Tail>
struct variant_append_unique<std::variant<_Types1...>, _Head, _Tail...>
	: variant_append_unique<std::conditional_t<(std::is_same_v<_Head, _Types1> || ...), std::variant<_Types1...>, std::variant<_Types1..., _Head>>, _Tail...>
{
};

template <class... _Types1, class... _Types2>
struct unify_variant<std::variant<_Types1...>, std::variant<_Types2...>> : variant_append_unique<std::variant<_Types1...>, _Types2...>
{
};

template <class _Variant1, class _Variant2>
using unify_variant_t = typename unify_variant<_Variant1, _Variant2>::type;

/// <summary>
/// Whether _T is a std::initializer_list.
/// </summary>
template <typename _T>
struct is_initializer_list : std::false_type
{
};

template <typename _T>
struct is_initializer_list<std::initializer_list<_T>> : std::true_type
{
};

template <typename _T>
inline constexpr bool is_initializer_list_v = is_initializer_list<_T>::value;

/// <summary>
/// Whether _T converts to _U only explicitly: _U is constructible from _T, but _T does not convert to _U implicitly.
/// </summary>
template <class _T, class _U>
struct is_explicitly_convertible : std::integral_constant<bool, std::is_constructible_v<_U, _T> && !std::is_convertible_v<std::decay_t<_T>, _U>>
{
};

template <class _T, class _U>
inline constexpr bool is_explicitly_convertible_v = is_explicitly_convertible<_T, _U>::value;

/// <summary>
/// Whether decayed _T converts implicitly to _U and is not _U itself.
/// </summary>
template <class _T, class _U>
inline constexpr bool is_convertible_v = std::is_convertible_v<std::decay_t<_T>, _U> && !std::is_same_v<std::decay_t<_T>, _U>;

/// <summary>
/// A container in which a _Key can be found: by its member find(), or by comparing its elements from begin() to end().
/// </summary>
template <class _Container, class _Key>
concept searchable_container = is_foundable_v<_Container, _Key> || (std::ranges::common_range<_Container> && requires(_Container& container, const _Key& key) {
	{ *container.begin() == key } -> std::convertible_to<bool>;
	container.end();
});

template <class _Condition, class _Lock>
concept condition_variable_notify = requires(_Condition& condition, _Lock& lock) {
	{
		condition.notify_one()
	} noexcept;
	{
		condition.notify_all()
	} noexcept;
	{
		condition.wait(lock)
	};
};

template <class _Condition, class _Lock, class _Predicate>
concept condition_variable_pred = condition_variable_notify<_Condition, _Lock> && requires(_Condition& condition, _Lock& lock, _Predicate&& predicate) {
	{
		condition.wait(lock, std::move(predicate))
	};
};

template <class _Fmt>
concept format_string_view = std::is_constructible_v<std::string_view, _Fmt>;

template <class _Fmt>
concept format_wstring_view = std::is_constructible_v<std::wstring_view, _Fmt>;

template <class _Fmt>
concept format_view = format_string_view<_Fmt> || format_wstring_view<_Fmt>;

template <class _String>
concept format_output = std::is_same_v<_String, std::string> || std::is_same_v<_String, std::wstring>;

#if defined(JANECEKVIT_HAS_STD_FORMAT)
/// <summary>
/// True when std::formatter<_Type, _Char> is enabled, cv and reference of _Type ignored; for a _Type without them what std::formattable tells from C++23.
/// </summary>
template <class _Type, class _Char>
concept has_formatter = std::default_initializable<std::formatter<std::remove_cvref_t<_Type>, _Char>>;
#endif

template <class _Enum>
concept enum_type = std::is_enum_v<_Enum>;

template <class _String>
concept string_type = std::is_same_v<_String, std::string> || std::is_same_v<_String, std::wstring> || std::is_same_v<_String, std::u8string> || std::is_same_v<_String, std::u16string> || std::is_same_v<_String, std::u32string>;

template <class _Condition>
concept condition_variable_type = std::is_same_v<std::condition_variable, _Condition> || std::is_same_v<std::condition_variable_any, _Condition>;

template <class _Semaphore>
struct is_counting_semaphore : std::false_type
{
};

template <std::ptrdiff_t _LeastMaxValue>
struct is_counting_semaphore<std::counting_semaphore<_LeastMaxValue>> : std::true_type
{
};

template <class _Semaphore>
inline constexpr bool is_counting_semaphore_v = is_counting_semaphore<_Semaphore>::value;

/// <summary>
/// Any std::counting_semaphore with the default _LeastMaxValue, otherwise the one with exactly that largest value.
/// </summary>
template <class _Semaphore, std::ptrdiff_t _LeastMaxValue = (std::numeric_limits<std::ptrdiff_t>::max)()>
concept semaphore_type = is_counting_semaphore_v<_Semaphore> && (_LeastMaxValue == (std::numeric_limits<std::ptrdiff_t>::max)() || std::is_same_v<std::counting_semaphore<_LeastMaxValue>, _Semaphore>);

template <class _Semaphore>
concept binary_semaphore_type = std::is_same_v<std::binary_semaphore, _Semaphore>;

template <typename _Type>
concept pointer_type = is_any_pointer_v<_Type> ||
					   requires(_Type pointer) {
						   { *pointer } -> std::convertible_to<typename std::remove_reference<decltype(*pointer)>::type&>;
						   { pointer.operator->() } -> std::convertible_to<typename std::remove_reference<decltype(*pointer)>::type*>;
						   { static_cast<bool>(pointer) } -> std::convertible_to<bool>;
					   };

template <typename _Type>
concept mutable_array = std::is_array_v<std::remove_reference_t<_Type>> && !std::is_const_v<std::remove_all_extents_t<std::remove_reference_t<_Type>>>;

template <typename _Type>
concept smart_pointer_type = is_weak_ptr_v<_Type> || is_shared_ptr_v<_Type> || is_unique_ptr_v<_Type>;

template <typename _Type>
concept is_shared_mutex_type = std::is_same_v<std::shared_mutex, _Type> || std::is_same_v<std::shared_timed_mutex, _Type>;

template <typename _Type>
concept is_mutex_type = std::is_same_v<std::mutex, _Type> || std::is_same_v<std::timed_mutex, _Type>;

template <typename _Type>
concept is_recursive_mutex_type = std::is_same_v<std::recursive_mutex, _Type> || std::is_same_v<std::recursive_timed_mutex, _Type>;

} // namespace janecekvit::constraints
