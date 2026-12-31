#pragma once

#include "engine.h"
#include "results.h"
#include <algorithm>
#include <ananarchiver/password.h>
#include <new>
#include <string_view>

namespace ananarchiver::c_api {

// Internal validation and exception boundary shared by the ABI entry points.
struct BoundaryFailure {
    aa_status status;
    ArchiveError error;
};

[[noreturn]] void invalid(const char* message);

template <class F> aa_status boundary(const aa_error** error, F&& operation) noexcept {
    if (error)
        *error = nullptr;
    try {
        return operation();
    } catch (const BoundaryFailure& failure) {
        try {
            if (error)
                *error = new ErrorResult(failure.error);
        } catch (...) {
            // The numeric status remains authoritative if diagnostics cannot
            // be allocated. No exception, including bad_alloc, crosses C ABI.
        }
        return failure.status;
    } catch (const std::filesystem::filesystem_error& failure) {
        try {
            if (error)
                *error = new ErrorResult({ArchiveErrorCode::IoError,
                                          "Private export filesystem operation failed",
                                          failure.code().message(), failure.path1()});
        } catch (...) { /* Numeric status remains authoritative on allocation failure. */
        }
        return AA_ARCHIVE_ERROR;
    } catch (const std::bad_alloc&) {
        return AA_RESOURCE_LIMIT;
    } catch (...) {
        return AA_INTERNAL_ERROR;
    }
}

template <class T> void requestSize(const T* request) {
    if (!request || request->struct_size < sizeof(T))
        invalid("Missing request or unsupported structure size");
}

std::string_view textInput(aa_string text);
std::filesystem::path pathInput(aa_string text);

template <class T> void arrayInput(const T* data, uint64_t count) {
    if (count > AA_MAX_REQUEST_ITEMS || (count != 0 && !data))
        invalid("Input array is missing or exceeds the item limit");
}

struct Secret {
    std::string text;
    explicit Secret(aa_string input) : text(textInput(input)) {}
    ~Secret() { scrubPassword(text); }
};

OverwritePolicy overwriteInput(uint32_t value);
LinkPolicy linkInput(uint32_t value);
CompressionFormat formatInput(uint32_t value);
CompressionMethod methodInput(uint32_t value);

template <class F> aa_status withEngine(aa_engine* engine, F&& operation) {
    if (!engine)
        invalid("Engine is required");
    std::lock_guard lock(engine->mutex);
    if (engine->closing)
        return AA_SHUTTING_DOWN;
    return operation();
}

aa_status submitted(aa_engine& engine, Result<application::TaskId> result, aa_task_id* task);

template <class F> aa_status submit(aa_engine& engine, aa_task_id* task, F&& operation) {
    // A completed TaskManager release can race reacquiring the engine lock in
    // the cleaner. Reserve capacity in both layers before launching work.
    if (std::ranges::none_of(engine.slots,
                             [](const aa_engine::Slot& slot) { return slot.id == 0; }))
        return AA_RESOURCE_LIMIT;
    return submitted(engine, operation(), task);
}

} // namespace ananarchiver::c_api
