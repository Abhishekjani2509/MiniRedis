# MiniRedis

A standalone C++23 RESP2 database server for Linux. Implementation is in progress.
See `instructions.md` and `MiniRedis_Complete_Technical_Design.pdf` for scope.

```sh
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

Requires GCC 13+, CMake 3.25+, Ninja and GoogleTest 1.14.0. Linux epoll is mandatory.
