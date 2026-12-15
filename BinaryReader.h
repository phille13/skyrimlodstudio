#pragma once
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>
#include <type_traits>

class BinaryReader {
public:
    explicit BinaryReader(const std::filesystem::path& path)
        : stream_(path, std::ios::binary) {
        if (!stream_) throw std::runtime_error("Cannot open file: " + path.string());
    }

    template<class T>
    T readLE() {
        static_assert(std::is_integral_v<T> || std::is_floating_point_v<T>);
        T value{};
        stream_.read(reinterpret_cast<char*>(&value), sizeof(T));
        if (!stream_) throw std::runtime_error("Unexpected end of file");
        return value;
    }

    std::vector<std::uint8_t> readBytes(std::size_t count) {
        std::vector<std::uint8_t> bytes(count);
        stream_.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(count));
        if (!stream_) throw std::runtime_error("Unexpected end of file");
        return bytes;
    }

    std::string readFixedString(std::size_t count) {
        const auto bytes = readBytes(count);
        return {bytes.begin(), bytes.end()};
    }

    std::uint64_t position() {
        return static_cast<std::uint64_t>(stream_.tellg());
    }

    void seek(std::uint64_t offset) {
        stream_.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
        if (!stream_) throw std::runtime_error("Invalid seek");
    }

    std::uint64_t size() {
        const auto old = stream_.tellg();
        stream_.seekg(0, std::ios::end);
        const auto end = stream_.tellg();
        stream_.seekg(old);
        return static_cast<std::uint64_t>(end);
    }

private:
    std::ifstream stream_;
};
