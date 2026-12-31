#pragma once

#include <ananarchiver/application/browser_service.h>
#include <ananarchiver/application/directory_service.h>

namespace ananarchiver::application {
// Separate filesystem snapshot; no archive identities or selection handles.
// All enumeration, sorting, paging and old-snapshot destruction run on workers.
class DirectoryBrowserService {
  public:
    explicit DirectoryBrowserService(TaskManager& tasks);
    Result<BrowserSubmission> query(MetadataQuery request);
    Result<TaskId> page(std::uint64_t query, std::uint64_t offset, std::size_t rows,
                        std::size_t bytes);
    bool valid(std::uint64_t query) const;
    void close();
    void reclaim(); // engine cleaner, never UI
  private:
    struct State;
    TaskManager& tasks_;
    std::shared_ptr<State> state_;
};
} // namespace ananarchiver::application
