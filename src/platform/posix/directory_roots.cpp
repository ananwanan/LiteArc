#include "../directory_roots.h"
namespace ananarchiver::platform {
Result<std::vector<application::DirectoryEntry>> directoryRoots() {
    application::DirectoryEntry root;
    root.path = "/";
    root.name = "/";
    root.directory = true;
    return std::vector<application::DirectoryEntry>{std::move(root)};
}
} // namespace ananarchiver::platform
