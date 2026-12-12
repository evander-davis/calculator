// Reuse the SDK's interrupt-safe DCP sequences under private names. Only the
// arithmetic and sqrt sections referenced by dcp_math.cpp survive --gc-sections.
// The SDK implementation must not become the public __wrap_* entry points:
// those are guarded by dcp_math.cpp before the hardware can flush subnormals.
#include "pico.h"
#undef WRAPPER_FUNC_NAME
#define WRAPPER_FUNC_NAME(x) calc_dcp_##x
#include "double_aeabi_dcp.S"
