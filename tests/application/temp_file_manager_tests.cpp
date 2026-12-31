#include "../security/extraction_fixtures.h"
#include <ananarchiver/application/archive_service.h>
#include <ananarchiver/application/temp_file_manager.h>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#endif
using namespace extraction_tests;
using namespace ananarchiver::application;
using namespace std::chrono_literals;
namespace {
template <class T> T value(Result<T> result) {
    succeeded(result, "Temporary export operation");
    return std::move(*result);
}
void gone(const std::filesystem::path& path) {
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    while (std::filesystem::exists(path) && std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for(10ms);
    check(!std::filesystem::exists(path), "Automatic cleanup did not remove idle export");
}
void quota() {
    TemporaryDirectory temp;
    TempFileManager manager(temp.path, true, 65536);
    for (int i = 0; i < 12; ++i) {
        const auto root = value(manager.create());
        check(value(manager.begin(root)) >= 512, "Small export has insufficient budget");
        check(!manager.create(), "Concurrent reservation spent the same byte budget");
        check(!manager.begin(root), "Concurrent writers accepted for one root");
        std::ofstream(root / "file") << std::string(512, 'x');
        manager.finish(root);
        check(manager.handoff(root), "Handoff failed");
    }
    check(manager.retainedRoots().size() == 12, "Still capped at four exports");
    const auto last = value(manager.create());
    check(value(manager.begin(last)) == 6144, "Actual completed sizes were not accounted");
    std::ofstream(last / "file") << std::string(6144, 'x');
    manager.finish(last);
    check(manager.handoff(last), "Last handoff failed");
    const auto full = manager.create();
    check(!full && full.error().code == ArchiveErrorCode::ResourceLimitExceeded,
          "Total byte limit was not enforced");
    manager.discard(last);
    gone(last);
    const auto replacement = value(manager.create());
    check(value(manager.begin(replacement)) == 6144, "Deleted output did not release quota");
    manager.discard(replacement);
    check(std::filesystem::exists(replacement), "Discard deleted active worker output");
    manager.finish(replacement);
    gone(replacement);
}
void expiry() {
    TemporaryDirectory temp;
    TempFileManager manager(temp.path, true, 65536, 1s);
    const auto nested = value(manager.create());
    value(manager.begin(nested));
    std::ofstream(nested / "nested.zip") << "nested";
    manager.finish(nested);
    check(manager.hold(nested), "Could not hold nested archive");
    const auto external = value(manager.create());
    value(manager.begin(external));
    std::ofstream(external / "file") << "external";
    manager.finish(external);
    check(manager.handoff(external), "Could not hand off");
    std::this_thread::sleep_for(600ms);
    check(manager.hold(external), "Could not renew external grace");
    std::this_thread::sleep_for(600ms);
    check(std::filesystem::exists(external), "Reuse did not renew grace");
    gone(external);
    check(std::filesystem::exists(nested / "nested.zip"), "Active nested archive expired");
    check(!manager.hold(external), "Deleted root remained usable");
    manager.discard(nested);
    gone(nested);
}
void extractionBudget() {
    TemporaryDirectory temp;
    const auto source = temp.path / "source.zip";
    createFixture(source, FixtureFormat::Zip, {{"oversize.txt", std::string(256, 'x')}});
    TempFileManager manager(temp.path / "exports", true, 4096 + 128);
    TaskManager tasks;
    ArchiveService archives(tasks);
    const auto root = value(manager.create());
    ExtractionRequest request;
    request.destination = root;
    const auto task = value(archives.extract(source, request, {}, &manager));
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    auto snapshot = tasks.snapshot(task);
    while (snapshot->state != TaskState::Failed && snapshot->state != TaskState::Succeeded &&
           std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(5ms);
        snapshot = tasks.snapshot(task);
    }
    check(snapshot->state == TaskState::Failed && snapshot->error &&
              snapshot->error->code == ArchiveErrorCode::ResourceLimitExceeded,
          "Real extraction bypassed the shared byte budget");
    check(!std::filesystem::exists(root / "oversize.txt"), "Oversize output was not rolled back");
    check(value(manager.begin(root)) == 128, "Failed extraction leaked its reservation");
    manager.finish(root);
    manager.discard(root);
    gone(root);
}
void restart() {
    TemporaryDirectory temp;
    std::vector<std::filesystem::path> roots;
    {
        TempFileManager manager(temp.path, true, 65536);
        for (int i = 0; i < 8; ++i) {
            const auto root = value(manager.create());
            check(manager.handoff(root), "Handoff before restart failed");
            roots.push_back(root);
        }
    }
    std::filesystem::last_write_time(roots.front(),
                                     std::filesystem::file_time_type::clock::now() - 1h);
    const auto unrelated = temp.path / "export-backup";
    std::filesystem::create_directory(unrelated);
    const auto outside = temp.path / "outside";
    std::filesystem::create_directory(outside);
    std::ofstream(outside / "keep") << "must survive";
    std::error_code ec;
    std::filesystem::create_directory_symlink(outside, temp.path / "export-123", ec);
    {
        TempFileManager manager(temp.path, true, 65536, 60s);
        gone(roots.front());
        check(manager.retainedRoots().size() == 7, "Restart lost dynamic export roots");
        check(std::filesystem::exists(unrelated) && std::filesystem::exists(outside / "keep"),
              "Cleanup adopted unrelated directory or followed symlink");
    }
}
#ifdef _WIN32
void busyFiles() {
    TemporaryDirectory temp;
    TempFileManager manager(temp.path, true, 65536, 1s);
    const auto root = value(manager.create());
    value(manager.begin(root));
    std::ofstream(root / "a-idle") << "idle sibling";
    std::ofstream(root / "z-busy") << "busy";
    manager.finish(root);
    const auto handle = CreateFileW((root / "z-busy").c_str(), GENERIC_READ,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                    OPEN_EXISTING, 0, nullptr);
    check(handle != INVALID_HANDLE_VALUE, "Could not open busy fixture");
    manager.handoff(root);
    std::this_thread::sleep_for(4500ms); // More than the former three attempts.
    const bool intact =
        std::filesystem::exists(root / "a-idle") && std::filesystem::exists(root / "z-busy");
    CloseHandle(handle);
    check(intact, "Cleanup partially removed an export still in use");
    gone(root);
}
#endif
} // namespace
int main() {
    Tests tests;
    tests.run("shared byte quota, more than four exports, reservation and cancellation", quota);
    tests.run("automatic expiration, renewal and active nested archive protection", expiry);
    tests.run("real extraction enforces quota, rolls back and settles failed reservations",
              extractionBudget);
    tests.run("restart adopts dynamic roots, reclaims expired data and ignores unrelated paths",
              restart);
#ifdef _WIN32
    tests.run("Windows busy files survive retries and clean automatically after close", busyFiles);
#endif
    return tests.finish();
}
