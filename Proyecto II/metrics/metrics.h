#pragma once
#include <atomic>
#include <cstdint>

struct Metrics {
    std::atomic<std::uint64_t> sent{0};
};
