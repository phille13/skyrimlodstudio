#include "NifHeader.h"
#include "../core/BinaryReader.h"
#include <stdexcept>
#include <filesystem>

NifHeader NifHeaderReader::read(const std::string& path) {
    BinaryReader r{std::filesystem::path(path)};
    NifHeader h;

    std::string line;
    bool terminated = false;
    for (std::size_t i = 0; i < 128; ++i) {
        const char c = r.readLE<char>();
        if (c == '\n') { terminated = true; break; }
        line.push_back(c);
    }
    if (!terminated) throw std::runtime_error("NIF header line is not terminated");
    h.headerLine = line;
    h.version = r.readLE<std::uint32_t>();
    h.endian = r.readLE<std::uint8_t>();
    h.userVersion = r.readLE<std::uint32_t>();
    h.blockCount = r.readLE<std::uint32_t>();

    if (h.blockCount > 1'000'000)
        throw std::runtime_error("Implausible NIF block count");

    // Bethesda's modern NIF header (including Skyrim SE) places the
    // block-type table before block type indices and 32-bit block sizes.
    if (h.version >= 0x14020007) {
        // Bethesda stream header (user version >= 3): stream version followed
        // by length-prefixed (1-byte) author / process script / export script.
        if (h.userVersion >= 3) {
            auto shortString = [&r]() {
                const auto len = r.readLE<std::uint8_t>();
                return r.readFixedString(len);
            };
            h.userVersion2 = r.readLE<std::uint32_t>();
            h.author = shortString();
            if (h.userVersion2 >= 131) r.readLE<std::uint32_t>();
            h.processScript = shortString();
            h.exportScript = shortString();
            if (h.userVersion2 == 130) shortString(); // FO4 max file path
        }
        h.blockTypeCount = r.readLE<std::uint16_t>();
        if (h.blockTypeCount > 4096)
            throw std::runtime_error("Implausible NIF block type count");

        h.blockTypes.reserve(h.blockTypeCount);
        for (std::uint16_t i = 0; i < h.blockTypeCount; ++i) {
            const auto len = r.readLE<std::uint32_t>();
            if (len > 4096) throw std::runtime_error("NIF block type name too long");
            h.blockTypes.push_back(r.readFixedString(len));
        }

        h.blockTypeIndices.reserve(h.blockCount);
        for (std::uint32_t i = 0; i < h.blockCount; ++i) {
            const auto typeIndex = r.readLE<std::uint16_t>();
            if (typeIndex >= h.blockTypeCount)
                throw std::runtime_error("NIF block type index out of range");
            h.blockTypeIndices.push_back(typeIndex);
        }

        h.blockSizes.reserve(h.blockCount);
        for (std::uint32_t i = 0; i < h.blockCount; ++i) {
            const auto size = r.readLE<std::uint32_t>();
            if (size > r.size()) throw std::runtime_error("NIF block size exceeds file size");
            h.blockSizes.push_back(size);
        }

        h.stringCount = r.readLE<std::uint32_t>();
        h.maxStringLength = r.readLE<std::uint32_t>();
        if (h.stringCount > 2'000'000 || h.maxStringLength > 1'000'000)
            throw std::runtime_error("Implausible NIF string table");

        h.strings.reserve(h.stringCount);
        for (std::uint32_t i = 0; i < h.stringCount; ++i) {
            const auto len = r.readLE<std::uint32_t>();
            if (len > h.maxStringLength)
                throw std::runtime_error("NIF string exceeds declared maximum");
            h.strings.push_back(r.readFixedString(len));
        }
        h.groupCount = r.readLE<std::uint32_t>();
        if (h.groupCount > 1'000'000)
            throw std::runtime_error("Implausible NIF group count");
        h.groups.reserve(h.groupCount);
        for (std::uint32_t i = 0; i < h.groupCount; ++i)
            h.groups.push_back(r.readLE<std::uint32_t>());
    }
    h.headerBytes = r.position();
    return h;
}
