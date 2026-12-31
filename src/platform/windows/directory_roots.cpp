#include "../directory_roots.h"
#include <ananarchiver/unicode.h>
#include <windows.h>
namespace ananarchiver::platform {
Result<std::vector<application::DirectoryEntry>> directoryRoots() {
    const auto mask = GetLogicalDrives();
    if (!mask)
        return std::unexpected(ArchiveError{ArchiveErrorCode::IoError,
                                            "Unable to enumerate logical drives",
                                            std::to_string(GetLastError()),
                                            {}});
    std::vector<application::DirectoryEntry> result;
    for (unsigned i = 0; i < 26; ++i) {
        if (!(mask & (1u << i)))
            continue;
        std::wstring root{static_cast<wchar_t>(L'A' + i), L':', L'\\'};
        application::DirectoryEntry entry;
        entry.path = root;
        entry.name = pathToUtf8(entry.path);
        entry.directory = true;
        result.push_back(std::move(entry));
    }
    return result;
}
} // namespace ananarchiver::platform
