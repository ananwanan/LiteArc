#pragma once
#include <archive.h>
#include <archive_entry.h>
#include <memory>

namespace ananarchiver::writer_detail {

struct WriterDeleter {
    void operator()(archive* value) const noexcept {
        if (value != nullptr) {
            // Failure/cancellation must discard codec state, not implicitly
            // finalize an unfinished archive or replay a large 7z spool.
            archive_write_fail(value);
            archive_write_free(value);
        }
    }
};
struct EntryDeleter {
    void operator()(archive_entry* value) const noexcept {
        if (value != nullptr)
            archive_entry_free(value);
    }
};
using WriterHandle = std::unique_ptr<archive, WriterDeleter>;
using EntryHandle = std::unique_ptr<archive_entry, EntryDeleter>;

} // namespace ananarchiver::writer_detail
