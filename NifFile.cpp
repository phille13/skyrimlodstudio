#include "NifFile.h"
#include "../core/BinaryReader.h"
#include <filesystem>
#include <limits>
#include <stdexcept>
#include <utility>

NifFile NifFileReader::read(const std::string& path) {
    NifFile file;
    file.header = NifHeaderReader::read(path);

    BinaryReader reader{std::filesystem::path(path)};
    file.fileSize = reader.size();
    if (file.header.headerBytes > file.fileSize)
        throw std::runtime_error("NIF header extends beyond end of file");
    if (file.header.version < 0x14020007)
        throw std::runtime_error("Legacy NIF layout is not supported by this reader yet");
    if (file.header.blockTypeIndices.size() != file.header.blockCount ||
        file.header.blockSizes.size() != file.header.blockCount)
        throw std::runtime_error("NIF block table is incomplete");

    std::uint64_t totalPayload = 0;
    for (const auto size : file.header.blockSizes) {
        if (size > file.fileSize || totalPayload > file.fileSize - size)
            throw std::runtime_error("NIF block sizes exceed available file data");
        totalPayload += size;
    }
    const std::uint64_t payloadStart = file.header.headerBytes;
    if (payloadStart > file.fileSize || totalPayload > file.fileSize - payloadStart)
        throw std::runtime_error("NIF block payloads are truncated");

    file.blocks.reserve(file.header.blockCount);
    std::uint64_t offset = payloadStart;
    for (std::uint32_t i = 0; i < file.header.blockCount; ++i) {
        const auto typeIndex = file.header.blockTypeIndices[i];
        if (typeIndex >= file.header.blockTypes.size())
            throw std::runtime_error("NIF block refers to an invalid type");
        const auto size = file.header.blockSizes[i];
        if (size > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max()))
            throw std::runtime_error("NIF block is too large for this platform");

        NifBlock block;
        block.index = i;
        block.typeIndex = typeIndex;
        block.typeName = file.header.blockTypes[typeIndex];
        block.fileOffset = offset;
        reader.seek(offset);
        block.payload = reader.readBytes(static_cast<std::size_t>(size));
        offset += size;
        file.blocks.push_back(std::move(block));
    }
    return file;
}
