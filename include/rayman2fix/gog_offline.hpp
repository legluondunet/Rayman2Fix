#pragma once
#include "rayman2fix/gog_extractor.hpp"
#include "rayman2fix/extraction_console.hpp"
#include <optional>
namespace r2fix::gog {

// Best-effort preview of innoextract's output. Only display entries that
// match the already validated listing, once per file, across chunk splits.
class ManifestPreview {
public:
    ManifestPreview(const FileSizes& expected, GogInstallConsole& console)
        : expected_(expected), console_(console) {}
    void feed(std::string_view chunk);
private:
    const FileSizes& expected_;
    GogInstallConsole& console_;
    std::set<std::string> seen_;
    std::string partial_;
};

std::string extraction_error(std::string_view phase, const ExtractorResult& result);

// Owns an isolated temporary workspace next to the launcher. The binary
// is deployed only when adjacent EXE candidates need inspecting.
class OfflineWorkspace {
public:
    explicit OfflineWorkspace(const fs::path& root);
    ~OfflineWorkspace();
    OfflineWorkspace(const OfflineWorkspace&) = delete;
    OfflineWorkspace& operator=(const OfflineWorkspace&) = delete;
    Probe probe(const fs::path& candidate,
                const std::function<void(const std::string&)>& log = {});
    // Extracts into an empty directory owned by this workspace.
    // The return path is valid only for the lifetime of the workspace.
    fs::path extract(const fs::path& setup,
                     const std::function<void(const std::string&)>& log = {},
                     GogInstallConsole* console = nullptr);
    static bool available() noexcept;
private:
    fs::path workspace_, executable_;
    unsigned invocation_ = 0;
    ExtractorResult run(const Args& args, std::chrono::seconds timeout,
                        const OutputChunk& on_output = {});
};

struct InventoryEntry {
    fs::path path;
    std::string normalized;
    FileRole classification;
    std::uintmax_t bytes;
};
std::vector<InventoryEntry> inventory(const fs::path& extracted);
void validate_payload(const fs::path& extracted,
                      const std::vector<InventoryEntry>& files);
// Copy only reviewed native game/config paths into the common game staging
// directory. Original wrappers remain in the untouched setup archives.
void stage_payload(const fs::path& extracted, const fs::path& staging,
                   GogInstallConsole* console = nullptr);
inline constexpr auto receipt_name = ".rayman2fix-gog-files.tsv";
bool has_receipt(const fs::path& game);
void write_receipt(const fs::path& staged, GogInstallConsole* console = nullptr);
bool verify_receipt(const fs::path& game, std::string& problem,
                    GogInstallConsole* console = nullptr);
} // namespace r2fix::gog
