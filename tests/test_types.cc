// SPDX-License-Identifier: BSL-1.0
#include "bufill.hh"
#include "test_util.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <type_traits>
#include <vector>

using bufill::buffer_fill;
using namespace bufill_test;

namespace {

constexpr int kSentinel = std::numeric_limits<int>::min();

struct point {
    int x;
    int y;
    int z;
};

static_assert(std::is_trivially_copyable_v<point>);
static_assert(std::is_trivially_copy_assignable_v<point>);
static_assert(std::is_trivially_destructible_v<point>);

buffer_fill<point> points() {
    std::array<point, 3> data{
        point{1, 2, 3},
        point{4, 5, 6},
        point{7, 8, 9},
    };
    co_yield std::span<const point>(data);
}

buffer_fill<std::uint8_t> byte_stream() {
    std::array<std::uint8_t, 256> data{};
    for (std::size_t i = 0; i < data.size(); ++i) {
        data[i] = static_cast<std::uint8_t>(i);
    }
    co_yield std::span<const std::uint8_t>(data);
}

buffer_fill<int> integer_range(int count) {
    for (int value = 0; value < count; ++value) {
        co_yield value;
    }
}

buffer_fill<int> offset_range(int first, int count) {
    for (int i = 0; i < count; ++i) {
        co_yield first + i;
    }
}

void non_scalar_trivially_copyable_value_type() {
    auto fill = points();
    const point sentinel{kSentinel, kSentinel, kSentinel};

    std::array<point, 2> first{};
    first.fill(sentinel);
    BUFILL_CHECK_EQ(fill.write(std::span<point>(first)), std::size_t{2});
    BUFILL_CHECK_EQ(first[0].x, 1);
    BUFILL_CHECK_EQ(first[0].y, 2);
    BUFILL_CHECK_EQ(first[0].z, 3);
    BUFILL_CHECK_EQ(first[1].x, 4);
    BUFILL_CHECK_EQ(first[1].y, 5);
    BUFILL_CHECK_EQ(first[1].z, 6);
    BUFILL_CHECK(!fill.done());

    std::array<point, 2> second{};
    second.fill(sentinel);
    BUFILL_CHECK_EQ(fill.write(std::span<point>(second)), std::size_t{1});
    BUFILL_CHECK_EQ(second[0].x, 7);
    BUFILL_CHECK_EQ(second[0].y, 8);
    BUFILL_CHECK_EQ(second[0].z, 9);
    BUFILL_CHECK_EQ(second[1].x, kSentinel);
    BUFILL_CHECK_EQ(second[1].y, kSentinel);
    BUFILL_CHECK_EQ(second[1].z, kSentinel);
    BUFILL_CHECK(fill.done());
}

void byte_stream_is_split_across_writes() {
    auto fill = byte_stream();
    std::vector<std::uint8_t> out1(100, 0xFF);
    std::vector<std::uint8_t> out2(100, 0xFF);
    std::vector<std::uint8_t> out3(100, 0xFF);

    BUFILL_CHECK_EQ(fill.write(std::span<std::uint8_t>(out1)), std::size_t{100});
    BUFILL_CHECK(!fill.done());
    BUFILL_CHECK_EQ(fill.write(std::span<std::uint8_t>(out2)), std::size_t{100});
    BUFILL_CHECK(!fill.done());
    BUFILL_CHECK_EQ(fill.write(std::span<std::uint8_t>(out3)), std::size_t{56});
    BUFILL_CHECK(fill.done());

    for (std::size_t i = 0; i < 100; ++i) {
        BUFILL_CHECK_EQ(out1[i], static_cast<std::uint8_t>(i));
        BUFILL_CHECK_EQ(out2[i], static_cast<std::uint8_t>(100 + i));
    }
    for (std::size_t i = 0; i < 56; ++i) {
        BUFILL_CHECK_EQ(out3[i], static_cast<std::uint8_t>(200 + i));
    }
    for (std::size_t i = 56; i < out3.size(); ++i) {
        BUFILL_CHECK_EQ(out3[i], 0xFF);
    }
}

void repeated_scalar_yields_with_varying_buffers() {
    auto fill = integer_range(50);
    constexpr std::size_t capacities[] = {1, 2, 1, 5, 3, 8, 0, 4};
    std::vector<int> produced;
    std::size_t calls = 0;
    while (!fill.done() && calls < 1000) {
        const std::size_t capacity = capacities[calls % 8];
        ++calls;
        std::vector<int> out(capacity, kSentinel);
        const std::size_t written = fill.write(std::span<int>(out));
        BUFILL_CHECK(written <= capacity);
        for (std::size_t i = 0; i < written; ++i) {
            const std::size_t position = produced.size() + i;
            BUFILL_CHECK(position < 50);
            if (position < 50) {
                BUFILL_CHECK_EQ(out[i], static_cast<int>(position));
            }
        }
        for (std::size_t i = written; i < capacity; ++i) {
            BUFILL_CHECK_EQ(out[i], kSentinel);
        }
        produced.insert(
            produced.end(),
            out.begin(),
            out.begin() + static_cast<std::ptrdiff_t>(written)
        );
    }
    BUFILL_CHECK(fill.done());
    BUFILL_CHECK_EQ(produced.size(), std::size_t{50});
    for (int i = 0; i < 50; ++i) {
        BUFILL_CHECK_EQ(produced[static_cast<std::size_t>(i)], i);
    }
}

void interleaved_streams_keep_independent_state() {
    auto first = offset_range(0, 5);
    auto second = offset_range(100, 5);

    std::vector<int> first_out(2, kSentinel);
    BUFILL_CHECK_EQ(first.write(std::span<int>(first_out)), std::size_t{2});
    BUFILL_CHECK_EQ(first_out[0], 0);
    BUFILL_CHECK_EQ(first_out[1], 1);
    BUFILL_CHECK(!first.done());

    std::vector<int> second_out(3, kSentinel);
    BUFILL_CHECK_EQ(second.write(std::span<int>(second_out)), std::size_t{3});
    BUFILL_CHECK_EQ(second_out[0], 100);
    BUFILL_CHECK_EQ(second_out[1], 101);
    BUFILL_CHECK_EQ(second_out[2], 102);
    BUFILL_CHECK(!second.done());

    std::vector<int> first_rest(10, kSentinel);
    BUFILL_CHECK_EQ(first.write(std::span<int>(first_rest)), std::size_t{3});
    BUFILL_CHECK_EQ(first_rest[0], 2);
    BUFILL_CHECK_EQ(first_rest[1], 3);
    BUFILL_CHECK_EQ(first_rest[2], 4);
    BUFILL_CHECK_EQ(first_rest[3], kSentinel);
    BUFILL_CHECK(first.done());

    std::vector<int> second_rest(10, kSentinel);
    BUFILL_CHECK_EQ(second.write(std::span<int>(second_rest)), std::size_t{2});
    BUFILL_CHECK_EQ(second_rest[0], 103);
    BUFILL_CHECK_EQ(second_rest[1], 104);
    BUFILL_CHECK_EQ(second_rest[2], kSentinel);
    BUFILL_CHECK(second.done());
}

} // namespace

int main() {
    non_scalar_trivially_copyable_value_type();
    byte_stream_is_split_across_writes();
    repeated_scalar_yields_with_varying_buffers();
    interleaved_streams_keep_independent_state();
    return finish("types");
}
