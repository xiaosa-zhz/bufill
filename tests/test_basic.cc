// SPDX-License-Identifier: BSL-1.0
#include "bufill.hh"
#include "test_util.hh"

#include <cstddef>
#include <span>
#include <vector>

using bufill::buffer_fill;
using namespace bufill_test;

namespace {

constexpr int first_chunk[] = {1, 2, 3, 4};
constexpr int second_chunk[] = {5, 6};
constexpr int other_chunk[] = {7, 8, 9};
constexpr int empty_source[] = {10};

buffer_fill<int> chunked() {
    co_yield std::span<const int>(first_chunk);
    co_yield std::span<const int>(second_chunk);
}

buffer_fill<int> no_yields() {
    co_return;
}

buffer_fill<int> with_empty_span() {
    co_yield std::span<const int>{};
    co_yield std::span<const int>(empty_source, 0);
    co_yield std::span<const int>(other_chunk);
}

buffer_fill<int> scalar_values() {
    int first = 11;
    int second = 12;
    co_yield first;
    co_yield second;
}

void compare_prefix(const std::vector<int>& actual, const std::vector<int>& expected) {
    BUFILL_CHECK_EQ(actual.size(), expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        BUFILL_CHECK_EQ(actual[i], expected[i]);
    }
}

void writes_all_data_into_large_buffer() {
    auto fill = chunked();
    BUFILL_CHECK(!fill.done());
    std::vector<int> out(9, -1);
    const auto written = fill.write(std::span<int>(out));
    BUFILL_CHECK_EQ(written, std::size_t{6});
    compare_prefix(std::vector<int>(out.begin(), out.begin() + 6), {1, 2, 3, 4, 5, 6});
    for (std::size_t i = 6; i < out.size(); ++i) {
        BUFILL_CHECK_EQ(out[i], -1);
    }
    BUFILL_CHECK(fill.done());
    BUFILL_CHECK_EQ(fill.write(std::span<int>(out)), std::size_t{0});
    BUFILL_CHECK_EQ(out[0], 1);
}

void fills_buffer_exactly() {
    auto fill = chunked();
    std::vector<int> out(6, -1);
    BUFILL_CHECK_EQ(fill.write(std::span<int>(out)), std::size_t{6});
    compare_prefix(out, {1, 2, 3, 4, 5, 6});
    BUFILL_CHECK(fill.done());
}

void handles_partial_writes() {
    auto fill = chunked();
    BUFILL_CHECK(!fill.done());

    std::vector<int> first(3, -1);
    BUFILL_CHECK_EQ(fill.write(std::span<int>(first)), std::size_t{3});
    compare_prefix(first, {1, 2, 3});
    BUFILL_CHECK(!fill.done());

    std::vector<int> second(1, -1);
    BUFILL_CHECK_EQ(fill.write(std::span<int>(second)), std::size_t{1});
    BUFILL_CHECK_EQ(second[0], 4);
    BUFILL_CHECK(!fill.done());

    std::vector<int> third(4, -1);
    BUFILL_CHECK_EQ(fill.write(std::span<int>(third)), std::size_t{2});
    BUFILL_CHECK_EQ(third[0], 5);
    BUFILL_CHECK_EQ(third[1], 6);
    BUFILL_CHECK_EQ(third[2], -1);
    BUFILL_CHECK_EQ(third[3], -1);
    BUFILL_CHECK(fill.done());
}

void zero_length_write_does_not_start_the_coroutine() {
    auto fill = chunked();
    std::vector<int> out(6, -1);
    BUFILL_CHECK_EQ(fill.write(std::span<int>()), std::size_t{0});
    BUFILL_CHECK(!fill.done());
    for (const int value : out) {
        BUFILL_CHECK_EQ(value, -1);
    }
    BUFILL_CHECK_EQ(fill.write(std::span<int>(out)), std::size_t{6});
    compare_prefix(out, {1, 2, 3, 4, 5, 6});
    BUFILL_CHECK(fill.done());
}

void zero_length_write_does_not_drain_backlog() {
    auto fill = scalar_values();
    std::vector<int> first(1, -1);
    BUFILL_CHECK_EQ(fill.write(std::span<int>(first)), std::size_t{1});
    BUFILL_CHECK_EQ(first[0], 11);
    BUFILL_CHECK(!fill.done());

    BUFILL_CHECK_EQ(fill.write(std::span<int>()), std::size_t{0});
    BUFILL_CHECK(!fill.done());

    std::vector<int> second(1, -1);
    BUFILL_CHECK_EQ(fill.write(std::span<int>(second)), std::size_t{1});
    BUFILL_CHECK_EQ(second[0], 12);
    BUFILL_CHECK(fill.done());
}

void no_yield_coroutine_finishes_on_first_write() {
    auto fill = no_yields();
    BUFILL_CHECK(!fill.done());
    std::vector<int> out(4, -1);
    BUFILL_CHECK_EQ(fill.write(std::span<int>(out)), std::size_t{0});
    BUFILL_CHECK(fill.done());
    for (const int value : out) {
        BUFILL_CHECK_EQ(value, -1);
    }
}

void empty_span_yield_does_not_block_following_data() {
    auto fill = with_empty_span();
    std::vector<int> out(5, -1);
    BUFILL_CHECK_EQ(fill.write(std::span<int>(out)), std::size_t{3});
    compare_prefix(std::vector<int>(out.begin(), out.begin() + 3), {7, 8, 9});
    BUFILL_CHECK_EQ(out[3], -1);
    BUFILL_CHECK_EQ(out[4], -1);
    BUFILL_CHECK(fill.done());
}

void scalar_yields_can_be_drained_one_value_at_a_time() {
    auto fill = scalar_values();
    std::vector<int> first(1, -1);
    std::vector<int> second(1, -1);
    BUFILL_CHECK_EQ(fill.write(std::span<int>(first)), std::size_t{1});
    BUFILL_CHECK_EQ(first[0], 11);
    BUFILL_CHECK(!fill.done());
    BUFILL_CHECK_EQ(fill.write(std::span<int>(second)), std::size_t{1});
    BUFILL_CHECK_EQ(second[0], 12);
    BUFILL_CHECK(fill.done());
}

void call_operator_is_an_alias_for_write() {
    auto fill = chunked();
    std::vector<int> out(7, -1);
    BUFILL_CHECK_EQ(fill(std::span<int>(out)), std::size_t{6});
    compare_prefix(std::vector<int>(out.begin(), out.begin() + 6), {1, 2, 3, 4, 5, 6});
    BUFILL_CHECK_EQ(out[6], -1);
    BUFILL_CHECK(fill.done());
}

} // namespace

int main() {
    writes_all_data_into_large_buffer();
    fills_buffer_exactly();
    handles_partial_writes();
    zero_length_write_does_not_start_the_coroutine();
    zero_length_write_does_not_drain_backlog();
    no_yield_coroutine_finishes_on_first_write();
    empty_span_yield_does_not_block_following_data();
    scalar_yields_can_be_drained_one_value_at_a_time();
    call_operator_is_an_alias_for_write();
    return finish("basic");
}
