// /////////////////////////////////////////////////////////////////////////////
// Name:        src/core/jthread_compat.hpp
// Purpose:     Portable std::jthread / std::stop_token (shim for Apple libc++)
// Author:      Wanjare S<samuelwanjare@protonmail.com>
// Created:     2026-12-18
// Copyright:   (c) 2026 Magpiny. All rights reserved.
// Licence:     GPL-3.0-or-later
// /////////////////////////////////////////////////////////////////////////////

#pragma once

// SPDX-License-Identifier: GPL-3.0-or-later

#include <version>

#if defined(__cpp_lib_jthread) && __cpp_lib_jthread >= 201911L

#include <stop_token>
#include <thread>

namespace dobar::core {
using jthread = std::jthread;
using stop_token = std::stop_token;
} // namespace dobar::core

#else

// Apple Clang's libc++ (Xcode 16) ships std::jthread only behind
// -fexperimental-library. This minimal cooperative-cancellation shim covers
// exactly the subset Dobar uses: construct with f(stop_token), request_stop(),
// joinable(), join(), and auto request_stop()+join() on destruction.

#include <atomic>
#include <memory>
#include <thread>
#include <utility>

namespace dobar::core {

class stop_token {
public:
    stop_token() = default;
    explicit stop_token(std::shared_ptr<std::atomic<bool>> state)
        : m_state(std::move(state)) {}

    [[nodiscard]] bool stop_requested() const noexcept {
        return m_state && m_state->load(std::memory_order_acquire);
    }

private:
    std::shared_ptr<std::atomic<bool>> m_state;
};

class jthread {
public:
    jthread() noexcept = default;

    template <typename Fn>
    explicit jthread(Fn &&fn)
        : m_state(std::make_shared<std::atomic<bool>>(false))
        , m_thread([state = m_state, f = std::forward<Fn>(fn)]() mutable { f(stop_token(state)); }) {}

    jthread(const jthread &) = delete;
    jthread &operator=(const jthread &) = delete;

    jthread(jthread &&other) noexcept = default;

    jthread &operator=(jthread &&other) noexcept {
        if (this != &other) {
            Reset();
            m_state = std::move(other.m_state);
            m_thread = std::move(other.m_thread);
        }
        return *this;
    }

    ~jthread() { Reset(); }

    [[nodiscard]] bool joinable() const noexcept { return m_thread.joinable(); }
    void join() { m_thread.join(); }

    bool request_stop() noexcept {
        if (!m_state) {
            return false;
        }
        return !m_state->exchange(true, std::memory_order_acq_rel);
    }

private:
    void Reset() {
        if (m_thread.joinable()) {
            request_stop();
            m_thread.join();
        }
    }

    std::shared_ptr<std::atomic<bool>> m_state;
    std::thread m_thread;
};

} // namespace dobar::core

#endif
