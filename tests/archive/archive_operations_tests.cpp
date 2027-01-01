#include "../security/extraction_fixtures.h"
#include <ananarchiver/libarchive_reader.h>

using namespace extraction_tests;
namespace {
std::string bytes(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
std::vector<ArchiveEntry> entries(ArchiveReader& reader) {
    std::vector<ArchiveEntry> result;
    succeeded(reader.enumerate([&](const auto& e) {
        result.push_back(e);
        return true;
    }),
              "enumerate");
    return result;
}
void formatRoundTrip(FixtureFormat format) {
    TemporaryDirectory temp;
    const auto path = temp.path / "archive.unknown";
    createFixture(path, format,
                  {{"folder/child", "child"},
                   {"folder2/keep", "keep"},
                   {"duplicate", "first"},
                   {"duplicate", "second"},
                   {"empty/", "", EntryType::Directory}});
    auto reader = makeLibArchiveReader();
    auto info = reader->open(path);
    succeeded(info, "content detected open");
    check(info->canDelete, "rewrite capability");
    ExtractionProgress final;
    succeeded(reader->test([&](auto& p) {
        final = p;
        return true;
    }),
              "integrity test");
    check(final.processedEntries == 5 && final.processedBytes == 20, "actual streamed counters");
    DeleteRequest deletion;
    deletion.selectedDirectoryPaths = {"folder", "empty"};
    deletion.selectedIndices = {3};
    succeeded(reader->remove(deletion), "delete implicit folder and duplicate ordinal");
    auto after = reader->open(path);
    succeeded(after, "reopen");
    check(after->format == info->format, "container format changed");
    succeeded(reader->test(), "rewritten integrity");
    auto rows = entries(*reader);
    check(rows.size() == 2 && rows[0].path == "folder2/keep" && rows[1].path == "duplicate" &&
              rows[1].size == 5,
          "directory boundary or duplicate identity lost");
    check(rows[1].modified.has_value(), "timestamp lost");
    deletion.selectedDirectoryPaths.clear();
    deletion.selectedIndices = {0, 1};
    succeeded(reader->remove(deletion), "delete every entry");
    succeeded(reader->open(path), "open empty archive");
    succeeded(reader->test(), "test empty archive");
    check(entries(*reader).empty(), "delete all did not create empty archive");
}
void rollbackAndBudgets() {
    TemporaryDirectory temp;
    const auto path = temp.path / "cancel.zip";
    createFixture(path, FixtureFormat::Zip,
                  {{"large", std::string(1024 * 1024, 'x')}, {"keep", "ok"}});
    auto reader = makeLibArchiveReader();
    succeeded(reader->open(path), "open");
    const auto original = bytes(path);
    DeleteRequest request;
    request.selectedIndices = {1};
    auto cancelled = reader->remove(request, [](auto& p) { return p.processedBytes < 128 * 1024; });
    check(!cancelled && cancelled.error().code == ArchiveErrorCode::Cancelled, "cancel rewrite");
    check(bytes(path) == original, "cancellation changed original");
    check(std::distance(std::filesystem::directory_iterator(temp.path), {}) == 1,
          "temporary output leaked");
    ExtractionLimits limits;
    limits.maxTotalBytes = 128 * 1024;
    auto limited = reader->test({}, {}, limits);
    check(!limited && limited.error().code == ArchiveErrorCode::ResourceLimitExceeded,
          "test payload budget");
    request.limits = limits;
    limited = reader->remove(request);
    check(!limited && bytes(path) == original, "rewrite budget changed original");
    request = {};
    auto empty = reader->remove(request);
    check(!empty && bytes(path) == original, "empty selection deleted archive");
    request.selectedIndices = {99};
    check(!reader->remove(request) && bytes(path) == original, "invalid ordinal changed archive");
    std::stop_source stop;
    stop.request_stop();
    auto stopped = reader->test({}, stop.get_token());
    check(!stopped && stopped.error().code == ArchiveErrorCode::Cancelled, "test cancellation");
}
void corruptPayload() {
    TemporaryDirectory temp;
    const auto path = temp.path / "broken.zip";
    const std::string payload = "unique-payload-for-integrity-validation";
    createFixture(path, FixtureFormat::Zip, {{"payload", payload}, {"keep", "ok"}});
    auto data = bytes(path);
    const auto offset = data.find(payload);
    check(offset != std::string::npos, "locate stored fixture payload");
    data[offset] ^= 1;
    {
        std::ofstream out(path, std::ios::binary);
        out.write(data.data(), static_cast<std::streamsize>(data.size()));
    }
    auto reader = makeLibArchiveReader();
    succeeded(reader->open(path), "corrupt payload still has readable metadata");
    auto test = reader->test();
    check(!test && test.error().code == ArchiveErrorCode::CorruptedArchive,
          "CRC damage not detected");
    DeleteRequest request;
    request.selectedIndices = {0};
    check(!reader->remove(request), "deleted corrupt payload bypassed validation");
    check(bytes(path) == data, "failed rewrite changed original");
    RenameRequest rename;
    rename.selectedIndex = 1;
    rename.newName = "renamed";
    check(!reader->rename(rename) && bytes(path) == data,
          "rename bypassed corrupt retained payload or changed original");
}
void passwordsAndReadOnly() {
    TemporaryDirectory temp;
    const auto path = temp.path / "encrypted.zip";
    createFixture(path, FixtureFormat::Zip, {{"secret", "secret"}}, true);
    auto reader = makeLibArchiveReader();
    succeeded(reader->open(path), "open encrypted metadata");
    auto result = reader->test();
    check(!result && result.error().code == ArchiveErrorCode::PasswordRequired, "missing password");
    succeeded(reader->open(path, "incorrect"), "open wrong password metadata");
    result = reader->test();
    check(!result && result.error().code == ArchiveErrorCode::WrongPassword, "wrong password");
    auto info = reader->open(path, "test-only-passphrase");
    succeeded(info, "open password");
    check(!info->canDelete, "encrypted rewrite advertised");
    succeeded(reader->test(), "test encrypted payload");
    auto original = bytes(path);
    DeleteRequest deletion;
    deletion.selectedIndices = {0};
    check(!reader->remove(deletion) && bytes(path) == original, "encryption was silently removed");
    const auto raw = temp.path / "raw.gz";
    createFixture(raw, FixtureFormat::Gzip, {{"data", "payload"}});
    info = reader->open(raw);
    succeeded(info, "raw gzip open");
    check(!info->canDelete, "raw gzip rewrite advertised");
    succeeded(reader->test(), "raw gzip integrity");
    original = bytes(raw);
    check(!reader->remove(deletion) && bytes(raw) == original, "read-only format overwritten");
}
void directoriesAndUnsafePaths() {
    TemporaryDirectory temp;
    const auto path = temp.path / "directory.tar";
    createFixture(
        path, FixtureFormat::Tar,
        {{"dir/child", "child"}, {"dir/", "", EntryType::Directory}, {"dir2/keep", "keep"}});
    auto reader = makeLibArchiveReader();
    succeeded(reader->open(path), "open");
    DeleteRequest deletion;
    deletion.selectedIndices = {1};
    succeeded(reader->remove(deletion), "resolve directory before its children");
    succeeded(reader->open(path), "reopen");
    check(entries(*reader).size() == 1, "child preceding directory not deleted");
    createFixture(path, FixtureFormat::Tar, {{"../escape", "bad"}, {"keep", "safe"}});
    succeeded(reader->open(path), "unsafe metadata open");
    const auto original = bytes(path);
    deletion.selectedIndices = {1};
    const auto rejected = reader->remove(deletion);
    check(!rejected && rejected.error().code == ArchiveErrorCode::UnsafePath,
          "unsafe rewrite path accepted");
    check(bytes(path) == original, "unsafe rewrite replaced original");
}

void unicodeAndSparse() {
    TemporaryDirectory temp;
    const auto path = temp.path / "unicode.zip";
    const std::string name = "隐式/子目录/可可🐄🐈.txt";
    createFixture(path, FixtureFormat::Zip, {{name, "kept payload"}, {"remove", "remove"}});
    auto reader = makeLibArchiveReader();
    succeeded(reader->open(path), "Unicode open");
    DeleteRequest deletion;
    deletion.selectedIndices = {1};
    succeeded(reader->remove(deletion), "rewrite Unicode entry");
    succeeded(reader->open(path), "Unicode reopen");
    auto rows = entries(*reader);
    check(rows.size() == 1 && rows[0].path == name, "Unicode pathname lost");
    ExtractionRequest extract;
    extract.destination = temp.path / "output";
    succeeded(reader->extract(extract), "extract rewritten Unicode payload");
    check(bytes(extract.destination / pathFromUtf8(name)) == "kept payload",
          "rewritten payload changed");
    const auto sparse = temp.path / "sparse.tar";
    createSparseFixture(sparse, "sparse", 1024 * 1024, {{500000, "payload"}});
    succeeded(reader->open(sparse), "sparse open");
    succeeded(reader->test(), "sparse integrity");
}

void renameRoundTrip(FixtureFormat format) {
    TemporaryDirectory temp;
    const auto path = temp.path / "rename.bin";
    createFixture(path, format,
                  {{"dir/sub/child", "child"},
                   {"dir2/keep", "keep"},
                   {"duplicate", "first"},
                   {"duplicate", "second"},
                   {"empty/", "", EntryType::Directory}});
    auto reader = makeLibArchiveReader();
    auto info = reader->open(path);
    succeeded(info, "rename open");
    check(info->canRename, "rename capability absent");
    RenameRequest request;
    // ZIP and TAR preserve duplicate ordinals. 7z may reorder its header table,
    // so obtain the actual original ordinal with the distinctive payload size.
    auto before = entries(*reader);
    for (const auto& row : before)
        if (row.path == "duplicate" && row.size == 6)
            request.selectedIndex = row.index;
    check(request.selectedIndex.has_value(), "missing duplicate fixture");
    request.newName = "文件🐈.txt";
    succeeded(reader->rename(request), "rename only selected duplicate");
    succeeded(reader->open(path), "reopen duplicate rename");
    auto rows = entries(*reader);
    bool original = false, renamed = false;
    for (const auto& row : rows) {
        original |= row.path == "duplicate" && row.size == 5;
        renamed |= row.path == request.newName && row.size == 6;
    }
    check(original && renamed && rows.size() == before.size(), "duplicate identity was lost");
    request.selectedIndex.reset();
    request.selectedDirectoryPath = "dir";
    request.newName = "目录🐄";
    succeeded(reader->rename(request), "rename implicit directory subtree");
    succeeded(reader->open(path), "reopen subtree rename");
    request.selectedDirectoryPath = "empty";
    request.newName = "EMPTY";
    succeeded(reader->rename(request), "case-only rename empty folder");
    auto after = reader->open(path);
    succeeded(after, "reopen empty folder rename");
    check(after->format == info->format, "rename changed container");
    succeeded(reader->test(), "renamed archive integrity");
    ExtractionRequest extract;
    extract.destination = temp.path / "output";
    succeeded(reader->extract(extract), "extract renamed archive");
    check(bytes(extract.destination / pathFromUtf8("目录🐄/sub/child")) == "child" &&
              bytes(extract.destination / "dir2/keep") == "keep" &&
              bytes(extract.destination / pathFromUtf8("文件🐈.txt")) == "second" &&
              std::filesystem::is_directory(extract.destination / "EMPTY"),
          "renamed payload, directory boundary or empty folder changed");
}

void renameFailurePreservesOriginal() {
    TemporaryDirectory temp;
    const auto path = temp.path / "rename.zip";
    createFixture(
        path, FixtureFormat::Zip,
        {{"dir/child", std::string(512 * 1024, 'x')}, {"dir2/keep", "keep"}, {"file", "file"}});
    auto reader = makeLibArchiveReader();
    succeeded(reader->open(path), "rename rejection open");
    const auto original = bytes(path);
    RenameRequest request;
    request.selectedDirectoryPath = "dir";
    request.newName = "dir2";
    auto rejected = reader->rename(request);
    check(!rejected && rejected.error().code == ArchiveErrorCode::OutputExists &&
              bytes(path) == original,
          "implicit directory collision overwrote source");
    request.newName = "file";
    rejected = reader->rename(request);
    check(!rejected && rejected.error().code == ArchiveErrorCode::OutputExists &&
              bytes(path) == original,
          "file-directory collision overwrote source");
    for (const auto* invalid : {"", ".", "..", "../escape", "a/b", "a\\b", "C:", "NUL", "tail."}) {
        request.newName = invalid;
        rejected = reader->rename(request);
        check(!rejected && bytes(path) == original, "unsafe filename accepted");
    }
    request.newName = "safe";
    auto cancelled =
        reader->rename(request, [](const auto& p) { return p.processedBytes < 128 * 1024; });
    check(!cancelled && cancelled.error().code == ArchiveErrorCode::Cancelled &&
              bytes(path) == original,
          "cancelled rename changed original");
    request.limits.maxTotalBytes = 128 * 1024;
    auto limited = reader->rename(request);
    check(!limited && limited.error().code == ArchiveErrorCode::ResourceLimitExceeded &&
              bytes(path) == original,
          "rename exceeded resource budget");
    check(std::distance(std::filesystem::directory_iterator(temp.path), {}) == 1,
          "rename leaked temporary output");
    request = {};
    request.selectedIndex = 2;
    request.newName = "dir2";
    rejected = reader->rename(request);
    check(!rejected && rejected.error().code == ArchiveErrorCode::OutputExists &&
              bytes(path) == original,
          "file replaced implicit directory");
    request.selectedIndex = 99;
    request.newName = "safe";
    check(!reader->rename(request) && bytes(path) == original, "unknown ordinal renamed archive");
}

void renameDirectoriesAndUnsupported() {
    TemporaryDirectory temp;
    const auto path = temp.path / "rename.tar";
    auto reader = makeLibArchiveReader();
    createFixture(
        path, FixtureFormat::Tar,
        {{"dir/child", "child"}, {"dir/", "", EntryType::Directory}, {"dir2/keep", "keep"}});
    succeeded(reader->open(path), "open late directory header");
    RenameRequest request;
    request.selectedIndex = 1;
    request.newName = "DIR";
    succeeded(reader->rename(request), "rename children before selected directory header");
    succeeded(reader->open(path), "reopen case-only directory rename");
    auto rows = entries(*reader);
    check(rows[0].path == "DIR/child" && rows[1].path == "DIR/" && rows[2].path == "dir2/keep",
          "directory ordinal rename lost descendants or boundary");
    createFixture(path, FixtureFormat::Tar,
                  {{"./", "", EntryType::Directory}, {"./file", "payload"}});
    succeeded(reader->open(path), "open archive with root directory header");
    request.selectedIndex = 1;
    request.newName = "new";
    succeeded(reader->rename(request), "rename alongside conventional root directory header");
    succeeded(reader->open(path), "reopen root directory header archive");
    rows = entries(*reader);
    check(rows.size() == 2 && rows[0].path == "./" && rows[1].path == "new",
          "rename changed root directory header");
    createFixture(path, FixtureFormat::Tar, {{"dir", "file"}, {"dir/child", "child"}});
    succeeded(reader->open(path), "open ambiguous directory archive");
    auto ambiguousOriginal = bytes(path);
    request.selectedIndex.reset();
    request.selectedDirectoryPath = "dir";
    request.newName = "new";
    auto ambiguous = reader->rename(request);
    check(!ambiguous && ambiguous.error().code == ArchiveErrorCode::UnsupportedOperation &&
              bytes(path) == ambiguousOriginal,
          "directory rename also renamed same-path regular file");
    request.selectedDirectoryPath.reset();
    for (const auto type : {EntryType::Symlink, EntryType::Hardlink}) {
        createFixture(path, FixtureFormat::Tar,
                      {{"target", "payload"}, {"link", "", type, "target"}});
        succeeded(reader->open(path), "open link archive");
        auto original = bytes(path);
        request.selectedIndex = 0;
        request.newName = "renamed";
        auto result = reader->rename(request);
        check(!result && result.error().code == ArchiveErrorCode::UnsupportedOperation &&
                  bytes(path) == original,
              "rename silently broke link dependency");
    }
    createFixture(path, FixtureFormat::Zip, {{"secret", "secret"}}, true);
    succeeded(reader->open(path, "test-only-passphrase"), "encrypted rename open");
    auto original = bytes(path);
    check(!reader->rename(request) && bytes(path) == original, "rename removed encryption");
    createFixture(path, FixtureFormat::Gzip, {{"raw", "payload"}});
    succeeded(reader->open(path), "raw rename open");
    original = bytes(path);
    check(!reader->rename(request) && bytes(path) == original, "rename converted read-only format");
    createFixture(path, FixtureFormat::Tar, {{"../escape", "bad"}, {"safe", "good"}});
    succeeded(reader->open(path), "unsafe source rename open");
    original = bytes(path);
    request.selectedIndex = 1;
    check(!reader->rename(request) && bytes(path) == original, "rename retained unsafe pathname");
}
} // namespace
int main() {
    initializeFixtureLocale();
    Tests tests;
    for (auto format :
         {FixtureFormat::Zip, FixtureFormat::SevenZip, FixtureFormat::Tar, FixtureFormat::TarGzip})
        tests.run("format round trip " + std::to_string(static_cast<int>(format)),
                  [=] { formatRoundTrip(format); });
    tests.run("cancellation, budgets and original preservation", rollbackAndBudgets);
    tests.run("CRC corruption and rewrite rollback", corruptPayload);
    tests.run("password testing and read-only archives", passwordsAndReadOnly);
    tests.run("directory header ordering, boundaries and unsafe paths", directoriesAndUnsafePaths);
    tests.run("Unicode rewrite content and sparse integrity", unicodeAndSparse);
    for (auto format :
         {FixtureFormat::Zip, FixtureFormat::SevenZip, FixtureFormat::Tar, FixtureFormat::TarGzip})
        tests.run("rename round trip " + std::to_string(static_cast<int>(format)),
                  [=] { renameRoundTrip(format); });
    tests.run("rename conflicts, invalid names, cancellation and rollback",
              renameFailurePreservesOriginal);
    tests.run("rename explicit directories and unsupported dependencies",
              renameDirectoriesAndUnsupported);
    return tests.finish();
}
