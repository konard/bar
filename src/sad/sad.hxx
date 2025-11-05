#pragma once

#if HAVE_INDICATORS
#include "progress.hxx"
#endif

namespace bar::have {
#if HAVE_INDICATORS
constexpr bool indicators = true;
#else
constexpr bool indicators = false;
#endif
}  // namespace bar::have
