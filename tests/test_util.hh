// SPDX-License-Identifier: BSL-1.0
#ifndef BUFILL_TEST_UTIL_HH
#define BUFILL_TEST_UTIL_HH

#include <iostream>
#include <sstream>
#include <string>

namespace bufill_test {

inline int& failure_count() {
    static int count = 0;
    return count;
}

inline void fail(const char* file, int line, const std::string& message) {
    std::cerr << file << ':' << line << ": " << message << '\n';
    ++failure_count();
}

inline int finish(const char* suite) {
    if (failure_count() == 0) {
        std::cout << suite << ": OK\n";
        return 0;
    }
    std::cerr << suite << ": " << failure_count() << " failure(s)\n";
    return 1;
}

} // namespace bufill_test

#define BUFILL_CHECK(condition) \
    do { \
        if (!(condition)) { \
            ::bufill_test::fail(__FILE__, __LINE__, #condition); \
        } \
    } while (false)

#define BUFILL_CHECK_EQ(actual, expected) \
    do { \
        const auto& actual_value_ = (actual); \
        const auto& expected_value_ = (expected); \
        if (!(actual_value_ == expected_value_)) { \
            std::ostringstream message_; \
            message_ << #actual << " == " << #expected \
                     << " (actual: " << actual_value_ \
                     << ", expected: " << expected_value_ << ')'; \
            ::bufill_test::fail(__FILE__, __LINE__, message_.str()); \
        } \
    } while (false)

#endif // BUFILL_TEST_UTIL_HH
