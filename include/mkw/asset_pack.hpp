#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace mkw {
// Indexed archive of menu runtime assets (tools/pack_menu_assets.py). One
// handle stays open, so each asset costs a seek and a read rather than a file
// open and close. Paths not in the archive report false; callers then use the
// loose file. Thread-safe: the asset loader and main thread may both read.
namespace pack {
void selectCourse(const char* content);
// Opens menu.pak/race.pak once per session.
void open();
void close();
bool contains(const char* path);
// Reads the whole asset into out (resized). False if absent or unreadable.
bool read(const char* path,std::vector<uint8_t>& out);
// Size of an asset, or -1 if absent.
long size(const char* path);
// Reads exactly `bytes` (must equal size(path)) into destination.
bool readInto(const char* path,void* destination,size_t bytes);
// Reads `bytes` starting `offset` bytes into the asset; false past its end.
bool readRange(const char* path,size_t offset,void* destination,size_t bytes);
// Read-only stdio view of a loose-resource entry in resources.pak. Each view
// owns its backing handle; closing/switching the shared indices cannot leave
// an already open FILE referring to a different course or freed index.
FILE* openFile(const char* path,const char* mode);
}
}
