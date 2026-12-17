#pragma once

#include <ymir/debug/scu_tracer_base.hpp>

#include <util/ring_buffer.hpp>

#include <atomic>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace app {

struct SCUTracer final : ymir::debug::ISCUTracer {
    std::string_view GetDebugMessageBuffer() const {
        return m_debugMessageBuffer;
    }

    void ClearDebugMessages();
    void ClearInterrupts();
    void ClearDMATransfers();
    void ClearDSPDMATransfers();
    void RecordCaptureFrame(uint32 frame, uint64 vdp1FrameBefore, uint64 vdp1FrameAfter) {
        captureFrameInfo.push_back({frame, vdp1FrameBefore, vdp1FrameAfter});
    }

    void DebugPortWrite(uint8 ch);

    bool traceInterrupts = false;
    bool traceDMA = false;
    bool traceDSPDMA = false;
    bool traceDMAData = false;
    bool captureDSPDMA = false;
    const std::atomic_uint64_t *currentVDP1FrameIndex = nullptr;
    uint64 dspDMAFrameBegin = 0, dspDMAFrameEnd = 0;
    static constexpr size_t kMaxDSPDMACaptureRows = 1'000'000;
    struct DSPDMACaptureInfo {
        uint64 frame;
        uint32 transfer, address;
        uint8 dspAddress, count, increment;
        bool toD0, hold;
    };
    std::vector<DSPDMACaptureInfo> dspDMACapture;
    uint64 dspDMACaptureDropped = 0;
    struct DSPDMADataCaptureInfo {
        uint64 frame;
        uint32 transfer, address, value;
        uint8 bank, offset;
        bool toD0;
    };
    static constexpr size_t kMaxDSPDMADataCaptureRows = 1'000'000;
    std::vector<DSPDMADataCaptureInfo> dspDMADataCapture;
    uint64 dspDMADataCaptureDropped = 0;
    uint32 dmaDataAddressBegin = 0;
    uint32 dmaDataAddressEnd = 0;

    struct DMADataWriteInfo {
        uint32 transfer;
        uint32 address;
        uint32 value;
        uint8 width;
        uint8 channel;
    };
    static constexpr size_t kDefaultMaxDMADataWrites = 1'000'000;
    size_t maxDMADataWrites = kDefaultMaxDMADataWrites;
    std::vector<DMADataWriteInfo> dmaDataWrites;
    size_t dmaDataWritesDropped = 0;

    struct InterruptInfo {
        uint32 counter;
        uint8 index;
        uint8 level;
        bool acknowledged;
    };

    static constexpr uint32 kUnknownCaptureFrame = std::numeric_limits<uint32>::max();

    struct CaptureFrameInfo {
        uint32 captureFrame;
        uint64 vdp1FrameBefore;
        uint64 vdp1FrameAfter;
    };

    struct DMAInfo {
        uint32 counter;
        uint32 captureFrame;
        uint32 srcAddr;
        uint32 dstAddr;
        uint32 xferCount;
        uint32 srcAddrInc;
        uint32 dstAddrInc;
        uint32 indirectAddr;
        bool indirect;
        uint8 channel;
    };

    static constexpr size_t kMaxDMATransferHistory = 1'000'000;
    std::vector<DMAInfo> dmaTransferHistory;
    size_t dmaTransferHistoryDropped = 0;

    struct DSPDMAInfo {
        uint32 counter;
        uint32 addrD0;
        uint8 addrDSP;
        uint8 count;
        uint8 addrInc;
        bool toD0;
        bool hold;
    };

    util::RingBuffer<InterruptInfo, 1024> interrupts;
    static constexpr size_t kDMATraceCapacity = 16384;
    util::RingBuffer<DMAInfo, kDMATraceCapacity> dmaTransfers;
    std::vector<CaptureFrameInfo> captureFrameInfo;
    uint64 dmaTransfersDropped = 0;
    util::RingBuffer<DSPDMAInfo, 1024> dspDmaTransfers;
    util::RingBuffer<std::string, 1024> debugMessages;

private:
    uint32 m_interruptCounter = 0;
    uint32 m_dmaCounter = 0;
    uint32 m_dspDmaCounter = 0;
    uint32 m_activeDMATransfer[4]{};
    std::string m_debugMessageBuffer;

    // -------------------------------------------------------------------------
    // ISCUTracer implementation

    void RaiseInterrupt(uint8 index, uint8 level) final;
    void AcknowledgeInterrupt(uint8 index) final;

    void DMA(uint8 channel, uint32 srcAddr, uint32 dstAddr, uint32 xferCount, uint32 srcAddrInc, uint32 dstAddrInc,
             bool indirect, uint32 indirectAddr) final;
    bool WantsDMADataTrace() const final {
        return traceDMAData;
    }
    void DMADataWrite(uint8 channel, uint32 address, uint32 value, uint8 width) final;

    void DSPDMA(bool toD0, uint32 addrD0, uint8 addrDSP, uint8 count, uint8 addrInc, bool hold) final;
    void DSPDMAData(bool toD0, uint32 addrD0, uint8 bank, uint8 offset, uint32 value) final;
};

} // namespace app
