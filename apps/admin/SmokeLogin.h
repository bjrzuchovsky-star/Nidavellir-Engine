#pragma once

namespace ts {
namespace tombstone {

// Steam login with a pinned smoke backend: Steam-down offline continue,
// retired password gate, and a stubbed Steam identity that auto-signs in.
// Does not call the real Steam client and never relaunches through Steam.
int run_login_smoke();

}  // namespace tombstone
}  // namespace ts
