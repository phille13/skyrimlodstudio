#pragma once
#include "../formats/BsaArchive.h"
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace lod {
// Resolves game asset paths the way Skyrim does: loose files beat archives, and
// later-mounted sources beat earlier ones. Read-only.
class VirtualFileSystem {
public:
    void mountArchive(const std::string& bsaPath);   // throws on unreadable archive
    void mountLooseRoot(const std::string& dir);     // indexes everything below dir
    bool exists(const std::string& virtualPath) const;
    std::vector<std::uint8_t> read(const std::string& virtualPath) const;  // throws if missing
    std::vector<std::string> list(const std::string& prefix, const std::string& extension) const;
    std::string sourceOf(const std::string& virtualPath) const;   // archive/loose path, "" if missing
    std::size_t fileCount() const { return index_.size(); }
private:
    struct Source { int archive = -1; std::size_t entry = 0; std::string loosePath; };
    std::vector<std::unique_ptr<BsaArchive>> archives_;
    std::map<std::string, Source> index_;
};

// Archives for a plugin load order: archives not named after any plugin first,
// then each plugin's archives ("Name.bsa", "Name - Textures.bsa") in plugin order.
std::vector<std::string> orderArchives(const std::vector<std::string>& archiveFiles,
                                       const std::vector<std::string>& pluginOrder);
// Parses a Skyrim Plugins.txt: returns enabled plugins (lines starting with '*'),
// prefixed by the implicit base-game masters.
std::vector<std::string> parsePluginsTxt(const std::string& text);
}
