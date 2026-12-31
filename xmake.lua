-- SPDX-License-Identifier: BSL-1.0
add_rules("mode.debug", "mode.release", "mode.releasedbg")
set_languages("c++20")

target("bufill")
    set_kind("headeronly")
    add_includedirs("include")
    for _, testfile in ipairs(os.files("tests/test_*.cc")) do
        add_tests(path.basename(testfile), {
            files = testfile,
            kind = "binary",
        })
    end
