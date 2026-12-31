// SPDX-License-Identifier: BSL-1.0
#include "bufill.hh"
#include "test_util.hh"

#include <cstddef>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

using bufill::buffer_fill;
using namespace bufill_test;

namespace {

constexpr int some_data[] = {1, 2, 3};

buffer_fill<int> throws_after_one_chunk() {
    co_yield std::span<const int>(some_data);
    throw std::runtime_error("boom");
}

buffer_fill<int> throws_immediately() {
    throw std::runtime_error("immediate");
    co_return;
}

void exception_propagates_after_complete_yield() {
    auto fill = throws_after_one_chunk();
    std::vector<int> out(3, -1);
    bool caught = false;
    try {
        (void)fill.write(std::span<int>(out));
    } catch (const std::runtime_error& error) {
        caught = std::string(error.what()) == "boom";
    }
    BUFILL_CHECK(caught);
    BUFILL_CHECK(fill.done());
    BUFILL_CHECK_EQ(out[0], 1);
    BUFILL_CHECK_EQ(out[1], 2);
    BUFILL_CHECK_EQ(out[2], 3);
    BUFILL_CHECK_EQ(fill.write(std::span<int>(out)), std::size_t{0});
}

void exception_propagates_after_backlog_is_drained() {
    auto fill = throws_after_one_chunk();
    std::vector<int> first(2, -1);
    BUFILL_CHECK_EQ(fill.write(std::span<int>(first)), std::size_t{2});
    BUFILL_CHECK_EQ(first[0], 1);
    BUFILL_CHECK_EQ(first[1], 2);
    BUFILL_CHECK(!fill.done());

    std::vector<int> second(2, -1);
    bool caught = false;
    try {
        (void)fill.write(std::span<int>(second));
    } catch (const std::runtime_error& error) {
        caught = std::string(error.what()) == "boom";
    }
    BUFILL_CHECK(caught);
    BUFILL_CHECK_EQ(second[0], 3);
    BUFILL_CHECK_EQ(second[1], -1);
    BUFILL_CHECK(fill.done());
    BUFILL_CHECK_EQ(fill.write(std::span<int>(second)), std::size_t{0});
}

void exception_before_any_yield() {
    auto fill = throws_immediately();
    BUFILL_CHECK(!fill.done());
    std::vector<int> out(4, -1);
    bool caught = false;
    try {
        (void)fill.write(std::span<int>(out));
    } catch (const std::runtime_error& error) {
        caught = std::string(error.what()) == "immediate";
    }
    BUFILL_CHECK(caught);
    BUFILL_CHECK(fill.done());
    BUFILL_CHECK_EQ(fill.write(std::span<int>(out)), std::size_t{0});
    for (const int value : out) {
        BUFILL_CHECK_EQ(value, -1);
    }
}

} // namespace

int main() {
    exception_propagates_after_complete_yield();
    exception_propagates_after_backlog_is_drained();
    exception_before_any_yield();
    return finish("exceptions");
}
