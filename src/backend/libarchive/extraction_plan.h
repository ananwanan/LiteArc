#pragma once

#include "../../core/filesystem/safe_output.h"
#include <ananarchiver/extraction.h>
#include <functional>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace ananarchiver::reader_detail {

std::string outputKey(const std::filesystem::path& path);

struct PlannedOutput {
    ArchiveEntry entry;
    std::filesystem::path relative;
    std::filesystem::path linkTarget;
    std::string stagedName;
    bool replace = false;
};

// Tracks output names and directory conflict decisions while payloads are staged.
// The extraction owns the transaction, resource budget and cancellation checks.
class ExtractionPlan {
  public:
    ExtractionPlan(detail::SafeOutput& destination, const ExtractionRequest& request,
                   const std::filesystem::path& path,
                   std::function<Result<void>(std::uint64_t)> retain,
                   std::function<Result<void>()> interrupted)
        : output(&destination), request(request), path(path), retain(std::move(retain)),
          interrupted(std::move(interrupted)) {}

    std::filesystem::path redirected(const std::filesystem::path& original);
    Result<std::filesystem::path> availableRename(const std::filesystem::path& relative);
    Result<bool> resolveDirectoryParents(const ArchiveEntry& entry,
                                         const std::filesystem::path& original);

    std::vector<PlannedOutput> plan;
    std::unordered_map<std::string, std::size_t> plannedPaths;
    std::unordered_set<std::string> requiredDirectories;

  private:
    detail::SafeOutput* output;
    const ExtractionRequest& request;
    const std::filesystem::path& path;
    std::function<Result<void>(std::uint64_t)> retain;
    std::function<Result<void>()> interrupted;
    std::unordered_map<std::string, std::filesystem::path> directoryAliases;
    std::unordered_set<std::string> skippedDirectories;
};

} // namespace ananarchiver::reader_detail
