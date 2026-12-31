#pragma once
#include <filesystem>
#include <memory>
namespace ananarchiver::application {
class ExportStoreLock {
  public:
    virtual ~ExportStoreLock() = default;
};
std::filesystem::path exportIoPath(const std::filesystem::path& path);
std::unique_ptr<ExportStoreLock> lockExportStore(const std::filesystem::path& path);
// Best-effort OS sharing check before deleting any part of an expired export.
bool exportFileIdle(const std::filesystem::path& path, std::error_code& error);
} // namespace ananarchiver::application
