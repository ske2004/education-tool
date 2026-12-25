#include "tau/tau.h"

#ifdef _WIN32
// Tau includes windows.h, which defines these. They clash with input.hpp.
#undef MOD_ALT
#undef MOD_SHIFT
#endif

#ifdef _MSC_VER
// Tau can't print size_t, which is this type in 64-bit builds.
static void TAU_OVERLOAD_PRINTER(const unsigned long long i)
{
    tauPrintf("%llu", i);
}

// Tau's version uses a compound literal, which MSVC doesn't allow in C++.
#undef __TAUCHECKREQUIRE__
#define __TAUCHECKREQUIRE__(cond, failOrAbort, macroName, ...)                 \
    do                                                                         \
    {                                                                          \
        if (!(cond))                                                           \
        {                                                                      \
            tauPrintf("%s:%u: ", __FILE__, __LINE__);                          \
            tauColouredPrintf(TAU_COLOUR_BRIGHTRED_, __VA_ARGS__);             \
            printf("\n");                                                      \
            printf("The following assertion failed: \n");                      \
            tauColouredPrintf(TAU_COLOUR_BRIGHTCYAN_, "    %s( %s )\n",        \
                              #macroName, #cond);                              \
            failOrAbort;                                                       \
            if (shouldAbortTest)                                               \
            {                                                                  \
                return;                                                        \
            }                                                                  \
        }                                                                      \
    } while (0)
#endif

#include "test_id_retainer.inl"
#include "test_serial_mem.inl"
#include "test_table.inl"
#include "test_text_editing.inl"
#include "test_editor_tools.inl"
#include "test_gltf_export.inl"
#include "test_world_file.inl"

TAU_MAIN()
