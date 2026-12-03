#include <stdint.h>
#include <stddef.h>

// Translate a 64-bit guest address into a checked offset in a wasm32 window.
// Zero is a valid offset. An unmapped access returns -1.
int64_t guest_offset(uint64_t address, uint64_t base, uint32_t length, uint32_t width) {
    if (!width || address < base || width > length) return -1;
    uint64_t offset = address - base;
    return offset <= length - width ? (int64_t)offset : -1;
}
