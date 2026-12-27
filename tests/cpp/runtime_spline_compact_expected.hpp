#pragma once
#include <cstdint>
static constexpr std::uint32_t expected_float[8][3] = {
    {0x40800000ULL, 0x3fc00000ULL, 0x3e800000ULL},
    {0x40700000ULL, 0x3fcccccdULL, 0x3e888889ULL},
    {0x406eeeefULL, 0x3fcdb6dbULL, 0x3e892492ULL},
    {0x406edb6eULL, 0x3fcdc7a8ULL, 0x3e892fc5ULL},
    {0x406eda07ULL, 0x3fcdc8ddULL, 0x3e893093ULL},
    {0x406ed9eeULL, 0x3fcdc8f2ULL, 0x3e8930a2ULL},
    {0x406ed9ecULL, 0x3fcdc8f4ULL, 0x3e8930a3ULL},
    {0x406ed9ecULL, 0x3fcdc8f4ULL, 0x3e8930a3ULL},
};
static constexpr unsigned tail_float = 7;
static constexpr std::uint64_t expected_double[16][3] = {
    {0x4010000000000000ULL, 0x3ff8000000000000ULL, 0x3fd0000000000000ULL},
    {0x400e000000000000ULL, 0x3ff999999999999aULL, 0x3fd1111111111111ULL},
    {0x400ddddddddddddeULL, 0x3ff9b6db6db6db6eULL, 0x3fd1249249249249ULL},
    {0x400ddb6db6db6db7ULL, 0x3ff9b8f4f9e02732ULL, 0x3fd125f8a6956f77ULL},
    {0x400ddb40eb2d5211ULL, 0x3ff9b91b91b91b92ULL, 0x3fd1261261261261ULL},
    {0x400ddb3db3db3db4ULL, 0x3ff9b91e571017ebULL, 0x3fd126143a0aba9dULL},
    {0x400ddb3d78bea8acULL, 0x3ff9b91e89fdbce4ULL, 0x3fd126145bfe7dedULL},
    {0x400ddb3d74803042ULL, 0x3ff9b91e8da5cc71ULL, 0x3fd126145e6e884bULL},
    {0x400ddb3d74322ef7ULL, 0x3ff9b91e8de90136ULL, 0x3fd126145e9b5624ULL},
    {0x400ddb3d742c953cULL, 0x3ff9b91e8dedd475ULL, 0x3fd126145e9e8da3ULL},
    {0x400ddb3d742c2e4cULL, 0x3ff9b91e8dee2d25ULL, 0x3fd126145e9ec8c3ULL},
    {0x400ddb3d742c26e8ULL, 0x3ff9b91e8dee3383ULL, 0x3fd126145e9ecd02ULL},
    {0x400ddb3d742c2660ULL, 0x3ff9b91e8dee33f8ULL, 0x3fd126145e9ecd50ULL},
    {0x400ddb3d742c2656ULL, 0x3ff9b91e8dee3401ULL, 0x3fd126145e9ecd56ULL},
    {0x400ddb3d742c2655ULL, 0x3ff9b91e8dee3401ULL, 0x3fd126145e9ecd56ULL},
    {0x400ddb3d742c2655ULL, 0x3ff9b91e8dee3401ULL, 0x3fd126145e9ecd56ULL},
};
static constexpr unsigned tail_double = 15;
