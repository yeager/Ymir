#include "scu_tracer.hpp"

#include <algorithm>
#include <iterator>

namespace app {

void SCUTracer::ClearDebugMessages() {
    debugMessages.Clear();
    m_debugMessageBuffer.clear();
}

void SCUTracer::ClearInterrupts() {
    interrupts.Clear();
    m_interruptCounter = 0;
}

void SCUTracer::ClearDMATransfers() {
    dmaTransfers.Clear();
    dmaDataWrites.clear();
    dmaDataWritesDropped = 0;
    dmaTransferHistory.clear();
    dmaTransferHistoryDropped = 0;
    m_dmaCounter = 0;
    std::fill(std::begin(m_activeDMATransfer), std::end(m_activeDMATransfer), 0);
}

void SCUTracer::ClearDSPDMATransfers() {
    dspDmaTransfers.Clear();
    m_dspDmaCounter = 0;
}

void SCUTracer::RaiseInterrupt(uint8 index, uint8 level) {
    if (!traceInterrupts) {
        return;
    }

    interrupts.Write({m_interruptCounter++, index, level, false});
}

void SCUTracer::AcknowledgeInterrupt(uint8 index) {
    if (!traceInterrupts) {
        return;
    }

    auto &intr = interrupts.GetLast();
    if (intr.index == index) {
        intr.acknowledged = true;
    }
}

void SCUTracer::DebugPortWrite(uint8 ch) {
    if (ch == '\n') {
        debugMessages.Write(m_debugMessageBuffer);
        m_debugMessageBuffer.clear();
    } else if (ch != '\r') {
        m_debugMessageBuffer.push_back(ch);
    }
}

void SCUTracer::DMA(uint8 channel, uint32 srcAddr, uint32 dstAddr, uint32 xferCount, uint32 srcAddrInc,
                    uint32 dstAddrInc, bool indirect, uint32 indirectAddr) {
    if (!traceDMA) {
        return;
    }

    const DMAInfo entry{m_dmaCounter, kUnknownCaptureFrame, srcAddr, dstAddr, xferCount, srcAddrInc, dstAddrInc, indirectAddr, indirect,
                        channel};
    if (channel < std::size(m_activeDMATransfer)) {
        m_activeDMATransfer[channel] = entry.counter;
    }
    dmaTransfers.Write(entry);
    if (traceDMAData) {
        if (dmaTransferHistory.size() < kMaxDMATransferHistory) {
            dmaTransferHistory.push_back(entry);
        } else {
            ++dmaTransferHistoryDropped;
        }
    }
    ++m_dmaCounter;
}

void SCUTracer::DMADataWrite(uint8 channel, uint32 address, uint32 value, uint8 width) {
    if (!traceDMAData || width == 0 || channel >= std::size(m_activeDMATransfer)) {
        return;
    }
    const uint64 writeBegin = address;
    const uint64 writeEnd = writeBegin + width;
    if (writeBegin >= dmaDataAddressEnd || writeEnd <= dmaDataAddressBegin) {
        return;
    }
    if (dmaDataWrites.size() >= maxDMADataWrites) {
        ++dmaDataWritesDropped;
        return;
    }
    dmaDataWrites.push_back({m_activeDMATransfer[channel], address, value, width, channel});
}

void SCUTracer::DSPDMA(bool toD0, uint32 addrD0, uint8 addrDSP, uint8 count, uint8 addrInc, bool hold) {
    if (!traceDSPDMA) {
        return;
    }

    dspDmaTransfers.Write({m_dspDmaCounter++, addrD0, addrDSP, count, addrInc, toD0, hold});
    if (captureDSPDMA && currentVDP1FrameIndex) {
        const uint64 frame = currentVDP1FrameIndex->load(std::memory_order_relaxed);
        if (frame >= dspDMAFrameBegin && frame < dspDMAFrameEnd) {
            if (dspDMACapture.size() < kMaxDSPDMACaptureRows) {
                dspDMACapture.push_back({frame, m_dspDmaCounter - 1, addrD0, addrDSP, count, addrInc, toD0, hold});
            } else {
                ++dspDMACaptureDropped;
            }
        }
    }
}

void SCUTracer::DSPDMAData(bool toD0, uint32 addrD0, uint8 bank, uint8 offset, uint32 value) {
    if (!captureDSPDMA || !currentVDP1FrameIndex || m_dspDmaCounter == 0) return;
    const uint64 frame = currentVDP1FrameIndex->load(std::memory_order_relaxed);
    if (frame < dspDMAFrameBegin || frame >= dspDMAFrameEnd) return;
    if (dspDMADataCapture.size() < kMaxDSPDMADataCaptureRows) {
        dspDMADataCapture.push_back({frame, m_dspDmaCounter - 1, addrD0, value, bank, offset, toD0});
    } else {
        ++dspDMADataCaptureDropped;
    }
}

} // namespace app
