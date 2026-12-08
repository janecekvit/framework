/*
Copyright (c) 2018 Vit Janecek. All rights reserved.

async.h
Purpose:	header file of asynchronous task creation

@author:  Vit Janecek
@mailto:  <mailto:janecekvit@outlook.com>
@version: 1.05 15/10/2024
*/

#pragma once
#include "janecekvit/synchronization/concurrent.h"
#include "janecekvit/synchronization/wait_for_multiple_signals.h"

#include <atomic>
#include <functional>
#include <future>
#include <list>
#include <queue>
#include <type_traits>

namespace janecekvit::thread::async
{
/// <summary>
/// Runs fn with args on a new thread (std::launch::async).
/// </summary>
/// <returns>The future of the result; its destructor blocks until the task finishes.</returns>
template <typename _Fn, typename... _Args>
	requires std::is_invocable_r_v<std::invoke_result_t<_Fn, _Args...>, _Fn, _Args...>
[[nodiscard]] std::future<std::invoke_result_t<_Fn, _Args...>> create(_Fn&& fn, _Args&&... args)
{
	return std::async(std::launch::async, std::forward<_Fn>(fn), std::forward<_Args>(args)...);
}

} // namespace janecekvit::thread::async
