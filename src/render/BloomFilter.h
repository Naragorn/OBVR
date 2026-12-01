#pragma once

#include "core/Types.h"

namespace obvr::render {

// The bloom's first pass, filtered (render/BloomFilterLogic.h says what and
// why). Installs the call-site patch at 0x007EA198 once; [Render] BloomFilter
// is read at every pass, so the hot reload switches it.
void InstallBloomFilter();

}  // namespace obvr::render
