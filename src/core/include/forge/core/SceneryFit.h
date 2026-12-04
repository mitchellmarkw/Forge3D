// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "forge/core/Document.h"
#include "forge/core/PrintSplit.h"

namespace forge {

// Where a scenery shape would rather be cut to fit the printer (slice 142): a building's,
// fairy house's or wall's doors, windows, slits and gateways kept whole (each a stretch along
// X and Y not to cut across, with a little room round it); terrain cut evenly, as tiles. No
// hints for anything else.
FitHints sceneryFitHints(const Document& doc, ObjectId id);

}  // namespace forge
