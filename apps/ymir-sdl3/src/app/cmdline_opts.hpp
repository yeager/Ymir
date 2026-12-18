#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

namespace app {

struct ScheduledControlPadInput {
    unsigned frame = 0;
    std::uint16_t buttonMask = 0;
    unsigned holdFrames = 0;
};

struct ScheduledShuttleMouseInput {
    unsigned port = 0;
    int connectFrame = -1;
    unsigned frame = 0;
    int deltaX = 0;
    int deltaY = 0;
    std::uint8_t buttonMask = 0;
    unsigned holdFrames = 0;
};

struct CommandLineOptions {
    std::filesystem::path gameDiscPath;
    std::filesystem::path profilePath;
    bool forceUserProfile;
    bool fullScreen;
    bool startPaused;
    bool startFastForward;
    bool enableDebugTracing;
    std::filesystem::path pndFetchTracePath;
    uint64_t pndFetchFirstFrame = 0;
    uint64_t pndFetchEndFrame = 64;
    uint32_t pndFetchFirstRow = 0;
    uint32_t pndFetchEndRow = 512;
    unsigned captureLoadStateSlot = 0;
    unsigned captureFramesAfterLoad = 0;
    unsigned captureFramesFromBoot = 0;
    bool captureControlPadStart = false;
    unsigned captureControlPadStartFrame = 0;
    unsigned captureControlPadStartHoldFrames = 0;
    bool captureControlPadStartRepeat = false;
    unsigned captureControlPadStartRepeatFrame = 0;
    unsigned captureControlPadStartRepeatHoldFrames = 0;
    bool captureControlPadA = false;
    unsigned captureControlPadAFrame = 0;
    unsigned captureControlPadAHoldFrames = 0;
    bool captureControlPadARepeat = false;
    unsigned captureControlPadARepeatFrame = 0;
    unsigned captureControlPadARepeatHoldFrames = 0;
    bool captureControlPadDown = false;
    unsigned captureControlPadDownFrame = 0;
    unsigned captureControlPadDownHoldFrames = 0;
    std::vector<ScheduledControlPadInput> captureControlPadInputs;
    std::vector<ScheduledShuttleMouseInput> captureShuttleMouseInputs;
    unsigned captureShuttleMousePort = 1;
    int captureShuttleMouseConnectFrame = -1;
    bool captureControlPadC = false;
    unsigned captureControlPadCFrame = 0;
    unsigned captureControlPadCHoldFrames = 0;
    bool dumpMemoryAtStartup = false;
    bool captureScreenshotAtEnd = false;
    unsigned captureSaveStateSlot = 0;
    bool captureNoPresent = false;
    bool captureNoInstructionTrace = false;
    bool captureNoRender = false;
    bool captureVDP2MemoryWrites = false;
    bool captureSCUDMATrace = false;
    bool captureSCUDSPDMATrace = false;
    unsigned captureSCUDSPDMAFrameBegin = 0, captureSCUDSPDMAFrameEnd = 0;
    std::filesystem::path captureVDP2RenderStatePath;
    std::filesystem::path captureVDP2RenderedFramesPath;
    std::filesystem::path captureVDPFrameSnapshotsPath;
    bool captureVDPFrameSnapshotsRange = false;
    unsigned captureVDPFrameSnapshotsBegin = 0, captureVDPFrameSnapshotsEnd = 0;
    std::filesystem::path captureVDP2LayerOutputsPath;
    bool captureVDP2RenderStateFrameRange = false;
    unsigned captureVDP2RenderStateFrameBegin = 0, captureVDP2RenderStateFrameEnd = 0;
    bool captureVDP2RenderStateRowRange = false;
    unsigned captureVDP2RenderStateRowBegin = 0, captureVDP2RenderStateRowEnd = 0;
    unsigned captureVDP2MemoryMaxRows = 250000;
    bool captureVDP2FrameRange = false;
    unsigned captureVDP2FrameBegin = 0;
    unsigned captureVDP2FrameEnd = 0;
    bool captureSH2MemoryReads = false;
    bool captureSH2MemoryReadAddressRange = false;
    unsigned captureSH2MemoryReadBegin = 0;
    unsigned captureSH2MemoryReadEnd = 0;
    bool captureSH2MemoryReadPCFilter = false;
    unsigned captureSH2MemoryReadPC = 0;
    bool captureSH2MemoryReadRegisterSnapshots = false;
    bool captureSH2MemoryReadFrameRange = false;
    unsigned captureSH2MemoryReadFrameBegin = 0;
    unsigned captureSH2MemoryReadFrameEnd = 0;
    bool captureSH2MemoryWrites = false;
    unsigned captureSH2MemoryWriteBegin = 0;
    unsigned captureSH2MemoryWriteEnd = 0;
    unsigned captureSH2MemoryWriteMaxRows = 250000;
    bool captureSH2MemoryWriteFrameRange = false;
    unsigned captureSH2MemoryWriteFrameBegin = 0;
    unsigned captureSH2MemoryWriteFrameEnd = 0;
    bool captureSCUDMAData = false;
    unsigned captureSCUDMADataBegin = 0;
    unsigned captureSCUDMADataEnd = 0;
    unsigned captureSCUDMADataMaxRows = 1'000'000;
    std::filesystem::path vdp2PixelFetchTracePath;
    uint64_t vdp2PixelFetchFirstFrame = 0;
    uint64_t vdp2PixelFetchEndFrame = 1;
    uint32_t vdp2PixelFetchFirstRow = 0;
    uint32_t vdp2PixelFetchEndRow = 224;
    uint32_t vdp2PixelFetchFirstX = 0;
    uint32_t vdp2PixelFetchEndX = 320;
};

} // namespace app
