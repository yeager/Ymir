#pragma once

#include <ymir/debug/sh2_tracer_base.hpp>

#include <app/debug/sh2_exec_analyst.hpp>

#include <array>
#include <atomic>
#include <deque>
#include <memory>
#include <vector>

#include <util/ring_buffer.hpp>

namespace app {

struct SH2Tracer final : ymir::debug::ISH2Tracer {
    static constexpr size_t kInstructionTraceCapacity = 16'777'216;

    void ResetInterruptCounter();
    void ResetDivisionCounter();
    void ResetDMACounter(uint32 channel);
    void ResetDMATraces();
    void ResetMemoryWriteTrace();
    void ResetMemoryReadTrace();

    bool traceInstructions = false;
    bool traceInterrupts = false;
    bool traceExceptions = false;
    bool traceDivisions = false;
    bool traceDMA = false;
    bool traceMemoryWrites = false;
    bool traceMemoryReads = false;
    bool traceMemoryReadRegisterSnapshots = false;
    uint32 memoryWriteAddressBegin = 0;
    uint32 memoryWriteAddressEnd = 0;
    const std::atomic_uint64_t *currentVDP1FrameIndex = nullptr;
    bool memoryWriteFrameRangeEnabled = false;
    uint64 memoryWriteFrameBegin = 0;
    uint64 memoryWriteFrameEnd = 0;
    bool memoryReadAddressRangeEnabled = true;
    uint32 memoryReadAddressBegin = 0;
    uint32 memoryReadAddressEnd = 0;
    bool memoryReadPCFilterEnabled = false;
    uint32 memoryReadPC = 0;
    bool memoryReadFrameRangeEnabled = false;
    uint64 memoryReadFrameBegin = 0;
    uint64 memoryReadFrameEnd = 0;

    bool IsMemoryReadFrameInRange() const {
        if (!memoryReadFrameRangeEnabled) return true;
        if (currentVDP1FrameIndex == nullptr) return false;
        const uint64 frame = currentVDP1FrameIndex->load(std::memory_order_relaxed);
        return frame >= memoryReadFrameBegin && frame < memoryReadFrameEnd;
    }

    struct InstructionInfo {
        uint64 emulationFrame;
        uint32 pc;
        uint16 opcode;
        bool delaySlot;
    };

    using InstructionBuffer = util::RingBuffer<InstructionInfo, kInstructionTraceCapacity>;
    struct InstructionTraceInfo {
        uint64 rows = 0;
        uint64 total = 0;
        uint64 dropped = 0;
        uint64 firstFrame = 0;
        uint64 lastFrame = 0;
    };

    struct InterruptInfo {
        uint8 vecNum;
        uint8 level;
        ymir::sh2::InterruptSource source;
        uint32 pc;
        uint32 counter;
    };

    struct ExceptionInfo {
        uint8 vecNum;
        uint32 pc;
        uint32 sr;
    };

    struct DivisionInfo {
        sint64 dividend;
        sint32 divisor;
        sint32 quotient;
        sint32 remainder;
        bool overflow;
        bool overflowIntrEnable;
        bool finished;
        bool div64;
        uint32 counter;
    };

    struct DMAInfo {
        uint32 srcAddress;
        uint32 dstAddress;
        uint32 count;
        uint32 unitSize;
        sint32 srcInc;
        sint32 dstInc;
        bool finished;
        bool irqRaised;
        uint32 counter;

        /*struct XferUnit {
            uint32 srcAddress;
            uint32 dstAddress;
            uint32 data;
            uint32 unitSize;
        };

        std::vector<XferUnit> units;*/
    };

    struct MemoryWriteInfo {
        uint64 vdp1Frame;
        ymir::debug::SH2MemoryAccessOrigin origin;
        uint8 dmaChannel;
        uint32 instructionPC;
        uint32 callerReturnAddress;
        uint32 callerTarget;
        uint32 address;
        uint32 value;
        uint8 width;
        std::array<uint32, 4> callerTargets{};
        uint8 callerTargetCount = 0;
    };

    struct MemoryReadInfo {
        uint64 vdp1Frame;
        ymir::debug::SH2MemoryAccessOrigin origin;
        uint8 dmaChannel;
        uint32 instructionPC;
        uint32 callerReturnAddress;
        uint32 callerTarget;
        uint32 address;
        uint8 width;
    };

    struct MemoryReadRegisterSnapshotInfo {
        bool available = false;
        ymir::debug::SH2RegisterSnapshot registers{};
    };

    std::unique_ptr<InstructionBuffer> instructions;
    uint64 currentEmulationFrame = 0;
    uint64 totalInstructions = 0;
    util::RingBuffer<InterruptInfo, 1024> interrupts;
    util::RingBuffer<ExceptionInfo, 1024> exceptions;
    util::RingBuffer<DivisionInfo, 1024> divisions;
    std::array<util::RingBuffer<DMAInfo, 1024>, 2> dmaTransfers;
    std::deque<MemoryWriteInfo> memoryWrites;
    size_t memoryWriteMaxRows = 250'000;
    uint64 memoryWritesDropped = 0;
    util::RingBuffer<MemoryReadInfo, 250000> memoryReads;
    std::unique_ptr<std::deque<MemoryReadRegisterSnapshotInfo>> memoryReadRegisterSnapshots;
    uint64 memoryReadsDropped = 0;

    struct DivisionStatistics {
        uint64 div32s = 0;
        uint64 div64s = 0;
        uint64 overflows = 0;
        uint64 interrupts = 0;

        void Clear() {
            div32s = 0;
            div64s = 0;
            overflows = 0;
            interrupts = 0;
        }
    } divStats;

    struct DMAStatistics {
        uint64 numTransfers = 0;
        uint64 bytesTransferred = 0;
        uint64 interrupts = 0;

        void Clear() {
            numTransfers = 0;
            bytesTransferred = 0;
            interrupts = 0;
        }
    };

    std::array<DMAStatistics, 2> dmaStats;

    SH2ExecAnalyst execAnalyst;

    void SetInstructionTraceEnabled(bool enable);
    void SetEmulationFrameIndex(uint64 frameIndex) { currentEmulationFrame = frameIndex; }
    [[nodiscard]] InstructionTraceInfo GetInstructionTraceInfo() const;
    template <typename TCallback>
    InstructionTraceInfo VisitInstructionTrace(TCallback &&callback) const {
        auto info = GetInstructionTraceInfo();
        if (!instructions) {
            return info;
        }
        for (size_t index = 0; index < info.rows; ++index) {
            const auto entry = instructions->Read(index);
            if (index == 0) {
                info.firstFrame = entry.emulationFrame;
            }
            info.lastFrame = entry.emulationFrame;
            callback(entry);
        }
        return info;
    }

private:
    uint32 m_interruptCounter = 0;
    uint32 m_divisionCounter = 0;
    std::array<uint32, 2> m_dmaCounter = {0, 0};

    // -------------------------------------------------------------------------
    // ISH2Tracer implementation

    void Attached() final;
    void Detached() final;

    void Reset(uint32 pc, uint32 sp, bool watchdogInitiated) final;

    void ExecuteInstruction(uint32 pc, uint16 opcode, bool delaySlot) final;
    void MemoryWrite(ymir::debug::SH2MemoryAccessOrigin origin, uint8 dmaChannel, uint32 instructionPC,
                     uint32 address, uint8 width, uint32 value) final;
    void MemoryRead(ymir::debug::SH2MemoryAccessOrigin origin, uint8 dmaChannel, uint32 instructionPC,
                    uint32 address, uint8 width) final;
    void MemoryRead(ymir::debug::SH2MemoryAccessOrigin origin, uint8 dmaChannel, uint32 instructionPC,
                    uint32 address, uint8 width, const ymir::debug::SH2RegisterSnapshot *registers) final;
    bool IsMemoryReadTracingEnabled() const final { return traceMemoryReads; }
    bool IsMemoryReadRegisterSnapshotTracingEnabled() const final { return traceMemoryReadRegisterSnapshots; }
    bool ShouldCaptureMemoryReadRegisterSnapshot(uint32 instructionPC, uint32 address) const final {
        return traceMemoryReadRegisterSnapshots && IsMemoryReadFrameInRange()
               && (!memoryReadPCFilterEnabled || instructionPC == memoryReadPC)
               && (!memoryReadAddressRangeEnabled
                   || (address >= memoryReadAddressBegin && address < memoryReadAddressEnd));
    }
    bool IsMemoryWriteTracingEnabled() const final { return traceMemoryWrites; }
    void DelaySlot(uint32 pc, uint32 target) final;
    void Branch(uint32 pc, uint32 target) final;
    void BranchDelay(uint32 target) final;
    void Call(uint32 target) final;
    void Return(uint32 target) final;
    void ReturnFromException(uint32 target, uint32 newSP) final;
    void Interrupt(uint8 vecNum, uint8 level, ymir::sh2::InterruptSource source, uint32 pc) final;
    void Exception(uint8 vecNum, uint32 oldPC, uint32 oldSR, uint32 oldSP, uint32 newPC) final;
    void Trap(uint8 vecNum, uint32 oldPC, uint32 oldSP, uint32 newPC) final;
    void ChangeStack(uint32 newSP) final;
    void ResizeStack(uint32 oldSP, uint32 newSP) final;
    void PushRegisterToStack(uint8 rn, uint32 oldSP, uint32 newSP) final;
    void PushToStack(ymir::debug::SH2StackValueType type, uint32 newSP) final;
    void PopFromStack(uint32 newSP) final;

    void Begin32x32Division(sint32 dividend, sint32 divisor, bool overflowIntrEnable) final;
    void Begin64x32Division(sint64 dividend, sint32 divisor, bool overflowIntrEnable) final;
    void EndDivision(sint32 quotient, sint32 remainder, bool overflow) final;

    void DMAXferBegin(uint32 channel, uint32 srcAddress, uint32 dstAddress, uint32 count, uint32 unitSize,
                      sint32 srcInc, sint32 dstInc) final;
    void DMAXferData(uint32 channel, uint32 srcAddress, uint32 dstAddress, uint32 data, uint32 unitSize) final;
    void DMAXferEnd(uint32 channel, bool irqRaised) final;
};

} // namespace app
