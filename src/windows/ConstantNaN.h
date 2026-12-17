/*
    Included before every line of HarfBuzz when it is built with clang-cl
    (CMakeLists.txt). The Windows SDK's math.h defines NAN as
    ((float)(INFINITY * 0.0F)), which Clang won't accept as a constant, and
    HarfBuzz uses NAN in a constexpr (hb-ot-layout-common.hh). Clang's own
    built-in NaN is a constant. math.h's include guard keeps it from defining
    NAN again later.
*/
#ifndef QUORUM_CONSTANT_NAN_H
#define QUORUM_CONSTANT_NAN_H

#include <math.h>

#undef NAN
#define NAN __builtin_nanf("")

#endif
