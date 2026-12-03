// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace forge {

// A corner of a drawn outline (slice 137), real mm.
struct OutlinePoint {
    double x = 0.0, y = 0.0;
    // How far the wall from this corner to the next bows out from straight at its middle, as a
    // fraction of half its length: 0 straight, 1 a half circle; negative bows in.
    double bulge = 0.0;
    bool operator==(const OutlinePoint&) const = default;
};

}  // namespace forge
