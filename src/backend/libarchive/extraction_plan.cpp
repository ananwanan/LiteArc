#include "extraction_plan.h"
#include "read_session.h"
#include <ananarchiver/unicode.h>
#include <iterator>

namespace ananarchiver::reader_detail {

using detail::OutputKind;

std::string outputKey(const std::filesystem::path& path) {
    const auto utf8 = path.generic_u8string();
    std::string key{utf8.begin(), utf8.end()};
#ifdef _WIN32
    // Windows' native lookup catches further Unicode case aliases. Folding
    // ASCII here also catches ordinary duplicate names before disk commits.
    for (auto& c : key) {
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
    }
#endif
    return key;
}

std::filesystem::path ExtractionPlan::redirected(const std::filesystem::path& original) {
    auto prefix = original;
    while (!prefix.empty()) {
        const auto alias = directoryAliases.find(outputKey(prefix));
        if (alias != directoryAliases.end()) {
            auto result = alias->second;
            auto suffix = original.begin();
            std::advance(suffix, std::distance(prefix.begin(), prefix.end()));
            for (; suffix != original.end(); ++suffix)
                result /= *suffix;
            return result;
        }
        prefix = prefix.parent_path();
    }
    return original;
}

Result<std::filesystem::path>
ExtractionPlan::availableRename(const std::filesystem::path& relative) {
    for (unsigned suffix = 1; suffix <= 10'000; ++suffix) {
        auto allowed = interrupted();
        if (!allowed)
            return std::unexpected(std::move(allowed.error()));
        auto candidate = relative.parent_path() /
                         pathFromUtf8(pathToUtf8(relative.stem()) + " (" + std::to_string(suffix) +
                                      ")" + pathToUtf8(relative.extension()));
        auto candidateStatus = output->status(candidate);
        if (!candidateStatus)
            return std::unexpected(std::move(candidateStatus.error()));
        const auto key = outputKey(candidate);
        if (candidateStatus->kind == OutputKind::Missing && !plannedPaths.contains(key) &&
            !requiredDirectories.contains(key)) {
            return candidate;
        }
    }
    return std::unexpected(makeError(ArchiveErrorCode::ResourceLimitExceeded,
                                     "Could not find an available renamed output", path));
}

Result<bool> ExtractionPlan::resolveDirectoryParents(const ArchiveEntry& entry,
                                                     const std::filesystem::path& original) {
    auto possibleSkipped = original;
    while (!possibleSkipped.empty()) {
        if (skippedDirectories.contains(outputKey(possibleSkipped)))
            return true;
        possibleSkipped = possibleSkipped.parent_path();
    }
    auto originalPrefix = std::filesystem::path{};
    const auto parentPath = entry.type == EntryType::Directory ? original : original.parent_path();
    for (const auto& component : parentPath) {
        originalPrefix /= component;
        const auto actualPrefix = redirected(originalPrefix);
        auto existing = output->status(actualPrefix);
        if (!existing)
            return std::unexpected(std::move(existing.error()));
        auto planned = plannedPaths.find(outputKey(actualPrefix));
        if (planned != plannedPaths.end()) {
            const auto type = plan[planned->second].entry.type;
            if (type == EntryType::Symlink || type == EntryType::Hardlink) {
                return std::unexpected(makeError(ArchiveErrorCode::UnsafePath,
                                                 "An archive link cannot be an output ancestor",
                                                 path));
            }
            existing->kind =
                type == EntryType::Directory ? OutputKind::Directory : OutputKind::RegularFile;
        }
        if (existing->kind != OutputKind::RegularFile)
            continue;
        ArchiveEntry directoryEntry;
        directoryEntry.path = pathToUtf8(originalPrefix);
        directoryEntry.index = entry.index;
        directoryEntry.type = EntryType::Directory;
        auto policy = request.overwrite;
        if (policy == OverwritePolicy::Ask && request.onConflict) {
            policy = request.onConflict(
                ExtractionConflict{directoryEntry, output->root() / actualPrefix});
            auto continuing = interrupted();
            if (!continuing)
                return std::unexpected(std::move(continuing.error()));
        }
        if (policy == OverwritePolicy::Skip || policy == OverwritePolicy::OverwriteIfNewer) {
            auto space = retain(static_cast<std::uint64_t>(entry.path.size()) + 256U);
            if (!space)
                return std::unexpected(std::move(space.error()));
            skippedDirectories.insert(outputKey(originalPrefix));
            return true;
        }
        if (policy != OverwritePolicy::Rename) {
            return std::unexpected(makeError(ArchiveErrorCode::OutputExists,
                                             "An existing file conflicts with an output directory",
                                             output->root() / actualPrefix));
        }
        auto candidate = availableRename(actualPrefix);
        if (!candidate)
            return std::unexpected(std::move(candidate.error()));
        auto space = retain((static_cast<std::uint64_t>(originalPrefix.native().size()) +
                             static_cast<std::uint64_t>(candidate->native().size())) *
                                sizeof(std::filesystem::path::value_type) +
                            static_cast<std::uint64_t>(entry.path.size()) + 256U);
        if (!space)
            return std::unexpected(std::move(space.error()));
        directoryAliases.emplace(outputKey(originalPrefix), std::move(*candidate));
    }
    return false;
}

} // namespace ananarchiver::reader_detail
