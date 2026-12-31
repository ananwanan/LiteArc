#include "../platform/export_store_lock.h"
#include <ananarchiver/application/temp_file_manager.h>

#include <algorithm>
#include <cstdio>
#include <iostream>
#include <limits>
#include <random>
#include <utility>

namespace ananarchiver::application {
namespace {
// Empty exports still consume directory space and cannot grow metadata without
// using quota. File payload is charged by logical size (including sparse files).
constexpr std::uint64_t rootBytes = 4096;
std::uint64_t measuredBytes(const std::filesystem::path& root, bool checkIdle = false) {
    const auto io = exportIoPath(root);
    std::error_code error;
    const auto status = std::filesystem::symlink_status(io, error);
    if (status.type() == std::filesystem::file_type::not_found)
        return 0;
    if (error)
        throw std::filesystem::filesystem_error("Could not inspect private export", io, error);
    if (!std::filesystem::is_directory(status) || std::filesystem::is_symlink(status))
        throw std::filesystem::filesystem_error("Private export is not a real directory", io,
                                                std::make_error_code(std::errc::invalid_argument));
    std::uint64_t bytes = rootBytes;
    std::size_t visited = 0;
    for (auto it = std::filesystem::recursive_directory_iterator(io);
         it != std::filesystem::recursive_directory_iterator{}; ++it) {
        if (++visited > 100000 || it.depth() > 256)
            throw std::filesystem::filesystem_error(
                "Private export traversal limit", io,
                std::make_error_code(std::errc::value_too_large));
        const auto child = it->symlink_status();
        if (std::filesystem::is_symlink(child)) {
            it.disable_recursion_pending();
            continue;
        }
        if (!std::filesystem::is_regular_file(child))
            continue;
        const auto size = it->file_size();
        if (size > std::numeric_limits<std::uint64_t>::max() - bytes)
            throw std::filesystem::filesystem_error(
                "Private export size overflow", io,
                std::make_error_code(std::errc::value_too_large));
        bytes += size;
        if (checkIdle && !exportFileIdle(it->path(), error))
            throw std::filesystem::filesystem_error("Private export is still in use", io, error);
    }
    return bytes;
}
bool exportName(const std::filesystem::path& path) {
    const auto name = path.filename().string();
    return name.starts_with("export-") && name.size() > 7 &&
           std::all_of(name.begin() + 7, name.end(), [](char c) { return c >= '0' && c <= '9'; });
}
} // namespace

TempFileManager::TempFileManager(std::filesystem::path temporaryParent, bool durable,
                                 std::uint64_t maxBytes, std::chrono::seconds retention)
    : temporaryParent_(std::move(temporaryParent)), durable_(durable), maxBytes_(maxBytes),
      retention_(retention) {
    if (durable_) {
        std::filesystem::create_directories(temporaryParent_);
        storeLock_ = lockExportStore(temporaryParent_ / "store.lock");
        // Adopt both legacy export-0..3 and newly generated private roots.
        for (const auto& entry : std::filesystem::directory_iterator(temporaryParent_)) {
            if (!exportName(entry.path()) || !std::filesystem::is_directory(entry.symlink_status()))
                continue;
            const auto age =
                std::max(std::filesystem::file_time_type::duration::zero(),
                         std::filesystem::file_time_type::clock::now() - entry.last_write_time());
            const auto remaining =
                retention_ - std::chrono::duration_cast<std::chrono::seconds>(age);
            Root root{std::chrono::steady_clock::now() +
                      std::max(remaining, std::chrono::seconds{0})};
            root.handedOff = root.restored = true;
            root.bytes = measuredBytes(entry.path());
            roots_.emplace(entry.path(), root);
        }
    }
    worker_ = std::jthread([this](std::stop_token stop) { clean(stop); });
}

TempFileManager::~TempFileManager() {
    worker_.request_stop();
    changed_.notify_all();
    worker_.join();
}

Result<std::filesystem::path> TempFileManager::create() {
    std::unique_lock lock(mutex_);
    while (cleanOne(lock, false)) {
    }
    std::uint64_t available = maxBytes_;
    for (const auto& [path, root] : roots_)
        available -= std::min(available, root.bytes);
    if (available <= rootBytes)
        return std::unexpected(ArchiveError{
            ArchiveErrorCode::ResourceLimitExceeded,
            "Temporary export byte budget exhausted; unused files are cleaned automatically",
            {},
            {}});
    const auto parent =
        temporaryParent_.empty() ? std::filesystem::temp_directory_path() : temporaryParent_;
    std::filesystem::path path;
    std::error_code error;
    for (int i = 0; i < 32; ++i) {
        const auto name = (durable_ ? "export-" : "AnAnArchiver-export-") +
                          std::to_string(std::random_device{}()) +
                          std::to_string(std::random_device{}());
        auto candidate = parent / name;
        if (std::filesystem::create_directory(exportIoPath(candidate), error)) {
            path = std::move(candidate);
            break;
        }
        if (error && error != std::errc::file_exists)
            break;
        error.clear();
    }
    if (path.empty())
        return std::unexpected(ArchiveError{ArchiveErrorCode::IoError,
                                            "Could not create private export directory",
                                            error.message(), parent});
    try {
        std::filesystem::permissions(exportIoPath(path), std::filesystem::perms::owner_all);
        Root root{std::chrono::steady_clock::now() + retention_};
        root.bytes = rootBytes;
        roots_.emplace(path, root);
    } catch (...) {
        std::filesystem::remove(exportIoPath(path), error);
        throw;
    }
    changed_.notify_all();
    return path;
}

Result<std::uint64_t> TempFileManager::begin(const std::filesystem::path& path) {
    std::unique_lock lock(mutex_);
    while (cleanOne(lock, false)) {
    }
    const auto found = roots_.find(path);
    if (found == roots_.end() || found->second.cleaning || found->second.handedOff ||
        found->second.restored || found->second.writing || found->second.discarded)
        return std::unexpected(ArchiveError{
            ArchiveErrorCode::UnsupportedOperation, "Private export is not writable", {}, path});
    std::uint64_t available = maxBytes_;
    for (auto& [other, root] : roots_) {
        if (!root.writing && !root.cleaning)
            root.bytes = measuredBytes(other);
        available -= std::min(available, root.bytes);
    }
    if (!available)
        return std::unexpected(ArchiveError{
            ArchiveErrorCode::ResourceLimitExceeded,
            "Temporary export byte budget exhausted; unused files are cleaned automatically",
            {},
            path});
    // Concurrent tasks cannot each spend the same free space. On completion the
    // reservation shrinks to actual bytes; failed/locked cleanup remains charged.
    found->second.bytes += available;
    found->second.writing = true;
    found->second.expires = std::chrono::steady_clock::time_point::max();
    return available;
}

void TempFileManager::finish(const std::filesystem::path& path) noexcept {
    std::lock_guard lock(mutex_);
    const auto found = roots_.find(path);
    if (found == roots_.end())
        return;
    try {
        found->second.bytes = measuredBytes(path);
    } catch (...) {
        // Keep the reservation if the filesystem cannot be measured.
        std::fputs("LiteArc could not measure temporary export; retaining byte reservation\n",
                   stderr);
    }
    found->second.writing = false;
    found->second.expires = std::chrono::steady_clock::now() +
                            (found->second.discarded ? std::chrono::seconds{0} : retention_);
    changed_.notify_all();
}

bool TempFileManager::handoff(const std::filesystem::path& root) {
    std::lock_guard lock(mutex_);
    const auto found = roots_.find(root);
    if (found == roots_.end() || found->second.cleaning || found->second.writing ||
        found->second.discarded)
        return false;
    std::filesystem::last_write_time(exportIoPath(root),
                                     std::filesystem::file_time_type::clock::now());
    found->second.handedOff = true;
    found->second.expires = std::chrono::steady_clock::now() + retention_;
    changed_.notify_all();
    return true;
}

bool TempFileManager::writable(const std::filesystem::path& root) {
    std::lock_guard lock(mutex_);
    const auto found = roots_.find(root);
    return found != roots_.end() && !found->second.cleaning && !found->second.handedOff &&
           !found->second.restored && !found->second.writing && !found->second.discarded;
}

std::vector<std::filesystem::path> TempFileManager::retainedRoots() {
    std::lock_guard lock(mutex_);
    std::vector<std::filesystem::path> paths;
    for (const auto& [path, root] : roots_)
        if (root.handedOff || root.attempts >= 3)
            paths.push_back(path);
    return paths;
}

void TempFileManager::discard(const std::filesystem::path& root) {
    retain(root, std::chrono::seconds{0});
}

bool TempFileManager::hold(const std::filesystem::path& root) {
    std::lock_guard lock(mutex_);
    const auto found = roots_.find(root);
    if (found == roots_.end() || found->second.cleaning || found->second.writing ||
        found->second.discarded)
        return false;
    if (found->second.handedOff) {
        std::filesystem::last_write_time(exportIoPath(root),
                                         std::filesystem::file_time_type::clock::now());
        found->second.expires = std::chrono::steady_clock::now() + retention_;
    } else {
        found->second.expires = std::chrono::steady_clock::time_point::max();
    }
    changed_.notify_all();
    return true;
}

void TempFileManager::retain(const std::filesystem::path& root, std::chrono::seconds lifetime) {
    std::lock_guard lock(mutex_);
    const auto found = roots_.find(root);
    if (found == roots_.end() || found->second.cleaning)
        return;
    found->second.handedOff = false;
    found->second.discarded = lifetime <= std::chrono::seconds{0};
    found->second.attempts = 0;
    found->second.expires = std::chrono::steady_clock::now() + lifetime;
    changed_.notify_all();
}

std::vector<ArchiveError> TempFileManager::takeCleanupErrors() {
    std::lock_guard lock(mutex_);
    return std::exchange(cleanupErrors_, {});
}

bool TempFileManager::cleanOne(std::unique_lock<std::mutex>& lock, bool stopping) {
    const auto now = std::chrono::steady_clock::now();
    auto selected = std::find_if(roots_.begin(), roots_.end(), [&](const auto& item) {
        const auto& root = item.second;
        return !root.cleaning && !root.writing &&
               (stopping ? !root.handedOff : root.expires <= now);
    });
    if (selected == roots_.end())
        return false;
    const auto path = selected->first;
    selected->second.cleaning = true;
    lock.unlock();
    std::error_code error;
    try {
        measuredBytes(path, true); // Probe every file before removing any sibling.
        std::filesystem::remove_all(exportIoPath(path), error);
    } catch (const std::filesystem::filesystem_error& failure) {
        error = failure.code();
    } catch (...) {
        error = std::make_error_code(std::errc::io_error);
    }
    lock.lock();
    selected = roots_.find(path);
    if (!error || stopping) {
        if (error)
            std::clog << "LiteArc temporary cleanup deferred: " << path << ": " << error.message()
                      << '\n';
        roots_.erase(selected);
    } else {
        auto& root = selected->second;
        root.cleaning = false;
        root.attempts = std::min(root.attempts + 1, 3);
        // Never abandon locked output after three tries. It becomes reclaimable
        // automatically once the external application closes its handles.
        root.expires = std::chrono::steady_clock::now() + std::chrono::seconds{1};
        if (root.attempts == 3 && !root.handedOff) {
            std::erase_if(cleanupErrors_, [&](const ArchiveError& e) { return e.path == path; });
            if (cleanupErrors_.size() >= 16)
                cleanupErrors_.erase(cleanupErrors_.begin());
            cleanupErrors_.push_back({ArchiveErrorCode::CleanupFailed,
                                      "Temporary cleanup deferred; background cleanup will retry",
                                      error.message(), path});
        }
        if (root.attempts == 3)
            root.expires =
                std::chrono::steady_clock::now() +
                std::max(std::chrono::seconds{1}, std::min(retention_, std::chrono::seconds{30}));
    }
    return true;
}

void TempFileManager::clean(std::stop_token stop) {
    std::unique_lock lock(mutex_);
    while (true) {
        if (cleanOne(lock, stop.stop_requested()))
            continue;
        if (stop.stop_requested())
            return;
        auto next = std::chrono::steady_clock::time_point::max();
        for (const auto& [path, root] : roots_)
            if (!root.writing && !root.cleaning)
                next = std::min(next, root.expires);
        if (next == std::chrono::steady_clock::time_point::max())
            changed_.wait(lock);
        else
            changed_.wait_until(lock, next);
    }
}
} // namespace ananarchiver::application
