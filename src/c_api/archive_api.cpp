#include "api_support.h"

using namespace ananarchiver;
using namespace ananarchiver::c_api;

extern "C" {
aa_status AA_CALL aa_archive_test(aa_engine* engine, const aa_open_request* request,
                                 aa_task_id* task, const aa_error** error) noexcept {
    if (task) *task = 0;
    return boundary(error, [&]() -> aa_status {
        requestSize(request);
        if (!task || request->probe_only) invalid("Test task and non-probe request required");
        auto path = pathInput(request->path);
        Secret password(request->password);
        return withEngine(engine, [&] {
            return submit(*engine, task, [&] {
                return engine->archives->test(path, std::move(password.text));
            });
        });
    });
}
aa_status AA_CALL aa_archive_open(aa_engine* engine, const aa_open_request* request,
                                  aa_task_id* task, const aa_error** error) noexcept {
    if (task)
        *task = 0;
    return boundary(error, [&]() -> aa_status {
        requestSize(request);
        if (!task || request->probe_only > 1)
            invalid("Task output and a valid probe flag are required");
        auto path = pathInput(request->path);
        Secret password(request->password);
        if (request->probe_only && !password.text.empty())
            invalid("Content probing does not accept a password");
        return withEngine(engine, [&] {
            return submit(*engine, task, [&] {
                return request->probe_only ? engine->archives->probe(path)
                                           : engine->archives->open(path, std::move(password.text));
            });
        });
    });
}

aa_status AA_CALL aa_archive_extract(aa_engine* engine, const aa_extract_request* request,
                                     aa_task_id* task, const aa_error** error) noexcept {
    if (task)
        *task = 0;
    return boundary(error, [&]() -> aa_status {
        requestSize(request);
        if (!task || request->extract_all > 1)
            invalid("Task output and a valid extract-all flag are required");
        arrayInput(request->selected_indices, request->selected_index_count);
        arrayInput(request->selected_directories, request->selected_directory_count);
        if (request->extract_all &&
            (request->selected_index_count || request->selected_directory_count))
            invalid("Extract-all cannot contain a selection");
        auto path = pathInput(request->path);
        ExtractionRequest extraction;
        extraction.destination = pathInput(request->destination);
        extraction.overwrite = overwriteInput(request->overwrite);
        extraction.links = linkInput(request->links);
        if (!request->extract_all) {
            extraction.selectedIndices.emplace();
            if (request->selected_index_count)
                extraction.selectedIndices->assign(request->selected_indices,
                                                   request->selected_indices +
                                                       request->selected_index_count);
        }
        uint64_t pathBytes = 0;
        for (uint64_t i = 0; i < request->selected_directory_count; ++i) {
            const auto directory = textInput(request->selected_directories[i]);
            pathBytes += directory.size();
            if (directory.empty() || pathBytes > 4 * 1024 * 1024)
                invalid("Directory selection is empty or exceeds the byte limit");
            extraction.selectedDirectoryPaths.emplace_back(directory);
        }
        // Validate all other inputs before creating an owned password copy.
        Secret password(request->password);
        return withEngine(engine, [&] {
            return submit(*engine, task, [&] {
                if (!password.text.empty())
                    extraction.password = std::move(password.text);
                return engine->archives->extract(path, std::move(extraction));
            });
        });
    });
}

aa_status AA_CALL aa_archive_compress(aa_engine* engine, const aa_compress_request* request,
                                      aa_task_id* task, const aa_error** error) noexcept {
    if (task)
        *task = 0;
    return boundary(error, [&]() -> aa_status {
        requestSize(request);
        if (!task || request->reserved || request->overwrite_existing > 1 ||
            request->preserve_permissions > 1 || request->preserve_timestamps > 1)
            invalid("Task output and valid compression flags are required");
        arrayInput(request->input_paths, request->input_path_count);
        if (request->input_path_count == 0)
            invalid("At least one compression input is required");
        CompressionRequest compression;
        compression.destination = pathInput(request->destination);
        compression.format = formatInput(request->format);
        compression.method = methodInput(request->method);
        compression.level = request->level;
        compression.overwriteExisting = request->overwrite_existing != 0;
        compression.preservePermissions = request->preserve_permissions != 0;
        compression.preserveTimestamps = request->preserve_timestamps != 0;
        uint64_t pathBytes = 0;
        for (uint64_t i = 0; i < request->input_path_count; ++i) {
            pathBytes += request->input_paths[i].size;
            if (request->input_paths[i].size > AA_MAX_STRING_BYTES || pathBytes > 4 * 1024 * 1024)
                invalid("Compression inputs exceed the byte limit");
            compression.inputPaths.push_back(pathInput(request->input_paths[i]));
        }
        return withEngine(engine, [&] {
            return submit(*engine, task,
                          [&] { return engine->archives->compress(std::move(compression)); });
        });
    });
}

aa_status AA_CALL aa_compression_capabilities(aa_engine* engine, const aa_capability_batch** result,
                                              const aa_error** error) noexcept {
    if (result)
        *result = nullptr;
    return boundary(error, [&]() -> aa_status {
        if (!result)
            invalid("Capability output is required");
        return withEngine(engine, [&]() -> aa_status {
            *result = new CapabilityBatchResult(engine->archives->compressionCapabilities());
            return AA_OK;
        });
    });
}
} // extern "C"
