// SPDX-License-Identifier: BSL-1.0
#include "bufill.hh"
#include "test_util.hh"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <numeric>
#include <random>
#include <span>
#include <vector>

using bufill::buffer_fill;
using namespace bufill_test;

namespace {

constexpr int kSentinel = std::numeric_limits<int>::min();

constexpr int chunk_a[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
constexpr int chunk_b[] = {10, 11, 12, 13, 14, 15, 16, 17, 18, 19};
constexpr int chunk_c[] = {20};

constexpr int exact_first[] = {21, 22, 23, 24, 25};
constexpr int exact_second[] = {26, 27};

buffer_fill<int> split_stream() {
    co_yield std::span<const int>(chunk_a);
    co_yield std::span<const int>(chunk_b);
    co_yield std::span<const int>(chunk_c);
}

buffer_fill<int> exact_stream() {
    co_yield std::span<const int>(exact_first);
    co_yield std::span<const int>(exact_second);
}

buffer_fill<int> chunked_data(std::vector<int> data, std::vector<std::size_t> chunks) {
    std::size_t offset = 0;
    for (const std::size_t chunk : chunks) {
        if (offset >= data.size()) {
            break;
        }
        const std::size_t count = std::min(chunk, data.size() - offset);
        if (count > 0) {
            co_yield std::span<const int>(data.data() + offset, count);
        }
        offset += count;
    }
}

buffer_fill<int> one_chunk(std::vector<int> data) {
    if (!data.empty()) {
        co_yield std::span<const int>(data);
    }
}

void drains_backlog_and_continues_with_later_yields() {
    auto fill = split_stream();
    BUFILL_CHECK(!fill.done());

    std::vector<int> first(4, -1);
    BUFILL_CHECK_EQ(fill.write(std::span<int>(first)), std::size_t{4});
    for (int i = 0; i < 4; ++i) {
        BUFILL_CHECK_EQ(first[i], i);
    }
    BUFILL_CHECK(!fill.done());

    std::vector<int> second(5, -1);
    BUFILL_CHECK_EQ(fill.write(std::span<int>(second)), std::size_t{5});
    for (int i = 0; i < 5; ++i) {
        BUFILL_CHECK_EQ(second[i], 4 + i);
    }
    BUFILL_CHECK(!fill.done());

    std::vector<int> third(2, -1);
    BUFILL_CHECK_EQ(fill.write(std::span<int>(third)), std::size_t{2});
    BUFILL_CHECK_EQ(third[0], 9);
    BUFILL_CHECK_EQ(third[1], 10);
    BUFILL_CHECK(!fill.done());

    std::vector<int> fourth(20, -1);
    BUFILL_CHECK_EQ(fill.write(std::span<int>(fourth)), std::size_t{10});
    for (int i = 0; i < 9; ++i) {
        BUFILL_CHECK_EQ(fourth[i], 11 + i);
    }
    BUFILL_CHECK_EQ(fourth[9], 20);
    for (std::size_t i = 10; i < fourth.size(); ++i) {
        BUFILL_CHECK_EQ(fourth[i], -1);
    }
    BUFILL_CHECK(fill.done());

    BUFILL_CHECK_EQ(fill.write(std::span<int>(fourth)), std::size_t{0});
    BUFILL_CHECK_EQ(fourth[0], 11);
}

void backlog_exactly_filling_buffer_resumes_into_next_yield() {
    auto fill = exact_stream();

    std::vector<int> first(3, -1);
    BUFILL_CHECK_EQ(fill.write(std::span<int>(first)), std::size_t{3});
    BUFILL_CHECK_EQ(first[0], 21);
    BUFILL_CHECK_EQ(first[1], 22);
    BUFILL_CHECK_EQ(first[2], 23);
    BUFILL_CHECK(!fill.done());

    std::vector<int> second(2, -1);
    BUFILL_CHECK_EQ(fill.write(std::span<int>(second)), std::size_t{2});
    BUFILL_CHECK_EQ(second[0], 24);
    BUFILL_CHECK_EQ(second[1], 25);
    BUFILL_CHECK(!fill.done());

    std::vector<int> third(2, -1);
    BUFILL_CHECK_EQ(fill.write(std::span<int>(third)), std::size_t{2});
    BUFILL_CHECK_EQ(third[0], 26);
    BUFILL_CHECK_EQ(third[1], 27);
    BUFILL_CHECK(fill.done());
}

void randomized_write_sizes() {
    std::mt19937 rng(0xB0F111u);
    for (int round = 0; round < 200; ++round) {
        const std::size_t input_size = rng() % 60;
        std::vector<int> input(input_size);
        std::iota(input.begin(), input.end(), 0);

        const std::size_t chunk_count = 1 + rng() % 10;
        std::vector<std::size_t> chunks(chunk_count);
        std::size_t total_chunks = 0;
        for (std::size_t& chunk : chunks) {
            chunk = rng() % 15;
            total_chunks += chunk;
        }

        const std::size_t expected_size = std::min(total_chunks, input_size);
        const std::vector<int> expected(
            input.begin(),
            input.begin() + static_cast<std::ptrdiff_t>(expected_size)
        );

        auto fill = chunked_data(input, chunks);
        std::vector<int> produced;
        produced.reserve(expected_size);
        int steps = 0;
        while (!fill.done() && steps < 10000) {
            ++steps;
            const std::size_t capacity =
                (steps % 4 == 0) ? (1 + rng() % 23) : (rng() % 24);
            std::vector<int> out(capacity, kSentinel);
            const std::size_t written = fill.write(std::span<int>(out));
            BUFILL_CHECK(written <= capacity);
            for (std::size_t i = 0; i < written; ++i) {
                const std::size_t position = produced.size() + i;
                BUFILL_CHECK(position < expected.size());
                if (position < expected.size()) {
                    BUFILL_CHECK_EQ(out[i], expected[position]);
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
        BUFILL_CHECK_EQ(produced.size(), expected.size());
        BUFILL_CHECK(produced == expected);

        std::vector<int> tail(3, kSentinel);
        BUFILL_CHECK_EQ(fill.write(std::span<int>(tail)), std::size_t{0});
        for (const int value : tail) {
            BUFILL_CHECK_EQ(value, kSentinel);
        }
    }
}

void large_stream_through_small_buffers() {
    std::vector<int> input(1024);
    std::iota(input.begin(), input.end(), 0);
    auto fill = one_chunk(input);
    std::vector<int> produced;
    produced.reserve(input.size());
    constexpr std::size_t kCapacity = 37;
    int steps = 0;
    while (!fill.done() && steps < 1000) {
        ++steps;
        std::vector<int> out(kCapacity, kSentinel);
        const std::size_t written = fill.write(std::span<int>(out));
        BUFILL_CHECK(written <= kCapacity);
        for (std::size_t i = 0; i < written; ++i) {
            const std::size_t position = produced.size() + i;
            BUFILL_CHECK(position < input.size());
            if (position < input.size()) {
                BUFILL_CHECK_EQ(out[i], input[position]);
            }
        }
        for (std::size_t i = written; i < kCapacity; ++i) {
            BUFILL_CHECK_EQ(out[i], kSentinel);
        }
        produced.insert(
            produced.end(),
            out.begin(),
            out.begin() + static_cast<std::ptrdiff_t>(written)
        );
    }
    BUFILL_CHECK(fill.done());
    BUFILL_CHECK(produced == input);
}

} // namespace

int main() {
    drains_backlog_and_continues_with_later_yields();
    backlog_exactly_filling_buffer_resumes_into_next_yield();
    randomized_write_sizes();
    large_stream_through_small_buffers();
    return finish("backlog");
}
