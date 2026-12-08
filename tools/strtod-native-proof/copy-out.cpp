#include <cstddef>
#include <cstring>

extern "C" bool GuestCopyOut_nid_no_patch(void* destination, const void* source, std::size_t bytes) {
    std::memcpy(destination, source, bytes);
    return true;
}
