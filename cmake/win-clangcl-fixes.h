// Force-included when cross-compiling with clang-cl against the Windows SDK (see the toolchain file).
// The UCRT defines NAN as (INFINITY * 0.0F), which clang does not accept in constant expressions
// (JUCE's bundled HarfBuzz has `static constexpr float INVALID = NAN;`). Use the builtins instead.
#pragma once
#include <math.h>
#undef NAN
#define NAN __builtin_nanf("")
#undef INFINITY
#define INFINITY __builtin_inff()
