#include "api_support.h"

using namespace ananarchiver;
using namespace ananarchiver::c_api;

extern "C" {
aa_status AA_CALL aa_get_api_info(aa_api_info* info) noexcept {
    if (!info || info->struct_size < sizeof(aa_api_info))
        return AA_INVALID_ARGUMENT;
    *info = {sizeof(aa_api_info),
             AA_ABI_VERSION,
             AA_FEATURE_OPEN | AA_FEATURE_EXTRACT | AA_FEATURE_COMPRESS |
                 AA_FEATURE_METADATA_STREAM | AA_FEATURE_ASYNC_CLEANUP | AA_FEATURE_BROWSER |
                 AA_FEATURE_DESKTOP_EXPORT | AA_FEATURE_SINGLE_FILE_EXPORT |
                 AA_FEATURE_DIRECTORY_BROWSER | AA_FEATURE_TEST_DELETE | AA_FEATURE_RENAME,
             AA_MAX_BATCH_ENTRIES,
             AA_MAX_STRING_BYTES,
             2,
             16};
    return AA_OK;
}

aa_status AA_CALL aa_engine_create(uint32_t version, aa_engine** engine,
                                   const aa_error** error) noexcept {
    if (engine)
        *engine = nullptr;
    return boundary(error, [&]() -> aa_status {
        if (!engine)
            invalid("Engine output is required");
        if (version != AA_ABI_VERSION)
            return AA_ABI_MISMATCH;
        *engine = new aa_engine;
        return AA_OK;
    });
}

aa_status AA_CALL aa_engine_shutdown(aa_engine* engine) noexcept {
    return boundary(nullptr, [&]() -> aa_status {
        if (!engine)
            invalid("Engine is required");
        engine->shutdown();
        return AA_OK;
    });
}
aa_status AA_CALL aa_engine_is_stopped(aa_engine* engine, uint32_t* stopped) noexcept {
    if (stopped)
        *stopped = 0;
    return boundary(nullptr, [&]() -> aa_status {
        if (!engine || !stopped)
            invalid("Engine and stopped output are required");
        std::lock_guard lock(engine->mutex);
        *stopped = engine->stopped;
        return AA_OK;
    });
}
void AA_CALL aa_engine_destroy(aa_engine* engine) noexcept { delete engine; }

void AA_CALL aa_error_release(const aa_error* error) noexcept {
    delete static_cast<const ErrorResult*>(error);
}
void AA_CALL aa_snapshot_release(const aa_task_snapshot* snapshot) noexcept {
    delete static_cast<const SnapshotResult*>(snapshot);
}
void AA_CALL aa_entry_batch_release(const aa_entry_batch* batch) noexcept {
    delete static_cast<const EntryBatchResult*>(batch);
}
void AA_CALL aa_capability_batch_release(const aa_capability_batch* batch) noexcept {
    delete static_cast<const CapabilityBatchResult*>(batch);
}
} // extern "C"
