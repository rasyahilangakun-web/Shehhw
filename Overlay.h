#pragma once
#include <string>
#include <vector>

#include "Snapshot.h"

namespace overlay {
// Installs the eglSwapBuffers hook. Returns false if it could not be installed.
bool install(const FrameStore* store, std::vector<std::string> missingConfig);
}
