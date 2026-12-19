#pragma once
#include <cstring>
#include <vector>
struct Preferences {
    static inline std::vector<uint8_t> saved;
    static inline bool fail = false;
    bool begin(const char*, bool) { return !fail; }
    size_t getBytesLength(const char*) { return saved.size(); }
    size_t getBytes(const char*, void* out, size_t n) {
        std::memcpy(out, saved.data(), n);
        return n;
    }
    size_t putBytes(const char*, const void* data, size_t n) {
        const auto* bytes = static_cast<const uint8_t*>(data);
        saved.assign(bytes, bytes+n);
        return n;
    }
    void end() {}
};
