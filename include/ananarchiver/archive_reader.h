#pragma once

#include "ananarchiver/archive_entry.h"
#include "ananarchiver/archive_error.h"
#include "ananarchiver/archive_format.h"
#include "ananarchiver/archive_operations.h"
#include "ananarchiver/cancellation.h"
#include "ananarchiver/extraction.h"

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

namespace ananarchiver {

struct ArchiveInfo {
    std::filesystem::path path;
    ArchiveFormat format = ArchiveFormat::Unknown;
    std::string formatName;
    // True when encryption was identified while probing the first header.
    // Further encrypted entries can be discovered during enumeration.
    bool encrypted = false;
    bool canDelete = false; // Backend format/filter capability; revalidated before rewriting.
    bool canRename = false; // Metadata/link/encryption constraints are rechecked by the worker.
};

using EntryCallback = std::function<bool(const ArchiveEntry&)>;

class ArchiveReader {
public:
    virtual ~ArchiveReader() = default;

    // Each reader belongs to one logical operation and is not thread-safe.
    virtual Result<ArchiveInfo> open(const std::filesystem::path& file,
                                    CancellationToken cancellation = {}) = 0;

    virtual Result<ArchiveInfo> open(const std::filesystem::path& file,
                                    std::string_view password,
                                    CancellationToken cancellation = {}) {
        if (!password.empty()) {
            return std::unexpected(ArchiveError{ArchiveErrorCode::UnsupportedOperation,
                                                "Reader does not support passwords", {}, file});
        }
        return open(file, cancellation);
    }

    // Reopens the archive and streams metadata from the beginning. The callback
    // runs on the caller's thread, and its entry reference lasts only until it
    // returns. Returning false cancels enumeration. Does not retain file data.
    // Listing is not an integrity test: skipped payloads do not verify CRCs.
    virtual Result<void> enumerate(const EntryCallback& callback,
                                   CancellationToken cancellation = {}) = 0;

    virtual Result<void> extract(const ExtractionRequest&,
                                 const ProgressCallback& = {},
                                 CancellationToken = {}) {
        return std::unexpected(ArchiveError{ArchiveErrorCode::UnsupportedOperation,
                                            "Reader does not support extraction", {}, {}});
    }

    virtual Result<void> test(const ProgressCallback& = {}, CancellationToken = {},
                              ExtractionLimits = {}) {
        return std::unexpected(ArchiveError{ArchiveErrorCode::UnsupportedOperation,
                                            "Reader does not support integrity testing", {}, {}});
    }
    virtual Result<void> remove(const DeleteRequest&, const ProgressCallback& = {},
                                CancellationToken = {}) {
        return std::unexpected(ArchiveError{ArchiveErrorCode::UnsupportedOperation,
                                            "Reader does not support archive rewriting", {}, {}});
    }
    virtual Result<void> rename(const RenameRequest&, const ProgressCallback& = {},
                                CancellationToken = {}) {
        return std::unexpected(ArchiveError{ArchiveErrorCode::UnsupportedOperation,
                                            "Reader does not support archive renaming",
                                            {},
                                            {}});
    }
};

} // namespace ananarchiver
