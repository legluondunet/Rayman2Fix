#include "rayman2fix/gog_offline.hpp"
#include "rayman2fix/sha256.hpp"
#include "rayman2fix/install_layout.hpp"
#include "rayman2fix/installation_space.hpp"
#include <fstream>
#include <set>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace r2fix::gog {
namespace {
constexpr auto pin = "946bd06d8b3722a791fea4d84f496139eef6faef61640924cb72f5f1998a68e1";
constexpr std::uintmax_t max_bytes = 4ull * 1024 * 1024 * 1024;
constexpr std::size_t max_files = 50000;

bool safe_entry(const fs::path& path) {
    if (fs::is_symlink(path)) return false;
#ifdef _WIN32
    const auto attrs = GetFileAttributesW(path.c_str());
    return attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_REPARSE_POINT);
#else
    return true;
#endif
}
void cleanup(const fs::path& path) noexcept {
    // Only called for a directory this instance successfully created.
    std::error_code ec;
    fs::remove_all(path, ec);
}
} // namespace

bool OfflineWorkspace::available() noexcept {
#if defined(_WIN32) && defined(RAYMAN2FIX_BUNDLED_INNOEXTRACT)
    return true;
#else
    return false;
#endif
}

OfflineWorkspace::OfflineWorkspace(const fs::path& root) {
#if defined(_WIN32) && defined(RAYMAN2FIX_BUNDLED_INNOEXTRACT)
    workspace_ = fs::absolute(root) / "gog.installing";
    if (!safe_entry(root) || !fs::is_directory(root) ||
        !fs::create_directory(workspace_))
        throw std::runtime_error("unsafe or unresolved GOG staging workspace");
    try {
        const auto tool = workspace_ / "tool";
        if (!fs::create_directory(tool))
            throw std::runtime_error("cannot create private extractor directory");
        executable_ = tool / "innoextract.exe";
        const auto resource = FindResourceW(nullptr, MAKEINTRESOURCEW(1111), MAKEINTRESOURCEW(10));
        if (!resource) throw std::runtime_error("missing bundled innoextract");
        const auto bytes = SizeofResource(nullptr, resource);
        const auto loaded = LoadResource(nullptr, resource);
        const auto* payload = loaded ? static_cast<const char*>(LockResource(loaded)) : nullptr;
        if (!payload || bytes != 1218560u)
            throw std::runtime_error("invalid embedded innoextract size");
        Sha256 hash;
        hash.update(payload, bytes);
        if (hash.finish() != pin)
            throw std::runtime_error("embedded innoextract digest mismatch");
        std::ofstream out(executable_, std::ios::binary | std::ios::trunc);
        if (!out) throw std::runtime_error("cannot stage innoextract");
        out.write(payload, bytes);
        out.close();
        if (!out || sha256_file(executable_) != pin)
            throw std::runtime_error("staged innoextract digest mismatch");
    } catch (...) {
        cleanup(workspace_);
        throw;
    }
#else
    (void)root;
    throw std::runtime_error("this build does not contain the GOG extractor");
#endif
}
OfflineWorkspace::~OfflineWorkspace() { if (!workspace_.empty()) cleanup(workspace_); }

ExtractorResult OfflineWorkspace::run(const Args& args, std::chrono::seconds timeout,
                                      const OutputChunk& on_output) {
    const auto capture = workspace_ / ("capture-" + std::to_string(++invocation_));
    if (!fs::create_directory(capture))
        throw std::runtime_error("cannot create private GOG output capture");
    return run_verified_extractor(executable_, pin, args, capture, timeout, on_output);
}

Probe OfflineWorkspace::probe(const fs::path& candidate,
                             const std::function<void(const std::string&)>& log) {
    const auto bounded = [](std::string value) {
        if (value.size()>512) value.resize(512);
        for (auto& ch : value)
            if (static_cast<unsigned char>(ch)<32 || ch==127) ch=' ';
        return value;
    };
    const auto report = [&](const std::string& line) {
        if (log) log("GOG-PROBE: candidate=" + bounded(candidate.filename().u8string()) + " " + line);
    };
    if (!safe_entry(candidate) || !fs::is_regular_file(candidate)) {
        report("status=unsafe-or-unreadable");
        return Probe::unreadable;
    }
    const auto result = run(product_args(candidate), std::chrono::seconds(30));
    report("exit=" + std::to_string(result.exit_code) +
           " stdout=" + bounded(result.output) + " stderr=" + bounded(result.errors));
    if (result.exit_code == 0) {
        if (matches_product(result.output)) {
            report("status=recognized");
            return Probe::rayman2;
        }
        report(result.output.find_first_not_of(" \t\r\n")==std::string::npos
            ? "status=no-product-id" : "status=different-or-invalid-product-id");
        return Probe::unrelated;
    }
    const auto diagnostic = ascii_lower(result.errors + "\n" + result.output);
    if (diagnostic.find("not a supported inno setup installer!") != std::string::npos &&
        diagnostic.find("unexpected") == std::string::npos) {
        report("status=unrecognized-inno-format-or-non-installer");
        return Probe::unrelated;
    }
    report("status=probe-failed");
    return Probe::unreadable;
}

void ManifestPreview::feed(std::string_view chunk) {
    for (const char ch : chunk) {
        if (ch != '\n') {
            if (partial_.size() <= 8193) partial_ += ch;
            continue;
        }
        std::string line;
        line.swap(partial_);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto sep = line.find(' ');
        if (line.size() > 8192 || sep == std::string::npos) continue;
        auto name = ascii_lower(line.substr(sep + 1));
        std::replace(name.begin(), name.end(), '\\', '/');
        const auto entry = expected_.find(name);
        if (entry == expected_.end() || line.substr(0, sep) != std::to_string(entry->second) ||
            !seen_.insert(name).second) continue;
        console_.file(entry->first, entry->second);
    }
}

std::string extraction_error(std::string_view phase, const ExtractorResult& result) {
    auto diagnostic = result.errors.substr(0, 2048);
    for (auto& ch : diagnostic)
        if (static_cast<unsigned char>(ch) < 32 || ch == 127) ch = ' ';
    // Report the actual slice requested by innoextract. Renamed or
    // self-contained setups need not follow any particular naming scheme.
    const auto slice = diagnostic.find("could not open slice ");
    if (slice != std::string::npos) {
        const auto first = diagnostic.find('"', slice);
        if (first != std::string::npos) {
            const auto last = diagnostic.find('"', first + 1);
            if (last != std::string::npos) {
                auto name = diagnostic.substr(first + 1, last - first - 1);
                name.erase(0, name.find_last_of("/\\") + 1);
                if (safe_component(name) && name.size() > 4 &&
                    ascii_lower(name.substr(name.size()-4)) == ".bin")
                    return "GOG extraction stopped. Cannot open \"" + name +
                        "\". Keep all matching BIN files next to the GOG setup EXE "
                        "with their original names and check read access.";
            }
        }
    }
    return "GOG " + std::string(phase) + " failed (exit " +
           std::to_string(result.exit_code) + "): " + diagnostic;
}

fs::path OfflineWorkspace::extract(const fs::path& setup,
                                const std::function<void(const std::string&)>& log,
                                GogInstallConsole* console) {
    const auto target = workspace_ / "payload";
    const auto report = [&](const std::string& line) { if (log) log(line); };
    const auto checked_run = [&](const Args& args, std::chrono::seconds timeout,
                                 const char* phase, const OutputChunk& on_output = {}) {
        const auto started = std::chrono::steady_clock::now();
        report(std::string("GOG-EXTRACT: phase=") + phase + " started");
        auto result = run(args, timeout, on_output);
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now()-started).count();
        report(std::string("GOG-EXTRACT: phase=") + phase +
               " exit=" + std::to_string(result.exit_code) +
               " elapsed_ms=" + std::to_string(ms));
        if (!result.errors.empty()) {
            auto diagnostic = result.errors.substr(0,4096);
            for (auto& ch : diagnostic)
                if (static_cast<unsigned char>(ch)<32) ch=' ';
            report(std::string("GOG-EXTRACT: diagnostic=") + diagnostic);
        }
        if (result.exit_code != 0)
            throw std::runtime_error(extraction_error(phase, result));
        return result;
    };
    // No archive bytes are written during the first manifest pass.
    const auto listing = checked_run(list_args(setup,target),
                                     std::chrono::minutes(2),"list");
    const auto expected = parse_extraction_manifest(listing.output);
    validate_manifest_layout(expected);
    std::uintmax_t total = 0;
    for (const auto& item : expected) total += item.second;
    report("GOG-EXTRACT: manifest_files=" + std::to_string(expected.size()) +
           " manifest_bytes=" + std::to_string(total));
    // The extracted payload and staged game coexist until publication.
    // Reserve the declared full size twice plus a modest staging margin.
    const auto required = installation_space_required(total, 2);
    const auto available = fs::space(workspace_).available;
    if (console) console->plan(expected.size(), total, required, available);
    report(installation_space_report("GOG-SPACE", required, available));
    require_installation_space("GOG extraction and staging", required, available);
    if (!fs::create_directory(target))
        throw std::runtime_error("GOG extraction target already exists");
    std::optional<ManifestPreview> preview;
    OutputChunk on_output;
    if (console) {
        console->step(3, "Extracting and testing GOG files...");
        console->begin(expected.size(), total);
        preview.emplace(expected, *console);
        on_output = [&](std::string_view chunk) { preview->feed(chunk); };
    }
    const auto result = checked_run(extract_args(setup,target),
                                    std::chrono::minutes(15),"extract-and-test",on_output);
    if (preview) preview->feed("\n");
    if (console) console->detail("Checking extracted files against the archive and approved game executable...");
    const auto files = inventory(target);
    verify_extraction_manifest(expected, parse_extraction_manifest(result.output));
    FileSizes actual;
    for (const auto& item : files) actual.emplace(item.normalized,item.bytes);
    verify_extraction_manifest(expected, actual);
    validate_payload(target, files);
    if (console) console->detail("Archive verified. " + std::to_string(files.size()) + " files extracted.");
    report("GOG-EXTRACT: manifest verified; approved game executable verified");
    return target;
}

std::vector<InventoryEntry> inventory(const fs::path& extracted) {
    if (!fs::is_directory(extracted) || !safe_entry(extracted))
        throw std::runtime_error("unsafe GOG payload root");
    std::set<std::string> names;
    std::vector<InventoryEntry> out;
    std::uintmax_t total = 0;
    for (const auto& item : fs::recursive_directory_iterator(extracted)) {
        if (!safe_entry(item.path()))
            throw std::runtime_error("GOG payload contains a reparse point or symlink");
        const auto relative = item.path().lexically_relative(extracted);
        auto name = normalized_path(relative);
        if (!names.insert(name).second)
            throw std::runtime_error("GOG payload contains case-fold collision");
        if (names.size() > max_files)
            throw std::runtime_error("GOG payload exceeds inventory limit");
        if (item.is_directory()) continue;
        if (!item.is_regular_file())
            throw std::runtime_error("GOG payload contains non-regular file");
        const auto bytes = item.file_size();
        if (bytes > max_bytes - total)
            throw std::runtime_error("GOG payload exceeds size limit");
        total += bytes;
        out.push_back({item.path(), name, role(name), bytes});
    }
    std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) {
        return a.normalized < b.normalized;
    });
    return out;
}

void validate_payload(const fs::path& extracted,
                      const std::vector<InventoryEntry>& files) {
    std::set<std::string> names;
    const InventoryEntry* executable = nullptr;
    for (const auto& item : files) {
        if (!names.insert(item.normalized).second ||
            normalized_path(item.path.lexically_relative(extracted)) != item.normalized ||
            !safe_entry(item.path) || !fs::is_regular_file(item.path) ||
            fs::file_size(item.path) != item.bytes)
            throw std::runtime_error("invalid GOG payload inventory entry");
        if (item.normalized == "rayman2.exe") executable = &item;
    }
    if (!has_required_files(names) || !executable ||
        !names.count("goggame-1207658940.info"))
        throw std::runtime_error("incomplete GOG game layout");
    if (executable->bytes != executable_size ||
        !matches_executable(executable->bytes, sha256_file(executable->path)))
        throw std::runtime_error("extracted GOG executable is not an approved game build");
}

namespace {
constexpr auto receipt_header = "RAYMAN2FIX-GOG-FILES\t1";
constexpr auto receipt_product = "PRODUCT\t1207658940";
bool mutable_file(std::string_view name) {
    return name == "ubi.ini" || name == "dll/snd_cpa.ini" ||
           name.rfind("data/options/",0) == 0 ||
           name.rfind("data/savegame/",0) == 0;
}
bool native_file(std::string_view name) {
    const auto kind = role(name);
    return kind == FileRole::game || kind == FileRole::config;
}
bool install_file(std::string_view name) {
    // Never install existing saves or options from a repacked installer.
    return native_file(name) && name.rfind("data/savegame/",0) != 0 &&
           name.rfind("data/options/",0) != 0;
}
bool receipt_file(std::string_view name) {
    return native_file(name) && !mutable_file(name);
}
void begin_progress(GogInstallConsole* console, const std::vector<InventoryEntry>& files,
                    bool (*include)(std::string_view)) {
    if (!console) return;
    std::size_t count = 0;
    std::uintmax_t bytes = 0;
    for (const auto& file : files) {
        if (!include(file.normalized)) continue;
        ++count;
        bytes += file.bytes;
    }
    console->begin(count, bytes);
}
bool safe_ancestry(const fs::path& root, const fs::path& relative) {
    auto current = root;
    if (!safe_entry(current)) return false;
    for (const auto& part : relative) {
        current /= part;
        if (!safe_entry(current)) return false;
    }
    return true;
}
bool regular(const fs::path& file) {
    return safe_entry(file) && fs::is_regular_file(file);
}
bool lower_sha(std::string_view sha) {
    return sha.size() == 64 && std::all_of(sha.begin(), sha.end(), [](char c){
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
    });
}
bool required_immutable(const std::set<std::string>& names) {
    for (const auto name : required_files) {
        if (!mutable_file(name) && !names.count(std::string(name))) return false;
    }
    return true;
}
}
void stage_payload(const fs::path& extracted, const fs::path& staging, GogInstallConsole* console) {
    const auto files = inventory(extracted);
    validate_payload(extracted, files);
    begin_progress(console, files, install_file);
    if (!fs::create_directory(staging))
        throw std::runtime_error("GOG game staging already exists");
    try {
        for (const auto& item : files) {
            if (!install_file(item.normalized)) continue;
            const auto dest = staging / fs::u8path(item.normalized);
            fs::create_directories(dest.parent_path());
            fs::copy_file(item.path, dest);
            if (fs::file_size(dest) != item.bytes ||
                sha256_file(dest) != sha256_file(item.path))
                throw std::runtime_error("GOG staged copy verification failed");
            fs::permissions(dest, fs::perms::owner_write, fs::perm_options::add);
            if (console) console->file(item.normalized, item.bytes);
        }
        fs::create_directories(staging / "data" / "options");
        fs::create_directories(staging / "data" / "savegame");
    } catch (...) {
        cleanup(staging);
        throw;
    }
}

bool has_receipt(const fs::path& game) {
    const auto path = layout::state_for_game(game) / receipt_name;
    return fs::exists(path) || fs::is_symlink(path);
}

void write_receipt(const fs::path& staged, GogInstallConsole* console) {
    const auto files = inventory(staged);
    begin_progress(console, files, receipt_file);
    std::set<std::string> names;
    for (const auto& item : files) names.insert(item.normalized);
    if (!has_required_files(names) ||
        !matches_executable(fs::file_size(staged / "rayman2.exe"),
                            sha256_file(staged / "rayman2.exe")))
        throw std::runtime_error("cannot receipt unapproved GOG game");
    const auto state = layout::state_for_game(staged);
    if (!fs::create_directory(state))
        throw std::runtime_error("GOG state staging already exists");
    try {
        std::ofstream out(state / receipt_name, std::ios::binary);
        if (!out) throw std::runtime_error("cannot write GOG receipt");
        out << receipt_header << '\n' << receipt_product << '\n';
        for (const auto& item : files) {
            if (!receipt_file(item.normalized)) continue;
            out << "FILE\t" << item.bytes << '\t' << sha256_file(item.path)
                << '\t' << item.normalized << '\n';
            if (console) console->file(item.normalized, item.bytes);
        }
        out.close();
        if (!out) throw std::runtime_error("cannot complete GOG receipt");
    } catch (...) {
        cleanup(state);
        throw;
    }
}

bool verify_receipt(const fs::path& game, std::string& problem, GogInstallConsole* console) {
    try {
        if (console) console->restart();
        const auto state = layout::state_for_game(game);
        const auto receipt = state / receipt_name;
        if (!safe_entry(state) || !regular(receipt) ||
            fs::file_size(receipt) > 16u*1024u*1024u)
            throw std::runtime_error("missing or unsafe GOG receipt");
        if (fs::exists(layout::cd_receipt(game)) ||
            fs::is_symlink(layout::cd_receipt(game)) ||
            fs::exists(layout::exe_receipt(game)) ||
            fs::is_symlink(layout::exe_receipt(game)))
            throw std::runtime_error("conflicting CD and GOG receipts");
        std::ifstream in(receipt, std::ios::binary);
        std::string line;
        if (!std::getline(in,line) || line != receipt_header ||
            !std::getline(in,line) || line != receipt_product)
            throw std::runtime_error("unrecognized GOG receipt");
        std::set<std::string> names;
        while (std::getline(in,line)) {
            if (line.size() > 8192 || line.rfind("FILE\t",0) != 0)
                throw std::runtime_error("invalid GOG receipt line");
            auto size_end = line.find('\t',5);
            if (size_end == std::string::npos)
                throw std::runtime_error("invalid GOG receipt size");
            auto hash_end = line.find('\t',size_end+1);
            if (hash_end == std::string::npos)
                throw std::runtime_error("invalid GOG receipt hash");
            const auto size = line.substr(5,size_end-5);
            const auto hash = line.substr(size_end+1,hash_end-size_end-1);
            const auto name = line.substr(hash_end+1);
            const auto relative = fs::u8path(name);
            if (size.empty() || size.size() > 20 ||
                !std::all_of(size.begin(),size.end(),[](char c){return c>='0' && c<='9';}) ||
                !lower_sha(hash) || normalized_path(relative) != name ||
                !receipt_file(name) ||
                !names.insert(name).second || names.size() > max_files)
                throw std::runtime_error("invalid or duplicate GOG receipt entry");
            const auto file = game / relative;
            const auto bytes = std::stoull(size);
            if (!safe_ancestry(game,relative) || !regular(file) ||
                fs::file_size(file) != bytes || sha256_file(file) != hash)
                throw std::runtime_error("GOG file changed or missing: " + name);
            if (console) console->file(name, bytes);
        }
        if (in.bad() || !required_immutable(names))
            throw std::runtime_error("incomplete GOG receipt");
        for (const auto name : {"ubi.ini", "dll/snd_cpa.ini"}) {
            const auto relative = fs::u8path(name);
            if (!safe_ancestry(game,relative) || !regular(game / relative))
                throw std::runtime_error("GOG native configuration missing");
        }
        if (!matches_executable(fs::file_size(game / "rayman2.exe"),
                                sha256_file(game / "rayman2.exe")))
            throw std::runtime_error("GOG executable digest not approved");
        problem.clear();
        return true;
    } catch (const std::exception& e) {
        problem = e.what();
        return false;
    }
}
} // namespace r2fix::gog
