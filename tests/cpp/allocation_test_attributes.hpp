// Test allocation hooks must remain observable and must not be folded into
// malloc/free by compiler interprocedural allocation-family diagnostics.
#pragma once
#if defined(__GNUC__) || defined(__clang__)
#define DSP_LAB_TEST_ALLOCATION_NOINLINE [[gnu::noinline]]
#else
#define DSP_LAB_TEST_ALLOCATION_NOINLINE
#endif
