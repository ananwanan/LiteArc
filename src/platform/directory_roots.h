#pragma once
#include <ananarchiver/application/directory_service.h>
namespace ananarchiver::platform {
// Logical roots only; does not stat or recursively enumerate disks.
Result<std::vector<application::DirectoryEntry>> directoryRoots();
} // namespace ananarchiver::platform
