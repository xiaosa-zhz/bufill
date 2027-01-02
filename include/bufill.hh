// SPDX-License-Identifier: BSL-1.0
#ifndef BUFILL_HH
#define BUFILL_HH

#include <cstring>
#include <cstddef>
#include <coroutine>
#include <type_traits>
#include <utility>
#include <span>

namespace bufill {

namespace details {

class suspend_maybe
{
public:
    suspend_maybe() = delete;
    constexpr suspend_maybe(const suspend_maybe&) = default;
    constexpr suspend_maybe& operator=(const suspend_maybe&) = default;
    constexpr suspend_maybe(bool ready) noexcept : is_ready(ready) {}
    constexpr bool await_ready() const noexcept { return is_ready; }
    static constexpr void await_suspend(std::coroutine_handle<>) noexcept {}
    static constexpr void await_resume() noexcept {}
private:
    bool is_ready;
};

template<typename CharT>
inline constexpr bool is_char_type =
    std::is_same_v<CharT, char> ||
    std::is_same_v<CharT, wchar_t> ||
    std::is_same_v<CharT, char8_t> ||
    std::is_same_v<CharT, char16_t> ||
    std::is_same_v<CharT, char32_t>;

template<typename T>
constexpr std::pair<T*, std::size_t> decompose(std::span<T> span) noexcept {
    return { span.data(), span.size() };
}

} // namespace bufill::details

template<typename T>
    requires std::is_trivially_copyable_v<T>
          && std::is_trivially_copy_assignable_v<T>
          && std::is_trivially_destructible_v<T>
class buffer_fill
{
public:
    buffer_fill() = default;
    buffer_fill(const buffer_fill&) = delete;
    buffer_fill& operator=(const buffer_fill&) = delete;

    buffer_fill(buffer_fill&& other) noexcept
        : handle(std::exchange(other.handle, nullptr))
    {}

    buffer_fill& operator=(buffer_fill&& other) noexcept {
        buffer_fill(std::move(other)).swap(*this);
        return *this;
    }

    ~buffer_fill() { if (handle) handle.destroy(); }

    void swap(buffer_fill& other) noexcept {
        std::swap(handle, other.handle);
    }

    friend void swap(buffer_fill& lhs, buffer_fill& rhs) noexcept {
        lhs.swap(rhs);
    }

    class promise_type
    {
    public:
        static constexpr std::suspend_always initial_suspend() noexcept { return {}; }
        static constexpr std::suspend_always final_suspend() noexcept { return {}; }
        [[noreturn]] static constexpr void unhandled_exception() { throw; }
        static constexpr void return_void() noexcept {}

        buffer_fill get_return_object() noexcept {
            return buffer_fill(std::coroutine_handle<promise_type>::from_promise(*this));
        }

        details::suspend_maybe yield_value(std::span<const T> data) noexcept {
            if (data.empty()) {
                return true;
            }
            const auto [bptr, bsz] = details::decompose(buffer);
            const auto [dptr, dsz] = details::decompose(data);
            if (bsz >= dsz) [[likely]] {
                std::memcpy(bptr, dptr, dsz * sizeof(T));
                buffer = buffer.subspan(dsz);
                count += dsz;
                return true;
            }
            // try partial write
            if (bsz > 0) {
                std::memcpy(bptr, dptr, bsz * sizeof(T));
                buffer = {};
                count += bsz;
                backlog = data.subspan(bsz);
            } else {
                backlog = data;
            }
            return false;
        }

        details::suspend_maybe yield_value(const T& value) noexcept {
            return yield_value(std::span<const T>(std::addressof(value), 1));
        }

        // For null-terminated string only
        details::suspend_maybe yield_value(const T* str) noexcept
            requires details::is_char_type<T>
        {
            const T* cur = str;
            while (*cur != T()) ++cur;
            return yield_value(std::span<const T>(str, cur));
        }

    private:
        friend buffer_fill;
        std::span<T> buffer;
        std::span<const T> backlog;
        std::size_t count = 0;
    };

    bool done() const noexcept { return !handle || handle.done(); }

    std::size_t write(std::span<T> buffer) {
        if (done() || buffer.empty()) {
            return 0;
        }
        promise_type& promise = handle.promise();
        if (!promise.backlog.empty()) {
            const auto [bptr, bsz] = details::decompose(buffer);
            const auto [dptr, dsz] = details::decompose(promise.backlog);
            if (bsz < dsz) {
                std::memcpy(bptr, dptr, bsz * sizeof(T));
                promise.backlog = promise.backlog.subspan(bsz);
                return bsz;
            }
            std::memcpy(bptr, dptr, dsz * sizeof(T));
            buffer = buffer.subspan(dsz);
            promise.count += dsz;
            promise.backlog = {};
        }
        promise.buffer = buffer;
        handle.resume();
        return std::exchange(promise.count, 0);
    }

    std::size_t operator()(std::span<T> buffer) { return write(buffer); }

private:
    explicit buffer_fill(std::coroutine_handle<promise_type> h) noexcept : handle(h) {}
    std::coroutine_handle<promise_type> handle;
};

} // namespace bufill

#endif // BUFILL_HH
