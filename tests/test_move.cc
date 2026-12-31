// SPDX-License-Identifier: BSL-1.0
#include "bufill.hh"
#include "test_util.hh"

#include <array>
#include <cstddef>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

using bufill::buffer_fill;
using namespace bufill_test;

static_assert(!std::is_copy_constructible_v<buffer_fill<int>>);
static_assert(!std::is_copy_assignable_v<buffer_fill<int>>);
static_assert(std::is_nothrow_move_constructible_v<buffer_fill<int>>);
static_assert(std::is_nothrow_move_assignable_v<buffer_fill<int>>);
static_assert(std::is_nothrow_swappable_v<buffer_fill<int>>);

namespace {

buffer_fill<int> sequence(int base) {
    std::array<int, 3> values{base, base + 1, base + 2};
    co_yield std::span<const int>(values);
}

void move_constructor_preserves_partial_state() {
    auto source = sequence(10);
    std::vector<int> first(1, -1);
    BUFILL_CHECK_EQ(source.write(std::span<int>(first)), std::size_t{1});
    BUFILL_CHECK_EQ(first[0], 10);
    BUFILL_CHECK(!source.done());

    buffer_fill<int> destination(std::move(source));
    BUFILL_CHECK(source.done());
    BUFILL_CHECK_EQ(source.write(std::span<int>(first)), std::size_t{0});
    BUFILL_CHECK_EQ(first[0], 10);

    std::vector<int> rest(2, -1);
    BUFILL_CHECK_EQ(destination.write(std::span<int>(rest)), std::size_t{2});
    BUFILL_CHECK_EQ(rest[0], 11);
    BUFILL_CHECK_EQ(rest[1], 12);
    BUFILL_CHECK(destination.done());
}

void move_assignment_replaces_existing_stream() {
    auto source = sequence(20);
    auto destination = sequence(100);
    std::vector<int> source_first(1, -1);
    std::vector<int> destination_first(1, -1);

    BUFILL_CHECK_EQ(source.write(std::span<int>(source_first)), std::size_t{1});
    BUFILL_CHECK_EQ(source_first[0], 20);
    BUFILL_CHECK_EQ(destination.write(std::span<int>(destination_first)), std::size_t{1});
    BUFILL_CHECK_EQ(destination_first[0], 100);

    destination = std::move(source);
    BUFILL_CHECK(source.done());
    BUFILL_CHECK_EQ(source.write(std::span<int>(source_first)), std::size_t{0});

    std::vector<int> rest(2, -1);
    BUFILL_CHECK_EQ(destination.write(std::span<int>(rest)), std::size_t{2});
    BUFILL_CHECK_EQ(rest[0], 21);
    BUFILL_CHECK_EQ(rest[1], 22);
    BUFILL_CHECK(destination.done());
}

void self_move_assignment_keeps_stream_alive() {
    auto fill = sequence(60);
    std::vector<int> first(1, -1);
    BUFILL_CHECK_EQ(fill.write(std::span<int>(first)), std::size_t{1});
    BUFILL_CHECK_EQ(first[0], 60);
    BUFILL_CHECK(!fill.done());

    buffer_fill<int>* alias = &fill;
    fill = std::move(*alias);
    BUFILL_CHECK(!fill.done());

    std::vector<int> rest(2, -1);
    BUFILL_CHECK_EQ(fill.write(std::span<int>(rest)), std::size_t{2});
    BUFILL_CHECK_EQ(rest[0], 61);
    BUFILL_CHECK_EQ(rest[1], 62);
    BUFILL_CHECK(fill.done());
}

void member_swap_exchanges_streams() {
    auto first = sequence(20);
    auto second = sequence(30);
    std::vector<int> first_part(1, -1);
    std::vector<int> second_part(1, -1);

    BUFILL_CHECK_EQ(first.write(std::span<int>(first_part)), std::size_t{1});
    BUFILL_CHECK_EQ(first_part[0], 20);
    BUFILL_CHECK_EQ(second.write(std::span<int>(second_part)), std::size_t{1});
    BUFILL_CHECK_EQ(second_part[0], 30);

    first.swap(second);

    std::vector<int> first_rest(2, -1);
    std::vector<int> second_rest(2, -1);
    BUFILL_CHECK_EQ(first.write(std::span<int>(first_rest)), std::size_t{2});
    BUFILL_CHECK_EQ(first_rest[0], 31);
    BUFILL_CHECK_EQ(first_rest[1], 32);
    BUFILL_CHECK(first.done());
    BUFILL_CHECK_EQ(second.write(std::span<int>(second_rest)), std::size_t{2});
    BUFILL_CHECK_EQ(second_rest[0], 21);
    BUFILL_CHECK_EQ(second_rest[1], 22);
    BUFILL_CHECK(second.done());
}

void adl_swap_exchanges_streams() {
    auto first = sequence(1);
    auto second = sequence(10);
    std::vector<int> first_part(1, -1);
    std::vector<int> second_part(1, -1);

    BUFILL_CHECK_EQ(first.write(std::span<int>(first_part)), std::size_t{1});
    BUFILL_CHECK_EQ(first_part[0], 1);
    BUFILL_CHECK_EQ(second.write(std::span<int>(second_part)), std::size_t{1});
    BUFILL_CHECK_EQ(second_part[0], 10);

    using std::swap;
    swap(first, second);

    std::vector<int> first_rest(2, -1);
    std::vector<int> second_rest(2, -1);
    BUFILL_CHECK_EQ(first.write(std::span<int>(first_rest)), std::size_t{2});
    BUFILL_CHECK_EQ(first_rest[0], 11);
    BUFILL_CHECK_EQ(first_rest[1], 12);
    BUFILL_CHECK(first.done());
    BUFILL_CHECK_EQ(second.write(std::span<int>(second_rest)), std::size_t{2});
    BUFILL_CHECK_EQ(second_rest[0], 2);
    BUFILL_CHECK_EQ(second_rest[1], 3);
    BUFILL_CHECK(second.done());
}

void std_swap_uses_move_operations() {
    auto first = sequence(40);
    auto second = sequence(50);
    std::swap(first, second);

    std::vector<int> first_out(3, -1);
    std::vector<int> second_out(3, -1);
    BUFILL_CHECK_EQ(first.write(std::span<int>(first_out)), std::size_t{3});
    BUFILL_CHECK_EQ(second.write(std::span<int>(second_out)), std::size_t{3});
    for (int i = 0; i < 3; ++i) {
        BUFILL_CHECK_EQ(first_out[i], 50 + i);
        BUFILL_CHECK_EQ(second_out[i], 40 + i);
    }
    BUFILL_CHECK(first.done());
    BUFILL_CHECK(second.done());
}

void destruction_is_safe_in_all_states() {
    {
        auto fill = sequence(0);
        BUFILL_CHECK(!fill.done());
    }
    {
        auto fill = sequence(0);
        std::vector<int> out(1, -1);
        BUFILL_CHECK_EQ(fill.write(std::span<int>(out)), std::size_t{1});
        BUFILL_CHECK(!fill.done());
    }
    {
        auto fill = sequence(0);
        auto moved = std::move(fill);
        BUFILL_CHECK(!moved.done());
    }
    {
        auto fill = sequence(0);
        std::vector<int> out(1, -1);
        BUFILL_CHECK_EQ(fill.write(std::span<int>(out)), std::size_t{1});
        auto moved = std::move(fill);
        BUFILL_CHECK(!moved.done());
    }
}

} // namespace

int main() {
    move_constructor_preserves_partial_state();
    move_assignment_replaces_existing_stream();
    self_move_assignment_keeps_stream_alive();
    member_swap_exchanges_streams();
    adl_swap_exchanges_streams();
    std_swap_uses_move_operations();
    destruction_is_safe_in_all_states();
    return finish("move");
}
