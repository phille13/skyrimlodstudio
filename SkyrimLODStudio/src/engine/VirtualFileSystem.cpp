#include "VirtualFileSystem.h"
#include "../core/BinaryReader.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <set>
#include <sstream>
#include <stdexcept>

namespace fs = std::filesystem;
namespace lod {
namespace {
std::string lower(std::string s) { for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; }
std::string stem(const std::string& name) { auto p = name.rfind('.'); return p == std::string::npos ? name : name.substr(0, p); }
}

void VirtualFileSystem::mountArchive(const std::string& bsaPath) {
    archives_.push_back(std::make_unique<BsaArchive>(BsaArchive::open(bsaPath)));
    const int idx = static_cast<int>(archives_.size()) - 1;
    const auto& entries = archives_.back()->entries();
    for (std::size_t i = 0; i < entries.size(); ++i) index_[entries[i].path] = Source{idx, i, {}};
}

void VirtualFileSystem::mountLooseRoot(const std::string& dir) {
    std::error_code ec;
    const fs::path root(dir);
    if (!fs::is_directory(root, ec)) throw std::runtime_error("Not a directory: " + dir);
    fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
    while (!ec && it != end) {
        std::error_code fe;
        if (it->is_regular_file(fe) && !fe) {
            const auto rel = fs::relative(it->path(), root, fe).generic_string();
            if (!fe) index_[normaliseVirtualPath(rel)] = Source{-1, 0, it->path().string()};
        }
        it.increment(ec);
    }
}

bool VirtualFileSystem::exists(const std::string& p) const { return index_.count(normaliseVirtualPath(p)) != 0; }

std::string VirtualFileSystem::sourceOf(const std::string& p) const {
    const auto it = index_.find(normaliseVirtualPath(p));
    if (it == index_.end()) return {};
    return it->second.archive >= 0 ? archives_[static_cast<std::size_t>(it->second.archive)]->path() : it->second.loosePath;
}

std::vector<std::uint8_t> VirtualFileSystem::read(const std::string& p) const {
    const auto it = index_.find(normaliseVirtualPath(p));
    if (it == index_.end()) throw std::runtime_error("File not found in virtual data: " + p);
    const auto& s = it->second;
    if (s.archive >= 0) {
        const auto& a = *archives_[static_cast<std::size_t>(s.archive)];
        return a.extract(a.entries()[s.entry]);
    }
    BinaryReader r{fs::path(s.loosePath)};
    return r.readBytes(static_cast<std::size_t>(r.size()));
}

std::vector<std::string> VirtualFileSystem::list(const std::string& prefix, const std::string& extension) const {
    const auto pre = normaliseVirtualPath(prefix), ext = lower(extension);
    std::vector<std::string> out;
    for (auto it = index_.lower_bound(pre); it != index_.end() && it->first.compare(0, pre.size(), pre) == 0; ++it)
        if (ext.empty() || (it->first.size() >= ext.size() && it->first.compare(it->first.size() - ext.size(), ext.size(), ext) == 0))
            out.push_back(it->first);
    return out;
}

std::vector<std::string> orderArchives(const std::vector<std::string>& archives, const std::vector<std::string>& plugins) {
    std::vector<std::string> sorted = archives;
    std::stable_sort(sorted.begin(), sorted.end(), [](const std::string& a, const std::string& b) { return lower(a) < lower(b); });
    auto owner = [&](const std::string& archive) -> int {
        const auto base = lower(stem(archive));
        int best = -1; std::size_t bestLen = 0;
        for (std::size_t i = 0; i < plugins.size(); ++i) {
            const auto pn = lower(stem(plugins[i]));
            if (base == pn || (base.size() > pn.size() && base.compare(0, pn.size(), pn) == 0 && base.compare(pn.size(), 3, " - ") == 0))
                if (pn.size() >= bestLen) { best = static_cast<int>(i); bestLen = pn.size(); }
        }
        return best;
    };
    std::vector<std::string> result;
    std::vector<std::vector<std::string>> perPlugin(plugins.size());
    for (const auto& a : sorted) { const int o = owner(a); if (o < 0) result.push_back(a); else perPlugin[static_cast<std::size_t>(o)].push_back(a); }
    for (auto& v : perPlugin) result.insert(result.end(), v.begin(), v.end());
    return result;
}

std::vector<std::string> parsePluginsTxt(const std::string& text) {
    std::vector<std::string> out = {"Skyrim.esm", "Update.esm", "Dawnguard.esm", "HearthFires.esm", "Dragonborn.esm"};
    std::set<std::string> seen; for (const auto& o : out) seen.insert(lower(o));
    std::istringstream in(text); std::string line;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.empty() || line[0] == '#' || line[0] != '*') continue;
        line.erase(0, 1);
        if (line.empty() || !seen.insert(lower(line)).second) continue;
        out.push_back(line);
    }
    return out;
}
}
