#pragma once
#include "Base.h"
#include "Log.h"

#include <cstdlib>

namespace Bamboo {

#define BAMBOO_ASSERT(check, ...)                                                              \
    do                                                                                         \
    {                                                                                          \
        if (!(check))                                                                          \
        {                                                                                      \
            BAMBOO_CORE_ERROR("Assertion Failed: {0} {1}", BAMBOO_STRINGIFY_MACRO(check), check); \
            BAMBOO_CORE_ERROR(__VA_ARGS__);                                                    \
            std::abort();                                                                      \
        }                                                                                      \
    } while (false)

}
