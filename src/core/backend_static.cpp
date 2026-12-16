// Phase 2 seam: direct static embedding of the zpaqfranz engine behind the
// same IArchiveBackend interface, with zero subprocess, zero DLL and zero
// JSON parsing. The UI already talks only to IArchiveBackend, so swapping the
// factory in app.cpp is the only change needed.
//
// Phase 1 skeleton: intentionally not implemented. CreateStaticBackend returns
// nullptr and the application keeps using CreateExeBackend().
#include "core/archive_backend.h"

namespace catpaq {

std::unique_ptr<IArchiveBackend> CreateStaticBackend() {
    // Phase 2: return std::unique_ptr<IArchiveBackend>(new BackendStatic());
    return nullptr;
}

} // namespace catpaq
