/* Minimal stand-in for the Opus os_support.h, which the RNNoise v0.2 release
   tarball does not ship although vec.h (generic path) and vec_neon.h include it.
   Needed on ARM (e.g. Apple Silicon) and on compilers that define neither
   __SSE2__ nor __AVX__. Not part of the upstream release. */

#ifndef OS_SUPPORT_H
#define OS_SUPPORT_H

#include "common.h"

#ifndef OPUS_INLINE
#define OPUS_INLINE inline
#endif

#define OPUS_COPY(dst, src, n)  RNN_COPY(dst, src, n)
#define OPUS_MOVE(dst, src, n)  RNN_MOVE(dst, src, n)
#define OPUS_CLEAR(dst, n)      RNN_CLEAR(dst, n)

#endif
