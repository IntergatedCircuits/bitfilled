#include "bitfilled/version.hpp"

// the project() version of CMakeLists.txt, defined by test/CMakeLists.txt
static_assert(BITFILLED_VERSION_MAJOR == BITFILLED_PROJECT_VERSION_MAJOR);
static_assert(BITFILLED_VERSION_MINOR == BITFILLED_PROJECT_VERSION_MINOR);
static_assert(BITFILLED_VERSION_PATCH == BITFILLED_PROJECT_VERSION_PATCH);

#if BITFILLED_VERSION < 100
#error "BITFILLED_VERSION must be usable in preprocessor conditions"
#endif
