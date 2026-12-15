#pragma once
#include <string>

namespace lod {
struct InspectReport {
    bool ok = false;
    std::string kind;   // "NIF", "DDS" or empty when unsupported
    std::string text;   // human-readable report, or the error message when !ok
};
// Inspects a .nif or .dds file using the structural readers. Never throws.
InspectReport inspectFile(const std::string& path);
std::string nifVersionString(unsigned version);
}
