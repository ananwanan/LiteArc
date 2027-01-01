#include "../security/extraction_fixtures.h"
#include <ananarchiver/c_api/ananarchiver.h>
#include <atomic>
#include <thread>
#include <utility>
using namespace extraction_tests;
using namespace std::chrono_literals;
namespace {
aa_string input(std::string_view text) { return {text.data(), text.size()}; }
std::string text(aa_string s) {
    return s.size ? std::string(s.data, static_cast<std::size_t>(s.size)) : "";
}
struct Engine {
    aa_engine* handle{};
    Engine() {
        check(aa_engine_create(AA_ABI_VERSION, &handle, nullptr) == AA_OK, "engine create");
    }
    ~Engine() { aa_engine_destroy(handle); }
};
using ResultPage = std::unique_ptr<const aa_browser_result, decltype(&aa_browser_result_release)>;
std::unique_ptr<const aa_task_snapshot, decltype(&aa_snapshot_release)> wait(aa_engine* engine,
                                                                             aa_task_id task) {
    const auto deadline = std::chrono::steady_clock::now() + 15s;
    for (;;) {
        const aa_task_snapshot* result = nullptr;
        check(aa_task_poll(engine, task, &result, nullptr) == AA_OK && result, "poll browser task");
        std::unique_ptr<const aa_task_snapshot, decltype(&aa_snapshot_release)> owned(
            result, aa_snapshot_release);
        if (result->state == AA_TASK_SUCCEEDED || result->state == AA_TASK_CANCELLED ||
            result->state == AA_TASK_FAILED)
            return owned;
        check(std::chrono::steady_clock::now() < deadline, "browser task timed out");
        std::this_thread::sleep_for(1ms);
    }
}
ResultPage result(aa_engine* engine, aa_task_id task) {
    auto state = wait(engine, task);
    check(state->state == AA_TASK_SUCCEEDED,
          "browser task not successful: " + (state->error ? text(state->error->message) : ""));
    const aa_browser_result* value = nullptr;
    check(aa_browser_task_result(engine, task, &value, nullptr) == AA_OK && value,
          "browser result");
    return {value, aa_browser_result_release};
}
void release(aa_engine* engine, aa_task_id task) {
    check(aa_task_release(engine, task) == AA_OK, "release browser task");
}
struct Browser {
    aa_archive_id archive{};
    aa_query_id query{};
};
Browser open(aa_engine* engine, const std::filesystem::path& file) {
    const auto path = pathToUtf8(file);
    aa_open_request request{sizeof(request), 0, input(path), {}};
    Browser browser;
    aa_task_id task{};
    check(aa_browser_open(engine, &request, &browser.archive, &task, nullptr) == AA_OK,
          "submit native open");
    auto opened = result(engine, task);
    check(opened->entry_count > 0 && opened->index_bytes > 0, "native index stats");
    const aa_entry_batch* stream = nullptr;
    check(aa_task_take_entries(engine, task, &stream, nullptr) == AA_OK && !stream->count,
          "browser exported a full index stream");
    aa_entry_batch_release(stream);
    release(engine, task);
    return browser;
}
std::uint64_t query(aa_engine* engine, Browser& browser, std::string_view folder = {},
                    std::string_view search = {}, int sort = -1, bool descending = false) {
    aa_browser_query_request request{
        sizeof(request), sort, browser.archive, input(folder), input(search), descending, 0};
    aa_task_id task{};
    check(aa_browser_query(engine, &request, &browser.query, &task, nullptr) == AA_OK,
          "submit query");
    auto page = result(engine, task);
    auto total = page->total_rows;
    release(engine, task);
    return total;
}
ResultPage page(aa_engine* engine, Browser browser, std::uint64_t offset = 0,
                std::uint32_t bytes = 4096) {
    aa_browser_page_request request{sizeof(request), 512, browser.archive, browser.query, offset,
                                    bytes,           0};
    aa_task_id task{};
    check(aa_browser_request_page(engine, &request, &task, nullptr) == AA_OK, "submit page");
    auto value = result(engine, task);
    check(value->count <= 512 && value->transfer_bytes <= bytes, "unbounded page");
    release(engine, task);
    return value;
}
aa_selection_id select(aa_engine* engine, Browser browser,
                       std::vector<aa_browser_range> ranges = {}, bool all = false) {
    aa_browser_select_request request{sizeof(request), all,           browser.archive,
                                      browser.query,   ranges.data(), ranges.size()};
    aa_task_id task{};
    aa_selection_id selected{};
    check(aa_browser_select(engine, &request, &selected, &task, nullptr) == AA_OK,
          "submit native selection");
    auto value = result(engine, task);
    check(value->selection == selected, "selection result handle");
    release(engine, task);
    return selected;
}
void extract(aa_engine* engine, Browser browser, aa_selection_id selection,
             const std::filesystem::path& destination) {
    auto path = pathToUtf8(destination);
    aa_extract_request request{};
    request.struct_size = sizeof(request);
    request.destination = input(path);
    request.overwrite = AA_OVERWRITE_SKIP;
    aa_task_id task{};
    check(aa_browser_extract(engine, browser.archive, browser.query, selection, &request, &task,
                             nullptr) == AA_OK,
          "native extraction submit");
    auto state = wait(engine, task);
    check(state->state == AA_TASK_SUCCEEDED, "native selected extraction failed");
    release(engine, task);
}
void archiveInformation() {
    TemporaryDirectory temp;
    auto file = temp.path / "metadata.bin";
    for (const bool encrypted : {false, true}) {
        createFixture(file, FixtureFormat::Zip,
                      {{"implicit/sub/one.txt", "12345"},
                       {"implicit/sub/one.txt", "123"},
                       {"empty/", {}, EntryType::Directory}}, encrypted);
        Engine engine;
        const auto path = pathToUtf8(file);
        aa_open_request request{sizeof(request), 0, input(path), {}};
        aa_archive_id archive{};
        aa_task_id task{};
        check(aa_browser_open(engine.handle, &request, &archive, &task, nullptr) == AA_OK,
              "submit archive information");
        auto info = result(engine.handle, task);
        check(info->struct_size >= sizeof(aa_browser_result) &&
                  (info->info_flags & AA_INFO_HAS_ARCHIVE) != 0,
              "missing optional archive information tail");
        check(text(info->format_name).find("ZIP") != std::string::npos,
              "archive format must be content detected");
        check(info->entry_count == 3 && info->file_count == 2 && info->folder_count == 3,
              "archive counts must include duplicate files and implicit/empty folders");
        check((info->info_flags & AA_INFO_HAS_ARCHIVE_BYTES) != 0 &&
                  info->archive_bytes == std::filesystem::file_size(file) &&
                  (info->info_flags & AA_INFO_HAS_UNPACKED_BYTES) != 0 && info->unpacked_bytes == 8,
              "archive sizes differ from source/metadata");
        check(((info->info_flags & AA_INFO_ENCRYPTED) != 0) == encrypted,
              "archive information encryption detection");
        release(engine.handle, task);
        check(aa_browser_close(engine.handle, archive) == AA_OK, "close archive information source");
        check(!text(info->format_name).empty(), "archive information ownership after task/close");
    }
}
void behavior() {
    TemporaryDirectory temp;
    auto file = temp.path / "browser.bin";
    createFixture(file, FixtureFormat::Zip,
                  {{"docs/sub/CAFÉ🐈.txt", "first"},
                   {"docs/sub/CAFÉ🐈.txt", "second"},
                   {"docs/other.txt", "other"},
                   {"docs-other.txt", "boundary"},
                   {"empty/", {}, EntryType::Directory},
                   {"root.txt", "root"}});
    Engine engine;
    auto browser = open(engine.handle, file);
    check(query(engine.handle, browser) == 4, "root direct children");
    auto root = page(engine.handle, browser);
    check(root->count == 4 && root->rows[0].is_folder && text(root->rows[0].name) == "docs" &&
              root->rows[0].identity != 0 && root->rows[0].entry.index == AA_NO_ENTRY_INDEX,
          "folder row identity");
    check(root->rows[1].is_folder && text(root->rows[1].name) == "empty", "explicit empty folder");
    aa_browser_folder_page_request treeRequest{
        sizeof(treeRequest), 1, browser.archive, {}, 0, 1024, 0};
    aa_task_id treeTask{};
    check(aa_browser_request_folders(engine.handle, &treeRequest, &treeTask, nullptr) == AA_OK,
          "lazy tree submit");
    auto tree = result(engine.handle, treeTask);
    check(tree->query == 0 && tree->count == 1 && tree->total_rows == 2 && tree->rows[0].is_folder,
          "bounded lazy tree window");
    release(engine.handle, treeTask);
    auto directory = select(engine.handle, browser, {{0, 1}});
    extract(engine.handle, browser, directory, temp.path / "selected");
    check(std::filesystem::exists(temp.path / pathFromUtf8("selected/docs/sub/CAFÉ🐈.txt")) &&
              std::filesystem::exists(temp.path / "selected/docs/other.txt") &&
              !std::filesystem::exists(temp.path / "selected/docs-other.txt"),
          "directory component selection boundary");
    auto old = browser;
    check(query(engine.handle, browser, "docs/sub", "café🐈", 0, true) == 2,
          "scoped unicode query");
    auto duplicates = page(engine.handle, browser);
    check(duplicates->count == 2 && duplicates->rows[0].entry.index == 0 &&
              duplicates->rows[1].entry.index == 1 &&
              duplicates->rows[0].identity != duplicates->rows[1].identity,
          "duplicate original identities");
    auto exact = select(engine.handle, browser, {{1, 1}});
    extract(engine.handle, browser, exact, temp.path / "exact");
    check(readFile(temp.path / pathFromUtf8("exact/docs/sub/CAFÉ🐈.txt")) == "second",
          "selected wrong duplicate");
    auto all = select(engine.handle, browser, {}, true);
    extract(engine.handle, browser, all, temp.path / "visible");
    check(!std::filesystem::exists(temp.path / "visible/docs/other.txt"),
          "visible all selected hidden sibling");
    aa_browser_page_request stale{sizeof(stale), 1, old.archive, old.query, 0, 4096, 0};
    aa_task_id task = 99;
    check(aa_browser_request_page(engine.handle, &stale, &task, nullptr) == AA_STALE_VIEW &&
              task == 0,
          "stale page accepted");
    aa_browser_select_request staleSelection{
        sizeof(staleSelection), 1, old.archive, old.query, nullptr, 0};
    aa_selection_id selected = 99;
    check(aa_browser_select(engine.handle, &staleSelection, &selected, &task, nullptr) ==
                  AA_STALE_VIEW &&
              !selected,
          "stale selection accepted");
    auto empty = page(engine.handle, browser, 2);
    check(empty->count == 0 && empty->total_rows == 2, "EOF page");
    aa_browser_page_request invalid{
        sizeof(invalid), 512, browser.archive, browser.query, 3, 4096, 0};
    check(aa_browser_request_page(engine.handle, &invalid, &task, nullptr) == AA_OK,
          "past end submit");
    auto failed = wait(engine.handle, task);
    check(failed->state == AA_TASK_FAILED, "past end not failed");
    release(engine.handle, task);
    auto held = page(engine.handle, browser);
    check(aa_browser_close(engine.handle, browser.archive) == AA_OK, "close browser");
    check(aa_browser_request_page(engine.handle, &invalid, &task, nullptr) == AA_STALE_VIEW,
          "closed archive accepted query");
    aa_engine_destroy(std::exchange(engine.handle, nullptr));
    check(text(held->rows[0].name) == "CAFÉ🐈.txt" && text(root->rows[0].name) == "docs",
          "owned page lost lifetime");
}
void boundaryAndShutdown() {
    Engine engine;
    aa_api_info info{};
    info.struct_size = sizeof(info);
    check(aa_get_api_info(&info) == AA_OK && (info.features & AA_FEATURE_BROWSER),
          "feature negotiation");
    aa_browser_query_request request{};
    aa_query_id queryId = 99;
    aa_task_id task = 99;
    check(aa_browser_query(engine.handle, &request, &queryId, &task, nullptr) ==
                  AA_INVALID_ARGUMENT &&
              !queryId && !task,
          "short struct outputs");
    request.struct_size = sizeof(request);
    request.search = {nullptr, 1};
    check(aa_browser_query(engine.handle, &request, &queryId, &task, nullptr) ==
              AA_INVALID_ARGUMENT,
          "null search");
    request.search = input(std::string_view("\xFF", 1));
    check(aa_browser_query(engine.handle, &request, &queryId, &task, nullptr) ==
              AA_INVALID_ARGUMENT,
          "bad unicode search");
    aa_browser_select_request selection{};
    selection.struct_size = sizeof(selection);
    selection.range_count = UINT64_MAX;
    aa_selection_id id = 99;
    check(aa_browser_select(engine.handle, &selection, &id, &task, nullptr) ==
                  AA_INVALID_ARGUMENT &&
              !id,
          "range input overflow");
    aa_browser_page_request pageRequest{};
    pageRequest.struct_size = sizeof(pageRequest);
    pageRequest.max_rows = 513;
    pageRequest.max_bytes = 4096;
    check(aa_browser_request_page(engine.handle, &pageRequest, &task, nullptr) ==
              AA_INVALID_ARGUMENT,
          "unbounded row request");
    pageRequest.max_rows = 1;
    pageRequest.max_bytes = AA_MAX_PAGE_BYTES + 1;
    check(aa_browser_request_page(engine.handle, &pageRequest, &task, nullptr) ==
              AA_INVALID_ARGUMENT,
          "unbounded bytes request");
    TemporaryDirectory temp;
    auto file = temp.path / "large.zip";
    std::vector<FixtureEntry> entries;
    for (int i = 0; i < 20000; ++i)
        entries.push_back({"docs/" + std::to_string(i), ""});
    createFixture(file, FixtureFormat::Zip, entries);
    auto path = pathToUtf8(file);
    aa_open_request openRequest{sizeof(openRequest), 0, input(path), {}};
    aa_archive_id archive{};
    auto large = open(engine.handle, file);
    check(query(engine.handle, large, "docs", "", 1, true) == 20000, "large C browser query");
    auto bounded = page(engine.handle, large, 0, 2048);
    check(bounded->count > 0 && bounded->count < 512 && bounded->transfer_bytes <= 2048,
          "large ABI byte bound");
    aa_browser_select_request overflow{sizeof(overflow), 0, large.archive, large.query, nullptr, 1};
    aa_browser_range badRange{1, UINT64_MAX};
    overflow.ranges = &badRange;
    aa_selection_id failedSelection{};
    check(aa_browser_select(engine.handle, &overflow, &failedSelection, &task, nullptr) == AA_OK,
          "overflow selection submit");
    auto bad = wait(engine.handle, task);
    check(bad->state == AA_TASK_FAILED, "overflow selection was accepted");
    release(engine.handle, task);
    auto hostile = temp.path / "hostile.zip";
    std::string deep;
    for (int i = 0; i < 257; ++i)
        deep += "a/";
    createFixture(hostile, FixtureFormat::Zip, {{deep + "file", ""}});
    auto hostilePath = pathToUtf8(hostile);
    aa_open_request hostileRequest{sizeof(hostileRequest), 0, input(hostilePath), {}};
    check(aa_browser_open(engine.handle, &hostileRequest, &archive, &task, nullptr) == AA_OK,
          "hostile index submit");
    auto rejected = wait(engine.handle, task);
    check(rejected->state == AA_TASK_FAILED && rejected->error &&
              rejected->error->code == AA_ERROR_RESOURCE_LIMIT,
          "default metadata depth budget");
    const aa_browser_result* partial = nullptr;
    check(aa_browser_task_result(engine.handle, task, &partial, nullptr) == AA_ARCHIVE_ERROR &&
              !partial,
          "failed index exported partial view");
    release(engine.handle, task);
    check(aa_browser_open(engine.handle, &openRequest, &archive, &task, nullptr) == AA_OK,
          "cancel open submit");
    check(aa_task_cancel(engine.handle, task) == AA_OK, "cancel native build");
    auto cancelled = wait(engine.handle, task);
    check(cancelled->state == AA_TASK_CANCELLED, "native build cancel");
    release(engine.handle, task);
    check(aa_browser_close(engine.handle, archive) == AA_OK, "close cancelled native browser");
    check(aa_browser_open(engine.handle, &openRequest, &archive, &task, nullptr) == AA_OK,
          "shutdown open submit");
    check(aa_engine_shutdown(engine.handle) == AA_OK, "shutdown with native work");
    uint32_t stopped = 0;
    const auto until = std::chrono::steady_clock::now() + 5s;
    while (!stopped && std::chrono::steady_clock::now() < until) {
        aa_engine_is_stopped(engine.handle, &stopped);
        std::this_thread::sleep_for(1ms);
    }
    check(stopped, "shutdown left browser worker alive");
}

using ExportPage = std::unique_ptr<const aa_export_result, decltype(&aa_export_result_release)>;
ExportPage exportControl(aa_engine* engine, uint32_t action,
                         const std::filesystem::path& path = {}) {
    auto utf8 = pathToUtf8(path);
    aa_export_request request{sizeof(request), action, input(utf8)};
    const aa_export_result* result{};
    const aa_error* error{};
    const auto status = aa_export_control(engine, &request, &result, &error);
    const auto message = error ? text(error->message) : std::to_string(status);
    aa_error_release(error);
    check(status == AA_OK, "export control failed: " + message);
    return {result, aa_export_result_release};
}
void desktopExport() {
    TemporaryDirectory temp;
    const auto source = temp.path / "unicode.bin";
    const auto store = temp.path / "exports";
    createFixture(source, FixtureFormat::Zip,
                  {{"implicit/sub/中文🐈.txt", "payload"},
                   {"empty/", {}, EntryType::Directory},
                   {"duplicate.txt", "first"},
                   {"duplicate.txt", "second"},
                   {"implicit-other.txt", "boundary"}});
    std::filesystem::path retained;
    ExportPage owned(nullptr, aa_export_result_release);
    {
        Engine engine;
        auto browser = open(engine.handle, source);
        query(engine.handle, browser, "", "duplicate");
        const auto selection = select(engine.handle, browser, {{1, 1}});
        auto root = exportControl(engine.handle, 1, store);
        retained = pathFromUtf8(text(root->paths[0]));
        auto destination = pathToUtf8(retained);
        aa_extract_request request{};
        request.struct_size = sizeof(request);
        request.destination = input(destination);
        aa_task_id task{};
        check(aa_browser_export(engine.handle, browser.archive, browser.query, selection, &request,
                                &task, nullptr) == AA_OK,
              "submit native selected export");
        auto done = wait(engine.handle, task);
        check(done->state == AA_TASK_SUCCEEDED, "desktop export failed");
        release(engine.handle, task);
        owned = exportControl(engine.handle, 2, retained);
        check(owned->count == 1 && readFile(retained / "duplicate.txt") == "second",
              "original duplicate identity lost on export");
        exportControl(engine.handle, 3, retained);
        check(aa_browser_close(engine.handle, browser.archive) == AA_OK,
              "close during delayed target read");
        // The private durable store is exclusive even across separate engines.
        Engine competitor;
        aa_export_request locked{sizeof(locked), 7, input(pathToUtf8(store))};
        auto storeText = pathToUtf8(store);
        locked.path = input(storeText);
        const aa_export_result* rejected{};
        check(aa_export_control(competitor.handle, &locked, &rejected, nullptr) != AA_OK &&
                  !rejected,
              "concurrent process store ownership bypass");
    }
    check(owned->count == 1 && text(owned->paths[0]).find("duplicate.txt") != std::string::npos,
          "owned export strings did not outlive engine");
    check(readFile(retained / "duplicate.txt") == "second",
          "shutdown deleted delayed desktop output");
    {
        Engine engine;
        auto adopted = exportControl(engine.handle, 7, store);
        check(adopted->count == 1, "restart lost retained export");
        for (int i = 0; i < 8; ++i) {
            auto created = exportControl(engine.handle, 1, store);
            exportControl(engine.handle, 3, pathFromUtf8(text(created->paths[0])));
        }
        auto roots = exportControl(engine.handle, 5);
        check(roots->count == 9, "small exports still have a four-root limit");
        for (uint32_t i = 0; i < roots->count; ++i)
            exportControl(engine.handle, 4, pathFromUtf8(text(roots->paths[i])));
        const auto deadline = std::chrono::steady_clock::now() + 5s;
        while (std::filesystem::exists(retained) && std::chrono::steady_clock::now() < deadline)
            std::this_thread::sleep_for(5ms);
        check(!std::filesystem::exists(retained),
              "explicit completed-copy release did not clean root");
        check(exportControl(engine.handle, 6)->error_count == 0, "cleanup unexpectedly failed");
        auto browser = open(engine.handle, source);
        query(engine.handle, browser);
        const auto selection = select(engine.handle, browser, {}, true);
        auto created = exportControl(engine.handle, 1, store);
        auto path = pathToUtf8(pathFromUtf8(text(created->paths[0])));
        aa_extract_request request{};
        request.struct_size = sizeof(request);
        request.destination = input(path);
        aa_task_id task{};
        check(aa_browser_export(engine.handle, browser.archive, browser.query, selection, &request,
                                &task, nullptr) == AA_OK,
              "submit directory export");
        auto done = wait(engine.handle, task);
        check(done->state == AA_TASK_SUCCEEDED, "directory export failed");
        release(engine.handle, task);
        const auto output = pathFromUtf8(path);
        check(readFile(output / pathFromUtf8("implicit/sub/中文🐈.txt")) == "payload" &&
                  std::filesystem::is_directory(output / "empty"),
              "implicit/empty export structure lost");
        exportControl(engine.handle, 4, output);
    }
}

void singleFileExport() {
    TemporaryDirectory temp;
    Engine engine;
    const auto store = temp.path / "exports";
    const auto source = temp.path / "nested.zip";
    createFixture(source, FixtureFormat::Zip,
                  {{"parent/子目录/document.txt", "selected payload"},
                   {"parent/子目录/document.txt", "second payload"}});
    auto browser = open(engine.handle, source);
    query(engine.handle, browser, "parent/子目录");
    const auto selection = select(engine.handle, browser, {{1, 1}});
    auto created = exportControl(engine.handle, 1, store);
    const auto root = pathFromUtf8(text(created->paths[0]));
    const auto destination = pathToUtf8(root);
    aa_extract_request request{};
    request.struct_size = sizeof(request);
    request.destination = input(destination);
    aa_task_id task{};
    check(aa_browser_export(engine.handle, browser.archive, browser.query, selection, &request,
                            &task, nullptr) == AA_OK,
          "submit nested file export");
    check(wait(engine.handle, task)->state == AA_TASK_SUCCEEDED, "nested file export failed");
    release(engine.handle, task);
    auto file = exportControl(engine.handle, 8, root);
    check(file->count == 1 && readFile(pathFromUtf8(text(file->paths[0]))) == "second payload",
          "single-file output lost parent path or original duplicate identity");
    // A link must never turn this query into a traversal of an external tree.
    std::error_code linkError;
    std::filesystem::create_directory_symlink(temp.path, root / "outside", linkError);
    auto safe = exportControl(engine.handle, 8, root);
    check(safe->count == 1, "single-file lookup followed a symbolic link");
    std::ofstream(root / "extra.txt") << "ambiguous";
    aa_export_request lookup{sizeof(lookup), 8, input(destination)};
    const aa_export_result* rejected{};
    check(aa_export_control(engine.handle, &lookup, &rejected, nullptr) != AA_OK && !rejected,
          "ambiguous export accepted for system opening");
    exportControl(engine.handle, 4, root);
}
void localDirectories() {
    TemporaryDirectory temp;
    Engine engine;
    std::filesystem::create_directories(temp.path / pathFromUtf8("空目录🐈"));
    std::ofstream(temp.path / pathFromUtf8("CAFÉ.txt")) << "abc";
    std::filesystem::create_directories(temp.path / "nested");
    std::ofstream(temp.path / "nested" / "invisible.txt") << "nested";
    for (int i = 0; i < 300; ++i)
        std::ofstream(temp.path / ("file-" + std::to_string(i))) << i;
    const auto folder = pathToUtf8(temp.path);
    aa_browser_query_request request{};
    request.struct_size = sizeof(request);
    request.folder = input(folder);
    request.sort_column = 0;
    aa_query_id id{};
    aa_task_id task{};
    check(aa_directory_query(engine.handle, &request, &id, &task, nullptr) == AA_OK,
          "directory submit");
    auto listing = result(engine.handle, task);
    check(listing->archive == 0 && listing->selection == 0 && listing->count == 0 &&
              listing->total_rows == 303,
          "directory scan is not immediate or query is unbounded");
    release(engine.handle, task);
    aa_browser_page_request paging{sizeof(paging), 128, 0, id, 0, 1024, 0};
    check(aa_directory_request_page(engine.handle, &paging, &task, nullptr) == AA_OK,
          "directory page submit");
    auto first = result(engine.handle, task);
    release(engine.handle, task);
    check(first->count > 2 && first->count < 128 && first->transfer_bytes <= 1024,
          "directory byte budget");
    check(first->rows[0].is_folder && first->rows[1].is_folder, "directory first ordering");
    check(first->rows[0].entry.index == AA_NO_ENTRY_INDEX &&
              pathFromUtf8(text(first->rows[0].entry.path)).is_absolute(),
          "filesystem row fabricated archive identity");
    const auto old = id;
    const std::string search = "café";
    request.search = input(search);
    check(aa_directory_query(engine.handle, &request, &id, &task, nullptr) == AA_OK,
          "directory Unicode search");
    check(result(engine.handle, task)->total_rows == 1, "directory Unicode folding");
    release(engine.handle, task);
    aa_task_id staleTask{};
    check(aa_directory_request_page(engine.handle, &paging, &staleTask, nullptr) == AA_STALE_VIEW &&
              !staleTask,
          "old directory query accepted");
    paging.query = id;
    check(aa_directory_request_page(engine.handle, &paging, &task, nullptr) == AA_OK,
          "filtered page");
    auto filtered = result(engine.handle, task);
    release(engine.handle, task);
    check(filtered->count == 1 && text(filtered->rows[0].name) == "CAFÉ.txt" &&
              filtered->rows[0].entry.size == 3,
          "local metadata lost");
    aa_browser_select_request selection{sizeof(selection), 1, 0, id, nullptr, 0};
    aa_selection_id selected{};
    check(aa_browser_select(engine.handle, &selection, &selected, &task, nullptr) == AA_STALE_VIEW,
          "local query authorized archive selection");
    check(aa_directory_close(engine.handle) == AA_OK, "directory close");
    check(aa_directory_request_page(engine.handle, &paging, &task, nullptr) == AA_STALE_VIEW,
          "closed local query remained valid");
    check(text(first->rows[0].entry.path).starts_with(folder), "owned page invalidated on close");
    request.folder = input("relative");
    request.search = {};
    check(aa_directory_query(engine.handle, &request, &id, &task, nullptr) == AA_OK,
          "relative submission");
    check(wait(engine.handle, task)->state == AA_TASK_FAILED, "relative path accepted");
    release(engine.handle, task);
    request.folder = {};
    check(aa_directory_query(engine.handle, &request, &id, &task, nullptr) == AA_OK,
          "disk root submit");
    check(result(engine.handle, task)->total_rows > 0 && id != old, "missing roots");
    release(engine.handle, task);
    paging.query = id;
    paging.max_bytes = 1;
    check(aa_directory_request_page(engine.handle, &paging, &task, nullptr) == AA_INVALID_ARGUMENT,
          "invalid directory page bounds accepted");
}
void testAndDelete() {
    TemporaryDirectory temp;
    const auto file = temp.path / "modify.zip";
    createFixture(file, FixtureFormat::Zip, {{"dir/child", "child"}, {"dir2/keep", "keep"},
        {"duplicate", "first"}, {"duplicate", "second"}});
    Engine engine;
    aa_api_info api{sizeof(api)};
    check(aa_get_api_info(&api) == AA_OK && (api.features & AA_FEATURE_TEST_DELETE), "operation features");
    const auto source = pathToUtf8(file);
    aa_open_request request{sizeof(request), 0, input(source), {}};
    aa_task_id task{};
    check(aa_archive_test(engine.handle, &request, &task, nullptr) == AA_OK, "submit integrity test");
    auto tested = wait(engine.handle, task);
    check(tested->state == AA_TASK_SUCCEEDED && tested->type == AA_TASK_TEST &&
          tested->processed_bytes == 20 && tested->processed_entries == 4, "integrity snapshot");
    release(engine.handle, task);
    auto browser = open(engine.handle, file);
    check(query(engine.handle, browser, {}, "duplicate", 1, true) == 2, "duplicate filter");
    auto selected = select(engine.handle, browser, {{0, 1}});
    check(aa_browser_delete(engine.handle, browser.archive, browser.query, selected, &task, nullptr) == AA_OK,
          "submit sorted duplicate deletion");
    auto deleted = wait(engine.handle, task);
    check(deleted->state == AA_TASK_SUCCEEDED && deleted->type == AA_TASK_DELETE,
          "delete task failed: " + (deleted->error ? text(deleted->error->message) : ""));
    release(engine.handle, task);
    check(aa_browser_delete(engine.handle, browser.archive, browser.query, selected, &task, nullptr) == AA_STALE_VIEW,
          "reused stale deletion selection");
    browser = open(engine.handle, file);
    check(query(engine.handle, browser, {}, "duplicate") == 1, "duplicate deletion count");
    check(page(engine.handle, browser)->rows[0].entry.size == 5, "wrong duplicate deleted");
    check(query(engine.handle, browser, {}, "dir") == 2, "directory query");
    selected = select(engine.handle, browser, {{0, 1}});
    check(aa_browser_delete(engine.handle, browser.archive, browser.query, selected, &task, nullptr) == AA_OK,
          "submit implicit directory deletion");
    check(wait(engine.handle, task)->state == AA_TASK_SUCCEEDED, "implicit directory delete");
    release(engine.handle, task);
    browser = open(engine.handle, file);
    check(query(engine.handle, browser, {}, "dir2") == 1, "directory boundary corrupted");
    selected = select(engine.handle, browser, {}, true);
    // A selection must never apply to an archive replaced since indexing.
    createFixture(file, FixtureFormat::Zip, {{"replacement", "new unrelated contents"}});
    check(aa_browser_delete(engine.handle, browser.archive, browser.query, selected, &task, nullptr) == AA_OK,
          "submit changed source deletion");
    auto changed = wait(engine.handle, task);
    check(changed->state == AA_TASK_FAILED && changed->error && changed->error->code == AA_ERROR_IO,
          "changed source was deleted");
    release(engine.handle, task);
    request.probe_only = 1;
    check(aa_archive_test(engine.handle, &request, &task, nullptr) == AA_INVALID_ARGUMENT && task == 0,
          "test accepted probe-only request");
}

void renameEntries() {
    TemporaryDirectory temp;
    const auto file = temp.path / "rename.zip";
    createFixture(file, FixtureFormat::Zip, {{"dir/child", "child"}, {"dir2/keep", "keep"},
        {"duplicate", "first"}, {"duplicate", "second"}, {"empty/", "", EntryType::Directory}});
    Engine engine;
    aa_api_info api{sizeof(api)};
    check(aa_get_api_info(&api) == AA_OK && (api.features & AA_FEATURE_RENAME), "rename API feature");
    auto browser = open(engine.handle, file);
    check(query(engine.handle, browser, {}, "duplicate", 1, true) == 2, "rename duplicate filter");
    auto selected = select(engine.handle, browser, {{0, 1}});
    aa_task_id task{};
    check(aa_browser_rename(engine.handle, browser.archive, browser.query, selected,
                           input("文件🐈.txt"), &task, nullptr) == AA_OK, "submit rename");
    auto renamed = wait(engine.handle, task);
    check(renamed->state == AA_TASK_SUCCEEDED && renamed->type == AA_TASK_RENAME &&
          (renamed->flags & AA_ARCHIVE_CAN_RENAME),
          "rename task failed: " + (renamed->error ? text(renamed->error->message) : ""));
    release(engine.handle, task);
    check(aa_browser_rename(engine.handle, browser.archive, browser.query, selected,
                           input("again"), &task, nullptr) == AA_STALE_VIEW && task == 0,
          "rename reused stale selection");
    browser = open(engine.handle, file);
    check(query(engine.handle, browser, {}, "duplicate") == 1 &&
          page(engine.handle, browser)->rows[0].entry.size == 5, "rename changed wrong duplicate");
    check(query(engine.handle, browser, {}, "文件🐈.txt") == 1 &&
          page(engine.handle, browser)->rows[0].entry.size == 6, "renamed duplicate missing");
    check(query(engine.handle, browser, {}, "dir", 0) == 2, "rename directory query");
    selected = select(engine.handle, browser, {{0, 1}});
    check(aa_browser_rename(engine.handle, browser.archive, browser.query, selected,
                           input("目录"), &task, nullptr) == AA_OK, "submit implicit folder rename");
    check(wait(engine.handle, task)->state == AA_TASK_SUCCEEDED, "rename implicit folder failed");
    release(engine.handle, task);
    browser = open(engine.handle, file);
    check(query(engine.handle, browser, "目录") == 1 &&
          text(page(engine.handle, browser)->rows[0].entry.path) == "目录/child",
          "renamed folder descendants missing");
    check(query(engine.handle, browser, "dir2") == 1, "renamed adjacent folder prefix");
    check(query(engine.handle, browser) >= 2, "rename multi-select query");
    selected = select(engine.handle, browser, {{0, 2}});
    const auto original = readFile(file);
    check(aa_browser_rename(engine.handle, browser.archive, browser.query, selected,
                           input("all"), &task, nullptr) == AA_ARCHIVE_ERROR && task == 0,
          "rename accepted multiple rows");
    check(readFile(file) == original, "multi-selection changed archive");
    check(query(engine.handle, browser, {}, "empty") == 1, "empty folder selection");
    selected = select(engine.handle, browser, {{0, 1}});
    check(aa_browser_rename(engine.handle, browser.archive, browser.query, selected,
                           input("../escape"), &task, nullptr) == AA_OK, "invalid name submission");
    auto failed = wait(engine.handle, task);
    check(failed->state == AA_TASK_FAILED && failed->error && failed->error->code == AA_ERROR_UNSAFE_PATH &&
          readFile(file) == original, "unsafe rename name changed archive");
    release(engine.handle, task);
    browser = open(engine.handle, file);
    check(query(engine.handle, browser, {}, "empty") == 1, "changed-source selection");
    selected = select(engine.handle, browser, {{0, 1}});
    createFixture(file, FixtureFormat::Zip, {{"replacement", "unrelated new contents"}});
    const auto replacement = readFile(file);
    check(aa_browser_rename(engine.handle, browser.archive, browser.query, selected,
                           input("new"), &task, nullptr) == AA_OK, "changed-source rename submission");
    failed = wait(engine.handle, task);
    check(failed->state == AA_TASK_FAILED && failed->error && failed->error->code == AA_ERROR_IO &&
          readFile(file) == replacement, "rename modified changed source");
    release(engine.handle, task);
}
} // namespace
int main() {
    initializeFixtureLocale();
    Tests tests;
    tests.run("whole archive information and owned optional ABI tail", archiveInformation);
    tests.run("integrity tasks, sorted deletion, stale identities and changed source", testAndDelete);
    tests.run("rename tasks, duplicate ordinals, implicit folders, stale and invalid selections", renameEntries);
    tests.run("local directories, roots, bounded pages, Unicode and stale identities",
              localDirectories);
    tests.run("single regular file export resolution and ambiguity", singleFileExport);
    tests.run("F5 native export selection, durable delayed reads, capacity and cleanup",
              desktopExport);
    tests.run("F2 bounded native browsing, Unicode, duplicate/directory selection, stale "
              "generations and ownership",
              behavior);
    tests.run("F2 checked requests, cancellation and shutdown", boundaryAndShutdown);
    return tests.finish();
}
