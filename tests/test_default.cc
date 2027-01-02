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

static_assert(std::is_default_constructible_v<buffer_fill<int>>);

namespace {

buffer_fill<int> sequence(int base) {
    std::array<int, 3> values{base, base + 1, base + 2};
    co_yield std::span<const int>(values);
}

void default_initialized_object_is_done_and_writes_nothing() {
    buffer_fill<int> fill;
    BUFILL_CHECK(fill.done());

    std::vector<int> out(4, -1);
    BUFILL_CHECK_EQ(fill.write(std::span<int>(out)), std::size_t{0});
    BUFILL_CHECK_EQ(fill(std::span<int>(out)), std::size_t{0});
    BUFILL_CHECK(fill.done());
    for (const int value : out) {
        BUFILL_CHECK_EQ(value, -1);
    }
}

void default_initialized_object_can_receive_a_stream() {
    buffer_fill<int> target;
    auto source = sequence(10);

    target = std::move(source);
    BUFILL_CHECK(source.done());
    BUFILL_CHECK(!target.done());

    std::vector<int> out(3, -1);
    BUFILL_CHECK_EQ(target.write(std::span<int>(out)), std::size_t{3});
    BUFILL_CHECK_EQ(out[0], 10);
    BUFILL_CHECK_EQ(out[1], 11);
    BUFILL_CHECK_EQ(out[2], 12);
    BUFILL_CHECK(target.done());
}

void moving_from_default_initialized_object_stays_empty() {
    buffer_fill<int> source;
    buffer_fill<int> destination(std::move(source));
    BUFILL_CHECK(source.done());
    BUFILL_CHECK(destination.done());

    std::vector<int> out(2, -1);
    BUFILL_CHECK_EQ(destination.write(std::span<int>(out)), std::size_t{0});
    for (const int value : out) {
        BUFILL_CHECK_EQ(value, -1);
    }
}

void swap_default_object_with_active_stream() {
    buffer_fill<int> empty;
    auto active = sequence(20);

    empty.swap(active);
    BUFILL_CHECK(active.done());
    BUFILL_CHECK(!empty.done());

    std::vector<int> out(3, -1);
    BUFILL_CHECK_EQ(empty.write(std::span<int>(out)), std::size_t{3});
    BUFILL_CHECK_EQ(out[0], 20);
    BUFILL_CHECK_EQ(out[1], 21);
    BUFILL_CHECK_EQ(out[2], 22);
    BUFILL_CHECK(empty.done());
}

void move_assign_default_over_active_stream() {
    auto active = sequence(30);
    buffer_fill<int> empty;

    active = std::move(empty);
    BUFILL_CHECK(active.done());
    BUFILL_CHECK(empty.done());

    std::vector<int> out(2, -1);
    BUFILL_CHECK_EQ(active.write(std::span<int>(out)), std::size_t{0});
    for (const int value : out) {
        BUFILL_CHECK_EQ(value, -1);
    }
}

} // namespace

int main() {
    default_initialized_object_is_done_and_writes_nothing();
    default_initialized_object_can_receive_a_stream();
    moving_from_default_initialized_object_stays_empty();
    swap_default_object_with_active_stream();
    move_assign_default_over_active_stream();
    return finish("default");
}
