// task.h - exponential::Task<T>, the coroutine type of the client's operations.
//
// The typed operations return C++ values (ContentPage, Content, ...), which a WinRT IAsyncOperation<T> cannot carry
// (it needs a WinRT type), so they are coroutines of this small type: it starts at once, like a C++/WinRT async
// operation, can be co_await-ed from any coroutine (IAsyncAction, IAsyncOperation, fire_and_forget, another Task)
// and waited for with get() outside one (not on a UI thread). An exception thrown in the operation, such as
// exponential::Error, reaches the co_await or get() unchanged. Client::GetJsonAsync() is the operation as a real
// IAsyncOperation<IJsonValue>.
//
// SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
// SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
#pragma once

#include <condition_variable>
#include <coroutine>
#include <exception>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>

namespace exponential
{
    template <typename T>
    class Task
    {
        struct State
        {
            std::mutex lock;
            std::condition_variable done_signal;
            bool done = false;
            std::optional<T> value;
            std::exception_ptr error;
            std::coroutine_handle<> waiter;
        };

    public:
        struct promise_type
        {
            std::shared_ptr<State> state = std::make_shared<State>();

            Task get_return_object() noexcept { return Task{ state }; }
            std::suspend_never initial_suspend() noexcept { return {}; }
            std::suspend_never final_suspend() noexcept { return {}; }

            void return_value(T value)
            {
                finish([&] { state->value.emplace(std::move(value)); });
            }

            // co_return of an exception_ptr: the operation fails with it without a throw in its own frame; the
            // co_await or get() throws it.
            void return_value(std::exception_ptr error)
            {
                finish([&] { state->error = std::move(error); });
            }

            void unhandled_exception() noexcept
            {
                finish([&] { state->error = std::current_exception(); });
            }

        private:
            template <typename F>
            void finish(F&& store)
            {
                std::coroutine_handle<> waiter;
                {
                    std::lock_guard guard(state->lock);
                    store();
                    state->done = true;
                    waiter = std::exchange(state->waiter, nullptr);
                }
                state->done_signal.notify_all();
                if (waiter)
                {
                    waiter.resume();   // the coroutine that co_awaits this one goes on, on this thread
                }
            }
        };

        Task() = default;

        // co_await
        bool await_ready() const noexcept
        {
            std::lock_guard guard(m_state->lock);
            return m_state->done;
        }

        bool await_suspend(std::coroutine_handle<> waiter) noexcept
        {
            std::lock_guard guard(m_state->lock);
            if (m_state->done)
            {
                return false;
            }
            m_state->waiter = waiter;
            return true;
        }

        T await_resume() { return take(); }

        // Waits for the result outside a coroutine (a console program's main, a worker thread; not a UI thread).
        T get()
        {
            {
                std::unique_lock guard(m_state->lock);
                m_state->done_signal.wait(guard, [&] { return m_state->done; });
            }
            return take();
        }

        bool is_done() const noexcept { return await_ready(); }

    private:
        explicit Task(std::shared_ptr<State> state) noexcept : m_state(std::move(state)) {}

        T take()
        {
            if (m_state->error)
            {
                std::rethrow_exception(m_state->error);
            }
            return std::move(*m_state->value);
        }

        std::shared_ptr<State> m_state;
    };
}
