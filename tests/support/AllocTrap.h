#pragma once
// Counts heap allocations made through global operator new while a trap is armed (test-only).
#include <atomic>

namespace perde::test {
/** Allocations seen while armed. */
long allocationsWhileArmed();
/** Arms (true) or disarms (false) the counter and clears it when arming. */
void armAllocTrap(bool on);
} // namespace perde::test
