#include "api_support.h"

using namespace ananarchiver;
using namespace ananarchiver::c_api;

extern "C" {
aa_status AA_CALL aa_task_poll(aa_engine* engine, aa_task_id task, const aa_task_snapshot** result,
                               const aa_error** error) noexcept {
    if (result)
        *result = nullptr;
    return boundary(error, [&]() -> aa_status {
        if (!result)
            invalid("Snapshot output is required");
        return withEngine(engine, [&]() -> aa_status {
            if (!engine->contains(task))
                return AA_NOT_FOUND;
            auto snapshot = engine->tasks->snapshot(task);
            if (!snapshot)
                return AA_NOT_FOUND;
            *result = new SnapshotResult(std::move(*snapshot));
            return AA_OK;
        });
    });
}

aa_status AA_CALL aa_task_take_entries(aa_engine* engine, aa_task_id task,
                                       const aa_entry_batch** result,
                                       const aa_error** error) noexcept {
    if (result)
        *result = nullptr;
    return boundary(error, [&]() -> aa_status {
        if (!result)
            invalid("Entry batch output is required");
        return withEngine(engine, [&]() -> aa_status {
            if (!engine->contains(task))
                return AA_NOT_FOUND;
            auto batch = std::make_unique<EntryBatchResult>();
            batch->assign(task, engine->tasks->takeEntries(task, 1));
            *result = batch.release();
            return AA_OK;
        });
    });
}

aa_status AA_CALL aa_task_cancel(aa_engine* engine, aa_task_id task) noexcept {
    return boundary(nullptr, [&] {
        return withEngine(engine, [&]() -> aa_status {
            if (!engine->contains(task))
                return AA_NOT_FOUND;
            return engine->tasks->cancel(task) ? AA_OK : AA_BUSY;
        });
    });
}
aa_status AA_CALL aa_task_resolve_conflict(aa_engine* engine, aa_task_id task, uint64_t conflict,
                                           uint32_t overwrite, uint32_t all) noexcept {
    return boundary(nullptr, [&]() -> aa_status {
        if (overwrite == AA_OVERWRITE_ASK || all > 1 || conflict == 0)
            invalid("A conflict ID and final overwrite decision are required");
        const auto policy = overwriteInput(overwrite);
        return withEngine(engine, [&]() -> aa_status {
            if (!engine->contains(task))
                return AA_NOT_FOUND;
            return engine->tasks->resolveConflict(task, conflict, {policy, all != 0}) ? AA_OK
                                                                                      : AA_BUSY;
        });
    });
}
aa_status AA_CALL aa_task_release(aa_engine* engine, aa_task_id task) noexcept {
    return boundary(nullptr, [&] {
        return withEngine(engine, [&]() -> aa_status {
            if (!engine->contains(task))
                return AA_NOT_FOUND;
            for (auto& slot : engine->slots) {
                if (slot.id == task) {
                    slot.retiring = true;
                    break;
                }
            }
            engine->changed.notify_all();
            return AA_OK;
        });
    });
}
} // extern "C"
