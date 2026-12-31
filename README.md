# What is bufill

`bufill` is a C++ header-only library that provides a coroutine-based facility for efficiently filling buffers with segmented data of trivial types. It allows for partial writes and handles backlogs automatically, making it suitable for scenarios where data needs to be written to buffers in a non-blocking manner.

# How to use

Just copy the `bufill.hh` wherever you want. It is coroutine-based so C++20 or later is required.
