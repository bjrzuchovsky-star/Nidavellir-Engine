#pragma once

namespace ts {
namespace tombstone {

// Steam login with the SDK stubbed or unavailable: offline continue, retired
// password gate, and a stubbed Steam identity that auto-signs in.
int run_login_smoke();

}  // namespace tombstone
}  // namespace ts
