#include <libusb.h>

namespace {

libusb_transfer* g_submitted = nullptr;

int SubmitToTest(libusb_transfer* transfer) {
    g_submitted = transfer;
    return 0;
}

}

#define libusb_submit_transfer SubmitToTest
#include "prx/libSceUsbd/Export.cpp"
#include "prx/libc/include/ApplicationHeap.hpp"

#include <cstdio>

namespace {

constexpr std::uint8_t undefinedFlag = 1u << 7;
int g_completions = 0;
bool g_callbackSawTransfer = false;
std::vector<void*> g_freed;

void Require(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "USBD transfer lifetime: %s\n", message);
        std::exit(1);
    }
}

void APS5_VABI RecordFree(void* pointer) {
    g_freed.push_back(pointer);
}

void APS5_VABI UnexpectedHeapCall() {
    Require(false, "the application heap was used for something other than free");
}

void APS5_VABI CountCompletion(UsbdTransfer* transfer) {
    ++g_completions;
    g_callbackSawTransfer = transfer->status == LIBUSB_TRANSFER_COMPLETED && transfer->actualLength == 5 && g_freed.empty();
}

void APS5_VABI FreeInCallback(UsbdTransfer* transfer) {
    ++g_completions;
    sceUsbdFreeTransfer(transfer);
}

bool IsFreed(UsbdTransfer* transfer) {
    try {
        sceUsbdControlTransferGetSetup(transfer);
    } catch (const std::runtime_error&) {
        return true;
    }
    return false;
}

UsbdTransfer* Filled(void* handle, std::uint8_t flags, std::uint8_t* buffer, UsbdTransferCallback callback) {
    auto* transfer = sceUsbdAllocTransfer(0);
    Require(transfer != nullptr, "transfer allocation failed");
    sceUsbdFillBulkTransfer(transfer, handle, 0x81, buffer, 8, callback, nullptr, 0);
    transfer->flags = flags;
    return transfer;
}

void Complete() {
    auto* host = std::exchange(g_submitted, nullptr);
    Require(host != nullptr, "the transfer did not reach the host");
    host->status = LIBUSB_TRANSFER_COMPLETED;
    host->actual_length = 5;
    host->callback(host);
}

}

int main() {
    std::array<void*, 10> heap{};
    std::fill_n(heap.begin(), 7, reinterpret_cast<void*>(&UnexpectedHeapCall));
    heap[1] = reinterpret_cast<void*>(&RecordFree);
    ApplicationHeapRegister_nid_no_patch(heap.data());

    int device = 0;
    auto* handle = reinterpret_cast<libusb_device_handle*>(&device);
    State().handles.push_back(HandleEntry{handle, 0});
    std::uint8_t data[8] = {};

    auto* idle = Filled(nullptr, 0, data, &CountCompletion);
    Require(sceUsbdCancelTransfer(idle) == SCE_USBD_ERROR_NOT_FOUND && idle->status == LIBUSB_TRANSFER_COMPLETED, "cancelling a transfer without a handle changed its status");
    idle->deviceHandle = handle;
    Require(sceUsbdCancelTransfer(idle) == SCE_USBD_ERROR_NOT_FOUND && idle->status == LIBUSB_TRANSFER_CANCELLED, "cancelling an idle transfer did not mark it cancelled");
    sceUsbdFreeTransfer(idle);

    sceUsbdFreeTransfer(Filled(handle, 0, data, &CountCompletion));
    Require(g_freed.empty(), "freeing a transfer without the flag freed its buffer");
    sceUsbdFreeTransfer(Filled(handle, LIBUSB_TRANSFER_FREE_BUFFER, data, &CountCompletion));
    Require(g_freed == std::vector<void*>{data}, "freeing a transfer did not free its buffer once");
    g_freed.clear();

    auto* automatic = Filled(handle, LIBUSB_TRANSFER_SHORT_NOT_OK | LIBUSB_TRANSFER_FREE_BUFFER | LIBUSB_TRANSFER_FREE_TRANSFER | undefinedFlag, data, &CountCompletion);
    Require(sceUsbdSubmitTransfer(automatic) == 0, "a transfer that frees itself was not submitted");
    Require(g_submitted->flags == LIBUSB_TRANSFER_SHORT_NOT_OK, "the host was told to free guest memory");
    Complete();
    Require(g_completions == 1 && g_callbackSawTransfer, "the callback did not see the completed transfer and its buffer");
    Require(IsFreed(automatic), "a completed transfer was not freed");
    Require(g_freed == std::vector<void*>{data}, "a completed transfer did not free its buffer once");
    g_freed.clear();

    auto* silent = Filled(handle, LIBUSB_TRANSFER_FREE_TRANSFER, data, nullptr);
    Require(sceUsbdSubmitTransfer(silent) == 0, "a transfer without a callback was not submitted");
    Complete();
    Require(IsFreed(silent), "a completed transfer without a callback was not freed");

    auto* manual = Filled(handle, 0, data, &FreeInCallback);
    Require(sceUsbdSubmitTransfer(manual) == 0, "a transfer its callback frees was not submitted");
    Complete();
    Require(g_completions == 2 && IsFreed(manual), "a transfer was not freed by its callback");

    auto* reused = Filled(handle, 0, data, &CountCompletion);
    for (int round = 3; round <= 4; ++round) {
        Require(sceUsbdSubmitTransfer(reused) == 0, "a transfer was not submitted again");
        Complete();
        Require(g_completions == round && !IsFreed(reused), "a transfer without the flag was freed");
    }
    sceUsbdFreeTransfer(reused);
    Require(g_freed.empty(), "a buffer was freed without the flag");

    std::puts("USBD transfer lifetime tests passed");
    return 0;
}
