#include "File.hh"

#include <egg/core/Heap.hh>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#ifdef __3DS__
#include <mkw/asset_pack.hpp>
extern "C" FILE* __real_fopen(const char*,const char*);
#endif

namespace Kinoko::Abstract::File {

u8 *Load(const char *path, size_t &size) {
    char filepath[256];

    if (path[0] == '/') {
        path++;
    }

#ifdef KINOKO_QUIET
    // Release builds resolve paths against the working directory.
    const char *root = nullptr;
#else
    const char *root = std::getenv("KINOKO_FILESYSTEM_ROOT");
#endif

    if (root && root[0] != '\0') {
        // path relative to KINOKO_FILESYSTEM_ROOT
#ifdef _WIN32
        const char separator = '\\';
#else
        const char separator = '/';
#endif

        size_t rootLen = std::strlen(root);
        bool rootEndsWithSep = root[rootLen - 1] == separator;

        if (rootEndsWithSep) {
            std::snprintf(filepath, sizeof(filepath), "%s%s", root, path);
        } else {
            std::snprintf(filepath, sizeof(filepath), "%s%c%s", root, separator, path);
        }
    } else {
        // Path relative to current working directory
        std::snprintf(filepath, sizeof(filepath), "%s", path);
    }

#ifdef __3DS__
    // Preserve ordinary loose native-course replacements as an override.
    // The source tree remains loose; only the compact release falls through
    // to the shared indexed resource container.
    if (FILE *loose = __real_fopen(filepath, "rb")) {
        if (std::fseek(loose, 0, SEEK_END)) PANIC("Failed to size file %s!", filepath);
        const long length = std::ftell(loose);
        if (length < 0 || std::fseek(loose, 0, SEEK_SET)) PANIC("Failed to seek file %s!", filepath);
        size = static_cast<size_t>(length);
        auto *buffer = static_cast<u8 *>(EGG::egg_alloc(size, 4));
        ASSERT(buffer);
        const bool ok = std::fread(buffer, 1, size, loose) == size;
        std::fclose(loose);
        if (!ok) PANIC("Failed to read file %s!", filepath);
        return buffer;
    }
    if (const long packed = mkw::pack::size(filepath); packed >= 0) {
        size = static_cast<size_t>(packed);
        auto *buffer = static_cast<u8 *>(EGG::egg_alloc(size, 4));
        ASSERT(buffer);
        if (!mkw::pack::readInto(filepath, buffer, size)) {
            PANIC("Failed to read packed file %s!", filepath);
        }
        return buffer;
    }
#endif
    std::ifstream file(filepath, std::ios::binary);
    if (!file) {
        PANIC("Failed to load file %s! (KINOKO_FILESYSTEM_ROOT=%s)", path, root ? root : "(unset)");
    }

    file.seekg(0, std::ios::end);
    size = file.tellg();
    file.seekg(0, std::ios::beg);

    u8 *buffer = static_cast<u8 *>(EGG::egg_alloc(size, 4));
    file.read(reinterpret_cast<char *>(buffer), size);

    return buffer;
}

u8 *LoadHost(const char *path, size_t &size) {
    char filepath[256];

    std::snprintf(filepath, sizeof(filepath), "%s", path);

    std::ifstream file(filepath, std::ios::binary);
    if (!file) {
        PANIC("Failed to load file %s!", path);
    }

    file.seekg(0, std::ios::end);
    size = file.tellg();
    file.seekg(0, std::ios::beg);

    u8 *buffer = new u8[size];
    file.read(reinterpret_cast<char *>(buffer), size);

    return buffer;
}

void Append(const char *path, const char *data, size_t size) {
    std::ofstream stream;
    stream.open(path, std::ios::app | std::ios::binary);
    stream.write(data, size);
}

int Remove(const char *path) {
    return std::remove(path);
}

} // namespace Kinoko::Abstract::File
