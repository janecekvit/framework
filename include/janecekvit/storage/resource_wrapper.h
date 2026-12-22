#pragma once

/*
Copyright (c) 2020 Vit janecek <mailto:janecekvit@outlook.com>.
All rights reserved.

resource_wrapper.h
Purpose:	header file contains RAII pattern

@author: Vit Janecek
@mailto: <mailto:janecekvit@outlook.com>
@version 1.06 10/06/2021
*/

#include "janecekvit/constraints/constraints.h"

#include <concepts>
#include <cstddef>
#include <exception>
#include <functional>
#include <memory>
#include <ranges>
#include <string>
#include <tuple>
#include <type_traits>
#include <typeinfo>
#include <utility>

namespace janecekvit::storage
{
template <typename _Type>
concept is_default_exception_callback = std::is_same_v<_Type, constraints::default_exception_callback>;

/// <summary>
/// RAII wrapper that runs the deleter on the resource when the last copy of the wrapper releases it.
/// Deleter exceptions are swallowed; std::exception based ones go to the optional exception callback.
/// </summary>
template <class _Resource, class _ResourceDeleter = std::function<void(_Resource&)>, class _ExceptionCallback = constraints::default_exception_callback>
class resource_wrapper
{
public:
	class deleter_missing_exception
		: public std::exception
	{
	public:
		deleter_missing_exception(const std::type_info& type_info)
		{
			using namespace std::string_literals;
			_text = "resource_wrapper: Deleter with specified type cannot be found: "s + type_info.name();
		}

		const char* what() const noexcept override
		{
			return _text.data();
		}

	private:
		std::string _text;
	};

private:
	struct null_literal
	{
		template <std::same_as<std::nullptr_t> _Null>
		operator _Null() const noexcept;
	};

	struct owned_resource
	{
		template <typename _FwdType>
		owned_resource(_FwdType&& handed_resource, const _ResourceDeleter& handed_deleter, const _ExceptionCallback& handed_callback)
			: deleter(handed_deleter)
			, exception_callback(handed_callback)
			, resource(std::make_unique<_Resource>(std::forward<_FwdType>(handed_resource)))
		{
		}

		owned_resource(const owned_resource&) = delete;
		owned_resource(owned_resource&&) = delete;
		owned_resource& operator=(const owned_resource&) = delete;
		owned_resource& operator=(owned_resource&&) = delete;

		~owned_resource()
		{
			_release(*resource, deleter, exception_callback);
		}

		_ResourceDeleter deleter;
		_ExceptionCallback exception_callback;
		std::unique_ptr<_Resource> resource;
	};

	static constexpr bool _compares_with_nullptr = requires(const _Resource& resource) { { resource == nullptr } -> std::convertible_to<bool>; };
	static constexpr bool _compares_with_null_literal = requires(const _Resource& resource, const null_literal& null) { { resource == null } -> std::convertible_to<bool>; };
	static constexpr bool _is_built_from_text = std::ranges::range<_Resource> || std::constructible_from<_Resource, const char*> || std::constructible_from<_Resource, const wchar_t*>;
	static constexpr bool _is_nullable = _compares_with_nullptr && (std::is_pointer_v<_Resource> || _compares_with_null_literal || !_is_built_from_text);

public:
	using accessor = typename std::function<void(_Resource&)>;
	using const_accessor = typename std::function<void(const _Resource&)>;

	virtual ~resource_wrapper() noexcept
	{
		if (!_resource)
			return;

		_resource.reset();

		try
		{
			_check_deleter();
		}
		catch (const std::exception& ex)
		{
			if constexpr (!is_default_exception_callback<_ExceptionCallback>)
			{
				try
				{
					_exception_callback(ex);
				}
				catch (...)
				{
				}
			}
		}
	}

	constexpr resource_wrapper() = delete;

	constexpr resource_wrapper(_ResourceDeleter&& deleter)
		: _resource(_create_resource(_Resource{}, deleter, _ExceptionCallback{}))
		, _deleter(std::forward<_ResourceDeleter>(deleter))
	{
	}

	constexpr resource_wrapper(_Resource&& resource, _ResourceDeleter&& deleter)
		: _resource(_create_resource(std::move(resource), deleter, _ExceptionCallback{}))
		, _deleter(std::forward<_ResourceDeleter>(deleter))
	{
	}

	constexpr resource_wrapper(const _Resource& resource, _ResourceDeleter&& deleter)
		: _resource(_create_resource(resource, deleter, _ExceptionCallback{}))
		, _deleter(std::forward<_ResourceDeleter>(deleter))
	{
	}

	constexpr resource_wrapper(_Resource&& resource, _ResourceDeleter&& deleter, _ExceptionCallback&& exception_callback)
		requires(std::is_invocable_v<const _ExceptionCallback&, const std::exception&>)
		: _resource(_create_resource(std::move(resource), deleter, exception_callback))
		, _deleter(std::forward<_ResourceDeleter>(deleter))
		, _exception_callback(std::forward<_ExceptionCallback>(exception_callback))
	{
	}

	constexpr resource_wrapper(const _Resource& resource, _ResourceDeleter&& deleter, _ExceptionCallback&& exception_callback)
		requires(std::is_invocable_v<const _ExceptionCallback&, const std::exception&>)
		: _resource(_create_resource(resource, deleter, exception_callback))
		, _deleter(std::forward<_ResourceDeleter>(deleter))
		, _exception_callback(std::forward<_ExceptionCallback>(exception_callback))
	{
	}

	constexpr resource_wrapper(const resource_wrapper& other)
		requires(std::is_copy_constructible_v<_Resource>)
		: _resource(other._resource)
		, _deleter(other._deleter)
		, _exception_callback(other._exception_callback)
	{
	}

	constexpr resource_wrapper(const resource_wrapper&)
		requires(!std::is_copy_constructible_v<_Resource>)
	= delete;

	constexpr resource_wrapper(resource_wrapper&& other) noexcept(std::is_nothrow_move_constructible_v<_ResourceDeleter> && std::is_nothrow_move_constructible_v<_ExceptionCallback>)
		: _resource(std::move(other._resource))
		, _deleter(std::move(other._deleter))
		, _exception_callback(std::move(other._exception_callback))
	{
	}

	constexpr resource_wrapper& operator=(const resource_wrapper& other)
		requires(std::is_copy_constructible_v<_Resource>)
	{
		return *this = resource_wrapper(other);
	}

	constexpr resource_wrapper& operator=(const resource_wrapper&)
		requires(!std::is_copy_constructible_v<_Resource>)
	= delete;

	constexpr resource_wrapper& operator=(resource_wrapper&& other) noexcept((!std::is_move_assignable_v<_ExceptionCallback> || std::is_nothrow_move_assignable_v<_ExceptionCallback>) && (!std::is_move_assignable_v<_ResourceDeleter> || std::is_nothrow_move_assignable_v<_ResourceDeleter>))
	{
		if (this == std::addressof(other))
			return *this;

		_take_member(_deleter, other._deleter);
		_take_member(_exception_callback, other._exception_callback);
		_resource = std::move(other._resource);
		return *this;
	}

	constexpr resource_wrapper& operator=(const _Resource& resource)
	{
		_check_deleter();
		_resource = _create_resource(resource, _deleter, _exception_callback);
		return *this;
	}

	constexpr resource_wrapper& operator=(_Resource&& resource)
	{
		_check_deleter();
		_resource = _create_resource(std::move(resource), _deleter, _exception_callback);
		return *this;
	}

	constexpr void reset()
	{
		_check_deleter();
		_resource = _create_resource(_Resource{}, _deleter, _exception_callback);
	}

	constexpr void retrieve(const const_accessor& access) const
	{
		access(*_resource);
	}

	constexpr void update(const accessor& access)
	{
		access(*_resource);
	}

	[[nodiscard]] constexpr operator const _Resource&() const&
	{
		return *_resource;
	}

	[[nodiscard]] constexpr operator _Resource&() &
	{
		return *_resource;
	}

	[[nodiscard]] constexpr operator _Resource&&() &&
	{
		return std::move(*_resource);
	}

	template <class _Quantified = _Resource, std::enable_if_t<constraints::is_convertible_v<_Quantified, bool> || constraints::is_explicitly_convertible_v<_Quantified&, bool>, int> = 0>
	[[nodiscard]] constexpr explicit operator bool() noexcept(noexcept(static_cast<bool>(std::declval<_Resource&>())))
	{
		return static_cast<bool>(std::as_const(*this));
	}

	template <class _Quantified = _Resource, std::enable_if_t<constraints::is_convertible_v<_Quantified, bool> || constraints::is_explicitly_convertible_v<_Quantified&, bool>, int> = 0>
	[[nodiscard]] constexpr explicit operator bool() const noexcept(noexcept(static_cast<bool>(std::declval<_Resource&>())))
	{
		return _resource && static_cast<bool>(*_resource);
	}

	template <class _Quantified = _Resource, std::enable_if_t<constraints::is_container_v<_Quantified>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) begin() noexcept(noexcept(std::declval<_Quantified&>().begin()))
	{
		return _resource->begin();
	}

	template <class _Quantified = _Resource, std::enable_if_t<constraints::is_container_v<const _Quantified&>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) begin() const noexcept(noexcept(std::declval<const _Quantified&>().begin()))
	{
		return std::as_const(*_resource).begin();
	}

	template <class _Quantified = _Resource, std::enable_if_t<constraints::is_container_v<_Quantified>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) end() noexcept(noexcept(std::declval<_Quantified&>().end()))
	{
		return _resource->end();
	}

	template <class _Quantified = _Resource, std::enable_if_t<constraints::is_container_v<const _Quantified&>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) end() const noexcept(noexcept(std::declval<const _Quantified&>().end()))
	{
		return std::as_const(*_resource).end();
	}

	template <class _Quantified = _Resource, std::enable_if_t<constraints::is_container_v<_Quantified>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) size() const noexcept(noexcept(std::declval<_Quantified&>().size()))
	{
		return _resource->size();
	}

	template <class _Quantified = _Resource, std::enable_if_t<std::is_pointer_v<_Quantified>, int> = 0>
	[[nodiscard]] constexpr auto operator->() & noexcept -> _Resource&
	{
		return *_resource;
	}

	template <class _Quantified = _Resource, std::enable_if_t<std::is_pointer_v<_Quantified>, int> = 0>
	[[nodiscard]] constexpr auto operator->() const& noexcept -> const _Resource&
	{
		return *_resource;
	}

	template <class _Quantified = _Resource, std::enable_if_t<!std::is_pointer_v<_Quantified> && !constraints::is_shared_ptr_v<_Quantified>, int> = 0>
	[[nodiscard]] constexpr auto operator->() & noexcept -> _Resource*
	{
		return std::addressof(*_resource);
	}

	template <class _Quantified = _Resource, std::enable_if_t<!std::is_pointer_v<_Quantified> && !constraints::is_shared_ptr_v<_Quantified>, int> = 0>
	[[nodiscard]] constexpr auto operator->() const& noexcept -> const _Resource*
	{
		return std::addressof(*_resource);
	}

	template <class _Quantified = _Resource, std::enable_if_t<!std::is_pointer_v<_Quantified> && constraints::is_shared_ptr_v<_Quantified>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) operator->() & noexcept
	{
		return *_resource;
	}

	template <class _Quantified = _Resource, std::enable_if_t<!std::is_pointer_v<_Quantified> && constraints::is_shared_ptr_v<_Quantified>, int> = 0>
	[[nodiscard]] constexpr decltype(auto) operator->() const& noexcept
	{
		return *_resource;
	}

	[[nodiscard]] constexpr _Resource* operator&()
	{
		return std::addressof(*_resource);
	}

protected:
	template <typename _FwdType>
	[[nodiscard]] constexpr std::shared_ptr<_Resource> _create_resource(_FwdType&& resource, const _ResourceDeleter& deleter, const _ExceptionCallback& exception_callback)
	{
		std::shared_ptr<owned_resource> owned;
		try
		{
			owned = std::make_shared<owned_resource>(std::forward<_FwdType>(resource), deleter, exception_callback);
		}
		catch (...)
		{
			if constexpr (std::is_const_v<std::remove_reference_t<_FwdType>>)
			{
				_Resource copied(resource);
				_release(copied, deleter, exception_callback);
			}
			else
			{
				_release(resource, deleter, exception_callback);
			}

			throw;
		}

		_Resource* created = owned->resource.get();
		return std::shared_ptr<_Resource>(created, [owned = std::move(owned)](_Resource*) mutable noexcept
			{
				owned.reset();
			});
	}

	static void _release(_Resource& released, const _ResourceDeleter& deleter, [[maybe_unused]] const _ExceptionCallback& exception_callback) noexcept
	{
		try
		{
			if (_is_deleter_set(deleter) && !_is_null(released))
				deleter(released);
		}
		catch (const std::exception& ex)
		{
			if constexpr (!is_default_exception_callback<_ExceptionCallback>)
			{
				try
				{
					exception_callback(ex);
				}
				catch (...)
				{
				}
			}
		}
		catch (...)
		{
		}
	}

	void _check_deleter() const
	{
		if (!_is_deleter_set(_deleter))
			throw deleter_missing_exception(typeid(_ResourceDeleter));
	}

	[[nodiscard]] static constexpr bool _is_deleter_set(const _ResourceDeleter& deleter)
	{
		if constexpr (std::is_constructible_v<bool, const _ResourceDeleter&>)
		{
			if (deleter)
				return true;

			return false;
		}
		else
		{
			return true;
		}
	}

	[[nodiscard]] static constexpr bool _is_null(const _Resource& resource)
	{
		if constexpr (_is_nullable)
		{
			if (resource == nullptr)
				return true;

			return false;
		}
		else
		{
			return false;
		}
	}

	std::shared_ptr<_Resource> _resource{};
	_ResourceDeleter _deleter{};
	_ExceptionCallback _exception_callback{};

private:
	template <class _Member>
	static constexpr void _take_member(_Member& target, _Member& source) noexcept(!std::is_move_assignable_v<_Member> || std::is_nothrow_move_assignable_v<_Member>)
	{
		if constexpr (std::is_move_assignable_v<_Member>)
		{
			target = std::move(source);
		}
		else
		{
			static_assert(std::is_nothrow_move_constructible_v<_Member>, "resource_wrapper assigns a deleter or a callback without an assignment only when its move cannot throw");
			std::destroy_at(std::addressof(target));
			std::construct_at(std::addressof(target), std::move(source));
		}
	}
};

} // namespace janecekvit::storage
