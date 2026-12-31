#include "../platform/directory_roots.h"
#include <algorithm>
#include <ananarchiver/application/directory_browser_service.h>
#include <ananarchiver/unicode.h>
#include <numeric>

namespace ananarchiver::application {
namespace {
ArchiveError cancelled() {
    return {ArchiveErrorCode::Cancelled, "Directory request superseded or cancelled", {}, {}};
}
struct SortCancelled {};
struct Item {
    MetadataRow row;
    std::u16string folded;
};
struct Snapshot {
    std::vector<Item> items;
    std::uint64_t bytes{};
};
} // namespace
struct DirectoryBrowserService::State {
    std::mutex mutex;
    std::uint64_t generation{}, ready{};
    std::stop_source stop;
    CancellationToken taskStop;
    std::shared_ptr<const Snapshot> snapshot;
};
DirectoryBrowserService::DirectoryBrowserService(TaskManager& tasks)
    : tasks_(tasks), state_(std::make_shared<State>()) {}

bool DirectoryBrowserService::valid(std::uint64_t query) const {
    std::lock_guard lock(state_->mutex);
    return query && query == state_->generation && query == state_->ready &&
           !state_->stop.stop_requested() && !state_->taskStop.stop_requested();
}
void DirectoryBrowserService::close() {
    std::lock_guard lock(state_->mutex);
    ++state_->generation;
    state_->stop.request_stop();
}
void DirectoryBrowserService::reclaim() {
    std::shared_ptr<const Snapshot> retired;
    {
        std::lock_guard lock(state_->mutex);
        if (state_->ready != state_->generation)
            retired = std::move(state_->snapshot);
    }
}
Result<BrowserSubmission> DirectoryBrowserService::query(MetadataQuery request) {
    auto state = state_;
    std::lock_guard lock(state->mutex);
    state->stop.request_stop();
    state->stop = {};
    const auto generation = ++state->generation;
    const auto superseded = state->stop.get_token();
    auto task = tasks_.start(
        TaskType::BrowseArchive,
        [state, generation, superseded,
         request = std::move(request)](TaskContext& context) -> Result<void> {
            std::stop_source stop;
            std::stop_callback taskStop(context.cancellation(), [&] { stop.request_stop(); });
            std::stop_callback viewStop(superseded, [&] { stop.request_stop(); });
            const auto path = pathFromUtf8(request.folder);
            if (!path.empty() && !path.is_absolute())
                return std::unexpected(ArchiveError{ArchiveErrorCode::UnsupportedOperation,
                                                    "Directory path must be absolute",
                                                    {},
                                                    path});
            if (stop.stop_requested())
                return std::unexpected(cancelled());
            auto entries = path.empty() ? platform::directoryRoots()
                                        : DirectoryService::scanChildren(path, stop.get_token());
            if (!entries)
                return std::unexpected(entries.error());
            auto snapshot = std::make_shared<Snapshot>();
            const auto search = foldMetadataText(request.search);
            constexpr std::uint64_t maxBytes = 256ULL * 1024 * 1024;
            std::uint64_t identity = 0;
            for (auto& entry : *entries) {
                if (stop.stop_requested())
                    return std::unexpected(cancelled());
                const auto id = ++identity;
                if (request.foldersOnly && !entry.directory)
                    continue;
                auto folded = foldMetadataText(entry.name);
                if (!search.empty() && folded.find(search) == std::u16string::npos)
                    continue;
                Item item;
                item.folded = std::move(folded);
                item.row.identity = id;
                item.row.folder = entry.directory;
                item.row.name = std::move(entry.name);
                item.row.entry.path = pathToUtf8(entry.path);
                item.row.entry.type = entry.directory ? EntryType::Directory : entry.type;
                item.row.entry.index = MetadataIndex::noEntryIndex;
                item.row.entry.size = entry.size;
                item.row.entry.sizeKnown = entry.type == EntryType::RegularFile;
                item.row.entry.modified = entry.modified;
                const auto bytes = sizeof(Item) + item.folded.size() * 2 + item.row.name.size() +
                                   item.row.entry.path.size();
                if (bytes > maxBytes - snapshot->bytes)
                    return std::unexpected(ArchiveError{ArchiveErrorCode::ResourceLimitExceeded,
                                                        "Directory view exceeds memory budget",
                                                        {},
                                                        path});
                snapshot->bytes += bytes;
                snapshot->items.push_back(std::move(item));
                if (identity % 512 == 0)
                    context.report(request.folder, 0, identity, false);
            }
            std::size_t comparisons = 0;
            try {
                std::sort(snapshot->items.begin(), snapshot->items.end(),
                          [&](const Item& a, const Item& b) {
                              if (++comparisons % 1024 == 0 && stop.stop_requested())
                                  throw SortCancelled{};
                              if (a.row.folder != b.row.folder)
                                  return a.row.folder;
                              int order = 0;
                              const auto compare = [](const auto& left, const auto& right) {
                                  return left < right ? -1 : left > right ? 1 : 0;
                              };
                              switch (request.sortColumn) {
                              case 1:
                                  order = compare(a.row.entry.size, b.row.entry.size);
                                  break;
                              case 2:
                                  order = compare(a.row.entry.type, b.row.entry.type);
                                  break;
                              case 3:
                                  order = compare(a.row.entry.modified, b.row.entry.modified);
                                  break;
                              default:
                                  break;
                              }
                              if (!order)
                                  order = compare(a.folded, b.folded);
                              if (!order)
                                  order = compare(a.row.name, b.row.name);
                              return request.descending ? order > 0 : order < 0;
                          });
            } catch (const SortCancelled&) {
                return std::unexpected(cancelled());
            }
            auto result = std::make_shared<BrowserTaskResult>();
            result->directory = true;
            result->query = generation;
            result->page.total = snapshot->items.size();
            result->entryCount = snapshot->items.size();
            result->indexBytes = snapshot->bytes;
            std::shared_ptr<const Snapshot> retired;
            {
                std::lock_guard guard(state->mutex);
                if (generation != state->generation || stop.stop_requested())
                    return std::unexpected(cancelled());
                retired = std::move(state->snapshot);
                state->snapshot = std::move(snapshot);
                state->ready = generation;
                state->taskStop = context.cancellation();
            }
            context.publishBrowserResult(std::move(result));
            return {};
        });
    if (!task)
        return std::unexpected(task.error());
    return BrowserSubmission{*task, 0, generation, 0};
}
Result<TaskId> DirectoryBrowserService::page(std::uint64_t query, std::uint64_t offset,
                                             std::size_t rows, std::size_t bytes) {
    auto state = state_;
    // Resolve/copy the page on the task, not on the FFI caller.
    return tasks_.start(
        TaskType::BrowseArchive,
        [state, query, offset, rows, bytes](TaskContext& context) -> Result<void> {
            std::shared_ptr<const Snapshot> snapshot;
            CancellationToken viewStop;
            {
                std::lock_guard lock(state->mutex);
                if (query != state->generation || query != state->ready ||
                    state->taskStop.stop_requested())
                    return std::unexpected(cancelled());
                snapshot = state->snapshot;
                viewStop = state->stop.get_token();
            }
            if (!snapshot)
                return std::unexpected(cancelled());
            auto result = std::make_shared<BrowserTaskResult>();
            result->directory = true;
            result->query = query;
            result->page.offset = offset;
            result->page.total = snapshot->items.size();
            for (auto i = offset; i < snapshot->items.size() && result->page.rows.size() < rows;
                 ++i) {
                if (context.cancellation().stop_requested() || viewStop.stop_requested())
                    return std::unexpected(cancelled());
                const auto& row = snapshot->items[static_cast<std::size_t>(i)].row;
                const auto cost =
                    MetadataIndex::rowWireBytes + row.name.size() + row.entry.path.size();
                if (cost > bytes - result->page.bytes) {
                    if (result->page.rows.empty())
                        return std::unexpected(ArchiveError{ArchiveErrorCode::ResourceLimitExceeded,
                                                            "Directory row exceeds page budget",
                                                            {},
                                                            {}});
                    break;
                }
                result->page.rows.push_back(row);
                result->page.bytes += cost;
            }
            context.publishBrowserResult(std::move(result));
            return {};
        });
}
} // namespace ananarchiver::application
