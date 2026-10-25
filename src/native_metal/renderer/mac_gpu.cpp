#include "MCLANativeRenderer.h"
#include "MCLAAppleGraphicsHooks.h"
#include "mac_host.h"
#include <rex/chrono/clock.h>
#include <rex/kernel/xboxkrnl/video.h>
#include <rex/logging.h>
#include <rex/memory.h>
#include <rex/runtime.h>
#include <rex/system/function_dispatcher.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xthread.h>
#include <rex/thread.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <vector>
namespace { void NativeStatus(const char* message) { REXLOG_DEBUG("{}", message); }
class MCLALaunchProbeGraphics final : public rex::system::IGraphicsSystem {
 public:
    ~MCLALaunchProbeGraphics() override { Shutdown(); }

    rex::X_STATUS SetupPresentation(rex::ui::WindowedAppContext*) override {
#if MCLA_NATIVE_TITLE
        nativeRenderer_ = MCLACreateNativeRenderer();
        if (!nativeRenderer_) return static_cast<rex::X_STATUS>(0xC0000001u);
#endif
        return static_cast<rex::X_STATUS>(0x00000000u);
    }

    rex::X_STATUS SetupGuestGpu(
        rex::runtime::FunctionDispatcher* dispatcher,
        rex::system::KernelState* kernelState) override {
        if (!dispatcher || !kernelState || !dispatcher->memory()) {
            return static_cast<rex::X_STATUS>(0xC000000Du);
        }
        dispatcher_ = dispatcher;
        kernelState_ = kernelState;
        memory_ = dispatcher->memory();
#if MCLA_NATIVE_TITLE
        if (!nativeRenderer_) nativeRenderer_ = MCLACreateNativeRenderer();
        if (!nativeRenderer_) return static_cast<rex::X_STATUS>(0xC0000001u);
        auto nativeStatus = nativeRenderer_->SetupGuestGpu(dispatcher, kernelState);
        if (nativeStatus != 0) return nativeStatus;
#endif
        registers_.assign(kRegisterCount, 0);
        if (!memory_->AddVirtualMappedRange(
                kGpuWindowBase, kGpuWindowMask, kGpuWindowSize, this,
                &MCLALaunchProbeGraphics::ReadRegisterThunk,
                &MCLALaunchProbeGraphics::WriteRegisterThunk)) {
            REXLOG_ERROR("MCLA could not map the Xenos MMIO window");
            return static_cast<rex::X_STATUS>(0xC0000001u);
        }

        workerRunning_.store(true, std::memory_order_release);
        vblankWorker_ = rex::system::object_ref<rex::system::XHostThread>(
            new rex::system::XHostThread(kernelState_, 128 * 1024, 0,
                                         [this]() { return VblankWorker(); }));
        vblankWorker_->set_name("MCLA Native VSync");
        vblankWorker_->Create();
        ready_ = true;
        NativeStatus("MCLA guest GPU services active; waiting for the title entry point.");
        REXLOG_INFO("MCLA native guest GPU services connected: MMIO + vblank + immediate retirement");
        return static_cast<rex::X_STATUS>(0x00000000u);
    }

    bool has_presentation() const override { return true; }

    void InitializeShaderStorage(const std::filesystem::path& root, uint32_t title,
                                  bool blocking) override {
        if (nativeRenderer_) nativeRenderer_->InitializeShaderStorage(root, title, blocking);
    }

    void SetInterruptCallback(uint32_t callback, uint32_t userData) override {
        interruptCallback_.store(callback, std::memory_order_release);
        interruptData_.store(userData, std::memory_order_release);
        REXLOG_INFO("MCLA GPU interrupt callback {:08X}, data {:08X}",
                    callback, userData);
    }

    void InitializeRingBuffer(uint32_t pointer, uint32_t sizeLog2) override {
        ringPointer_.store(pointer, std::memory_order_release);
        ringSizeLog2_.store(sizeLog2, std::memory_order_release);
        NativeStatus("MCLA initialized its Xenos ring; native boot compatibility is consuming submissions.");
        REXLOG_INFO("MCLA Xenos ring initialized at {:08X}, size log2 {}", pointer,
                    sizeLog2);
    }

    void EnableReadPointerWriteBack(uint32_t pointer,
                                    uint32_t blockSizeLog2) override {
        readPointerWriteback_.store(pointer, std::memory_order_release);
        REXLOG_INFO("MCLA ring read-pointer writeback {:08X}, block log2 {}",
                    pointer, blockSizeLog2);
    }

    void Shutdown() override {
        ready_ = false;
        if (vblankWorker_) {
            workerRunning_.store(false, std::memory_order_release);
            vblankWorker_->Wait(0, 0, 0, nullptr);
            vblankWorker_.reset();
        }
        if (nativeRenderer_) { nativeRenderer_->Shutdown(); nativeRenderer_.reset(); }
    }

 private:
    std::unique_ptr<rex::system::IGraphicsSystem> nativeRenderer_;
    static constexpr uint32_t kGpuWindowBase = 0x7FC80000u;
    static constexpr uint32_t kGpuWindowMask = 0xFFFF0000u;
    static constexpr uint32_t kGpuWindowSize = 0x0000FFFFu;
    static constexpr uint32_t kRegisterCount = 0x5003u;
    static constexpr uint32_t kRegCpRbWptr = 0x01C5u;
    static constexpr uint32_t kRegPrimarySurfaceAddress = 0x1844u;
    static constexpr uint32_t kRegVCounter = 0x194Cu;
    static constexpr uint32_t kRegInterruptStatus = 0x1951u;
    static constexpr uint32_t kRegViewportSize = 0x1961u;

    static uint32_t ReadRegisterThunk(void*, void* context, uint32_t address) {
        return static_cast<MCLALaunchProbeGraphics*>(context)->ReadRegister(address);
    }

    static void WriteRegisterThunk(void*, void* context, uint32_t address,
                                   uint32_t value) {
        static_cast<MCLALaunchProbeGraphics*>(context)->WriteRegister(address,
                                                                       value);
    }

    uint32_t ReadRegister(uint32_t address) {
        const uint32_t index = (address & 0xFFFFu) / 4u;
        switch (index) {
            case 0x0F00u:
                return 0x08100748u;
            case 0x0F01u:
                return 0x0000200Eu;
            case kRegVCounter: {
                rex::system::X_VIDEO_MODE mode{};
                rex::kernel::xboxkrnl::VdQueryVideoMode(&mode);
                return std::min(uint32_t(mode.display_height), uint32_t(0x0FFF));
            }
            case kRegInterruptStatus:
                return 1u;
            case kRegViewportSize: {
                rex::system::X_VIDEO_MODE mode{};
                rex::kernel::xboxkrnl::VdQueryVideoMode(&mode);
                const uint32_t width =
                    std::min(uint32_t(mode.display_width), uint32_t(0x0FFF));
                const uint32_t height =
                    std::min(uint32_t(mode.display_height), uint32_t(0x0FFF));
                return (width << 16) | height;
            }
            default:
                return index < registers_.size() ? registers_[index] : 0u;
        }
    }

    void WriteRegister(uint32_t address, uint32_t value) {
        const uint32_t index = (address & 0xFFFFu) / 4u;
        if (index < registers_.size()) {
            registers_[index] = value;
        }
        if (index == kRegCpRbWptr) {
            writePointer_.store(value, std::memory_order_release);
            PublishReadPointer(value);
            ringKicks_.fetch_add(1, std::memory_order_relaxed);
        } else if (index == kRegPrimarySurfaceAddress) {
            frontBuffer_.store(value, std::memory_order_release);
            const uint64_t flip = flips_.fetch_add(1, std::memory_order_relaxed) + 1;
            if (flip == 1) {
                NativeStatus("MCLA reached its first guest flip; Metal frame mapping is next.");
                REXLOG_INFO("MCLA first guest flip: front buffer {:08X}", value);
            }
        }
    }

    bool GuestRangeReadable(uint32_t address, uint32_t size) const {
        if (!memory_ || address < 0x1000u || size == 0 ||
            uint64_t(address) + size > 0x100000000ull) {
            return false;
        }
        auto* heap = memory_->LookupHeap(address);
        return heap &&
               heap->QueryRangeAccess(address, address + size - 1) !=
                   rex::memory::PageAccess::kNoAccess;
    }

    uint32_t LoadGuestBe32(uint32_t address) const {
        uint32_t value = 0;
        std::memcpy(&value, rex::memory::GuestPtr(memory_->virtual_membase(), address),
                    sizeof(value));
        return __builtin_bswap32(value);
    }

    void StoreGuestBe32(uint32_t address, uint32_t value) const {
        const uint32_t swapped = __builtin_bswap32(value);
        std::memcpy(rex::memory::GuestPtr(memory_->virtual_membase(), address),
                    &swapped, sizeof(swapped));
    }

    void PublishReadPointer(uint32_t value) {
        const uint32_t address =
            readPointerWriteback_.load(std::memory_order_acquire);
        if (memory_ && address) {
            rex::memory::store_and_swap<uint32_t>(
                memory_->TranslatePhysical(address), value);
        }
    }

    void RetireTitleWork(uint32_t device) {
        if (!device || !memory_) {
            return;
        }
        constexpr uint32_t kRetiredPointerOffset = 10896u;
        constexpr uint32_t kIssuedOffset = 10908u;
        constexpr uint32_t kBufferEndOffset = 14908u;
        constexpr uint32_t kWrapOffset = 14920u;
        if (!GuestRangeReadable(device + kRetiredPointerOffset, 16)) {
            return;
        }
        const uint32_t retiredAddress =
            LoadGuestBe32(device + kRetiredPointerOffset);
        if (!GuestRangeReadable(retiredAddress, 8)) {
            return;
        }
        const uint32_t issued = LoadGuestBe32(device + kIssuedOffset);
        if (LoadGuestBe32(retiredAddress) != issued) {
            StoreGuestBe32(retiredAddress, issued);
        }
        if (GuestRangeReadable(device + kBufferEndOffset, 16)) {
            const uint32_t end = LoadGuestBe32(device + kBufferEndOffset);
            const uint32_t wrap = LoadGuestBe32(device + kWrapOffset) & 3u;
            if (end) {
                StoreGuestBe32(retiredAddress + 4, (end & ~3u) | wrap);
            }
        }
    }

    void DispatchVblank() {
        const uint32_t callback =
            interruptCallback_.load(std::memory_order_acquire);
        const uint32_t data = interruptData_.load(std::memory_order_acquire);
        if (!callback || !dispatcher_) {
            return;
        }
        auto thread = rex::system::XThread::GetCurrentThread();
        if (!thread) {
            return;
        }
        thread->SetActiveCpu(2);
        uint64_t args[] = {0u, uint64_t(data)};
        dispatcher_->ExecuteInterrupt(thread->thread_state(), callback, args, 2);
    }

    int VblankWorker() {
        rex::system::X_VIDEO_MODE mode{};
        rex::kernel::xboxkrnl::VdQueryVideoMode(&mode);
        const double refresh =
            std::max(1.0, double(float(mode.refresh_rate)));
        const uint64_t frequency = rex::chrono::Clock::guest_tick_frequency();
        const uint64_t interval =
            std::max(uint64_t(1), uint64_t(double(frequency) / refresh));
        uint64_t last = rex::chrono::Clock::QueryGuestTickCount();
        uint32_t reportTicks = 0;
        while (workerRunning_.load(std::memory_order_acquire)) {
            uint64_t now = rex::chrono::Clock::QueryGuestTickCount();
            if (now < last) {
                last = now;
            }
            uint64_t pending = (now - last) / interval;
            if (pending > 4) {
                last += (pending - 4) * interval;
                pending = 4;
            }
            const uint32_t device =
                interruptData_.load(std::memory_order_acquire);
            RetireTitleWork(device);
            PublishReadPointer(writePointer_.load(std::memory_order_acquire));
            for (uint64_t i = 0; i < pending; ++i) {
                DispatchVblank();
                vblanks_.fetch_add(1, std::memory_order_relaxed);
                last += interval;
            }
            if (++reportTicks >= 1000) {
                reportTicks = 0;
                MCLAAppleGraphicsHookReport hooks{};
                MCLAGetAppleGraphicsHookReport(&hooks);
                char telemetry[896] = {};
                std::snprintf(
                    telemetry, sizeof(telemetry),
                    "backend=mcla-theft4-native native_title_takeover=1 generic_cp=0 "
                    "callback=%08X device=%08X vblanks=%llu ring=%08X size_log2=%u "
                    "write=%08X writeback=%08X kicks=%llu flips=%llu front=%08X | "
                    "draw_i=%llu draw=%llu begin_v=%llu end_v=%llu begin_t=%llu end_t=%llu "
                    "resolve=%llu frame_end=%llu swap=%llu clear=%llu idle_bypass=%llu native_present=%llu last=%s | "
                    "inline prim=%u count=%u stride=%u buffer=%08X words=%08X,%08X,%08X,%08X checksum=%08X",
                    interruptCallback_.load(std::memory_order_relaxed),
                    interruptData_.load(std::memory_order_relaxed),
                    (unsigned long long)vblanks_.load(std::memory_order_relaxed),
                    ringPointer_.load(std::memory_order_relaxed),
                    ringSizeLog2_.load(std::memory_order_relaxed),
                    writePointer_.load(std::memory_order_relaxed),
                    readPointerWriteback_.load(std::memory_order_relaxed),
                    (unsigned long long)ringKicks_.load(std::memory_order_relaxed),
                    (unsigned long long)flips_.load(std::memory_order_relaxed),
                    frontBuffer_.load(std::memory_order_relaxed),
                    (unsigned long long)hooks.drawIndexed,
                    (unsigned long long)hooks.draw,
                    (unsigned long long)hooks.beginVertices,
                    (unsigned long long)hooks.endVertices,
                    (unsigned long long)hooks.beginTiling,
                    (unsigned long long)hooks.endTiling,
                    (unsigned long long)hooks.resolves,
                    (unsigned long long)hooks.frameEnds,
                    (unsigned long long)hooks.swaps,
                    (unsigned long long)hooks.clears,
                    (unsigned long long)hooks.idleBypasses,
                    (unsigned long long)hooks.nativePresents,
                    hooks.lastHook ? hooks.lastHook : "(none)",
                    hooks.inlinePrimitive,
                    hooks.inlineVertexCount,
                    hooks.inlineStride,
                    hooks.inlineBuffer,
                    hooks.inlineWords[0], hooks.inlineWords[1],
                    hooks.inlineWords[2], hooks.inlineWords[3],
                    hooks.inlineChecksum);
                NativeStatus(telemetry);
            }
            rex::thread::Sleep(std::chrono::milliseconds(1));
        }
        return 0;
    }

    bool ready_ = false;
    rex::runtime::FunctionDispatcher* dispatcher_ = nullptr;
    rex::system::KernelState* kernelState_ = nullptr;
    rex::memory::Memory* memory_ = nullptr;
    std::vector<uint32_t> registers_;
    std::atomic<bool> workerRunning_{false};
    rex::system::object_ref<rex::system::XHostThread> vblankWorker_;
    std::atomic<uint32_t> interruptCallback_{0};
    std::atomic<uint32_t> interruptData_{0};
    std::atomic<uint32_t> ringPointer_{0};
    std::atomic<uint32_t> ringSizeLog2_{0};
    std::atomic<uint32_t> readPointerWriteback_{0};
    std::atomic<uint32_t> writePointer_{0};
    std::atomic<uint32_t> frontBuffer_{0};
    std::atomic<uint64_t> vblanks_{0};
    std::atomic<uint64_t> ringKicks_{0};
    std::atomic<uint64_t> flips_{0};
};

}
std::unique_ptr<rex::system::IGraphicsSystem> MCLACreateMacMetalGraphics() { return std::make_unique<MCLALaunchProbeGraphics>(); }
