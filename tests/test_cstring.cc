// SPDX-License-Identifier: BSL-1.0
#include "bufill.hh"
#include "test_util.hh"

#include <cstddef>
#include <span>
#include <vector>

using bufill::buffer_fill;
using namespace bufill_test;

namespace {

template<typename T>
concept accepts_pointer_yield = requires(
    typename buffer_fill<T>::promise_type& promise,
    const T* text
) {
    promise.yield_value(text);
};

static_assert(accepts_pointer_yield<char>);
static_assert(accepts_pointer_yield<wchar_t>);
static_assert(accepts_pointer_yield<char8_t>);
static_assert(accepts_pointer_yield<char16_t>);
static_assert(accepts_pointer_yield<char32_t>);
static_assert(!accepts_pointer_yield<signed char>);
static_assert(!accepts_pointer_yield<unsigned char>);
static_assert(!accepts_pointer_yield<int>);

template<typename CharT>
buffer_fill<CharT> pointer_stream(const CharT* text) {
    co_yield text;
}

buffer_fill<char> char_literals() {
    co_yield "hello";
    co_yield "";
    co_yield "world";
}

buffer_fill<char> empty_string_stream() {
    co_yield "";
}

buffer_fill<char> multiple_strings() {
    co_yield "alpha";
    co_yield "";
    co_yield "beta";
}

constexpr char embedded_nul[] = {'a', 'b', '\0', 'c', 'd', '\0'};

template<typename CharT>
void check_single_pointer_yield(const CharT* text) {
    std::size_t expected_size = 0;
    while (text[expected_size] != CharT{}) {
        ++expected_size;
    }

    auto fill = pointer_stream(text);
    BUFILL_CHECK(!fill.done());
    std::vector<CharT> out(expected_size + 3, static_cast<CharT>('#'));
    const auto written = fill.write(std::span<CharT>(out));
    BUFILL_CHECK_EQ(written, expected_size);
    for (std::size_t i = 0; i < expected_size; ++i) {
        BUFILL_CHECK(out[i] == text[i]);
    }
    for (std::size_t i = expected_size; i < out.size(); ++i) {
        BUFILL_CHECK(out[i] == static_cast<CharT>('#'));
    }
    BUFILL_CHECK(fill.done());
    BUFILL_CHECK_EQ(fill.write(std::span<CharT>(out)), std::size_t{0});
}

void all_character_types_accept_pointer_yields() {
    check_single_pointer_yield("plain");
    check_single_pointer_yield(L"wide");
    check_single_pointer_yield(u8"utf8");
    check_single_pointer_yield(u"utf16");
    check_single_pointer_yield(U"utf32");
}

void char_literal_sequence_without_terminators() {
    auto fill = char_literals();
    std::vector<char> out(14, '#');
    const auto written = fill.write(std::span<char>(out));
    BUFILL_CHECK_EQ(written, std::size_t{10});
    const char expected[] = "helloworld";
    for (std::size_t i = 0; i < 10; ++i) {
        BUFILL_CHECK_EQ(out[i], expected[i]);
    }
    for (std::size_t i = 10; i < out.size(); ++i) {
        BUFILL_CHECK_EQ(out[i], '#');
    }
    BUFILL_CHECK(fill.done());
}

void empty_string_completes_without_writing() {
    auto fill = empty_string_stream();
    BUFILL_CHECK(!fill.done());
    std::vector<char> out(4, '#');
    BUFILL_CHECK_EQ(fill.write(std::span<char>(out)), std::size_t{0});
    BUFILL_CHECK(fill.done());
    for (const char value : out) {
        BUFILL_CHECK_EQ(value, '#');
    }
}

void partial_string_writes_resume_after_backlog() {
    auto fill = multiple_strings();
    BUFILL_CHECK(!fill.done());

    std::vector<char> first(2, '#');
    BUFILL_CHECK_EQ(fill.write(std::span<char>(first)), std::size_t{2});
    BUFILL_CHECK_EQ(first[0], 'a');
    BUFILL_CHECK_EQ(first[1], 'l');
    BUFILL_CHECK(!fill.done());

    std::vector<char> second(3, '#');
    BUFILL_CHECK_EQ(fill.write(std::span<char>(second)), std::size_t{3});
    BUFILL_CHECK_EQ(second[0], 'p');
    BUFILL_CHECK_EQ(second[1], 'h');
    BUFILL_CHECK_EQ(second[2], 'a');
    BUFILL_CHECK(!fill.done());

    std::vector<char> third(10, '#');
    BUFILL_CHECK_EQ(fill.write(std::span<char>(third)), std::size_t{4});
    BUFILL_CHECK_EQ(third[0], 'b');
    BUFILL_CHECK_EQ(third[1], 'e');
    BUFILL_CHECK_EQ(third[2], 't');
    BUFILL_CHECK_EQ(third[3], 'a');
    for (std::size_t i = 4; i < third.size(); ++i) {
        BUFILL_CHECK_EQ(third[i], '#');
    }
    BUFILL_CHECK(fill.done());
}

void pointer_string_stops_at_first_nul() {
    check_single_pointer_yield(embedded_nul);
}

} // namespace

int main() {
    all_character_types_accept_pointer_yields();
    char_literal_sequence_without_terminators();
    empty_string_completes_without_writing();
    partial_string_writes_resume_after_backlog();
    pointer_string_stops_at_first_nul();
    return finish("cstring");
}
