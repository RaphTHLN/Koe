# RNNoise (Xiph.Org, BSD 3-clause, see COPYING), vendored from the v0.2 release
# tarball, which ships the pre-trained model in src/rnnoise_data.c.
# Built in its portable form (no runtime AVX2/SSE4.1 dispatch).

add_library(rnnoise STATIC
    src/denoise.c
    src/rnn.c
    src/pitch.c
    src/kiss_fft.c
    src/celt_lpc.c
    src/nnet.c
    src/nnet_default.c
    src/parse_lpcnet_weights.c
    src/rnnoise_data.c
    src/rnnoise_tables.c)

target_include_directories(rnnoise
    PUBLIC  include
    PRIVATE src)

set_target_properties(rnnoise PROPERTIES
    C_STANDARD 11
    C_STANDARD_REQUIRED ON
    POSITION_INDEPENDENT_CODE ON)

if(MSVC)
    # MSVC never defines __SSE2__: without these, vec.h falls back to the slow
    # generic code path (os_support.h there is a local stand-in, see src/).
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "AMD64|x86_64|X86|x86|i[3-6]86")
        target_compile_definitions(rnnoise PRIVATE OPUS_X86_MAY_HAVE_SSE OPUS_X86_MAY_HAVE_SSE2)
    endif()
    target_compile_definitions(rnnoise PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_options(rnnoise PRIVATE /W0)
else()
    target_compile_options(rnnoise PRIVATE -w)
    target_link_libraries(rnnoise PRIVATE m)
endif()
