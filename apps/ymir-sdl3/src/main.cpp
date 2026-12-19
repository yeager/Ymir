#include "app/app.hpp"
#include "app/capture_option_values.hpp"

#include <util/os_exception_handler.hpp>
#include <ymir/util/thread_name.hpp>
#include <ymir/hw/smpc/peripheral/peripheral_state_common.hpp>

#include <cxxopts.hpp>
#include <fmt/format.h>

#if defined(__APPLE__)
    #include <objc/message.h>
#endif

#include <charconv>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

int main(int argc, char **argv) {
    constexpr unsigned kMaxCaptureFrames = 60000;
    constexpr unsigned kMaxSCUDMADataRows = 10'000'000;
    constexpr unsigned kMaxVDP2MemoryTraceRows = 10'000'000;
    constexpr unsigned kMaxSH2MemoryTraceRows = 10'000'000;
#if defined(_WIN32)
    // NOTE: Setting the main thread name on Linux and macOS replaces the process name displayed on tools like `top`.
    util::SetCurrentThreadName("Main thread");
#endif

    bool showHelp = false;
    bool enableAllExceptions = false;

    app::CommandLineOptions progOpts{};
    cxxopts::Options options("Ymir", "Ymir - Sega Saturn emulator");
    options.add_options()("d,disc", "Path to Saturn disc image (.ccd, .chd, .cue, .iso, .mds)",
                          cxxopts::value(progOpts.gameDiscPath));
    options.add_options()("p,profile", "Path to profile directory", cxxopts::value(progOpts.profilePath));
    options.add_options()("u,user", "Force user profile",
                          cxxopts::value(progOpts.forceUserProfile)->default_value("false"));
    options.add_options()("h,help", "Display help text", cxxopts::value(showHelp)->default_value("false"));
    options.add_options()("f,fullscreen", "Start in fullscreen mode",
                          cxxopts::value(progOpts.fullScreen)->default_value("false"));
    options.add_options()("P,paused", "Start paused", cxxopts::value(progOpts.startPaused)->default_value("false"));
    options.add_options()("F,fast-forward", "Start in fast-forward mode",
                          cxxopts::value(progOpts.startFastForward)->default_value("false"));
    options.add_options()("D,debug", "Start with debug tracing enabled",
                          cxxopts::value(progOpts.enableDebugTracing)->default_value("false"));
    options.add_options()("load-state", "Load save-state slot after media initialization",
                          cxxopts::value(progOpts.captureLoadStateSlot)->default_value("0"));
    options.add_options()("capture-frames", "Run this many frames after loading a state, then dump memory",
                          cxxopts::value(progOpts.captureFramesAfterLoad)->default_value("0"));
    options.add_options()("capture-boot-frames", "Run this many frames after normal disc boot, then dump memory",
                          cxxopts::value(progOpts.captureFramesFromBoot)->default_value("0"));
    options.add_options()("capture-start-frame", "Zero-based capture frame at which to assert Control Pad 1 Start",
                          cxxopts::value(progOpts.captureControlPadStartFrame));
    options.add_options()("capture-start-hold", "Number of capture frames to hold Control Pad 1 Start",
                          cxxopts::value(progOpts.captureControlPadStartHoldFrames));
    options.add_options()("capture-start-repeat-frame", "Zero-based capture frame for a second Control Pad 1 Start press",
                          cxxopts::value(progOpts.captureControlPadStartRepeatFrame));
    options.add_options()("capture-start-repeat-hold", "Number of capture frames to hold the second Control Pad 1 Start press",
                          cxxopts::value(progOpts.captureControlPadStartRepeatHoldFrames));
    options.add_options()("capture-a-frame", "Zero-based capture frame at which to assert Control Pad 1 A",
                          cxxopts::value(progOpts.captureControlPadAFrame));
    options.add_options()("capture-a-hold", "Number of capture frames to hold Control Pad 1 A",
                          cxxopts::value(progOpts.captureControlPadAHoldFrames));
    options.add_options()("capture-a-repeat-frame", "Zero-based capture frame for a second Control Pad 1 A press",
                          cxxopts::value(progOpts.captureControlPadARepeatFrame));
    options.add_options()("capture-a-repeat-hold", "Number of capture frames to hold the second Control Pad 1 A press",
                          cxxopts::value(progOpts.captureControlPadARepeatHoldFrames));
    options.add_options()("capture-down-frame", "Zero-based capture frame at which to assert Control Pad 1 Down",
                          cxxopts::value(progOpts.captureControlPadDownFrame));
    options.add_options()("capture-down-hold", "Number of capture frames to hold Control Pad 1 Down",
                          cxxopts::value(progOpts.captureControlPadDownHoldFrames));
    options.add_options()("capture-pad-input",
                          "Schedule Control Pad 1 input as FRAME:BUTTON:HOLD (repeatable; all standard buttons)",
                          cxxopts::value<std::vector<std::string>>());
    options.add_options()("capture-mouse-port",
                          "Saturn port for scheduled Shuttle Mouse input (1 or 2, default 1)",
                          cxxopts::value(progOpts.captureShuttleMousePort));
    options.add_options()("capture-mouse-connect-frame",
                          "Connect the scheduled Shuttle Mouse at this zero-based capture frame",
                          cxxopts::value(progOpts.captureShuttleMouseConnectFrame));
    options.add_options()("capture-mouse-input",
                          "Schedule Shuttle Mouse input as FRAME:DX:DY:BUTTON:HOLD (repeatable; relative motion is one frame; button is none/start/left/middle/right)",
                          cxxopts::value<std::vector<std::string>>());
    options.add_options()("capture-c-frame", "Zero-based capture frame at which to assert Control Pad 1 C",
                          cxxopts::value(progOpts.captureControlPadCFrame));
    options.add_options()("capture-c-hold", "Number of capture frames to hold Control Pad 1 C",
                          cxxopts::value(progOpts.captureControlPadCHoldFrames));
    options.add_options()("dump-memory", "Dump memory after optional state load",
                          cxxopts::value(progOpts.dumpMemoryAtStartup)->default_value("false"));
    options.add_options()("capture-screenshot", "Save a screenshot after a deterministic frame capture",
                          cxxopts::value(progOpts.captureScreenshotAtEnd)->default_value("false"));
    options.add_options()("capture-save-state", "Save this slot after a deterministic frame capture",
                          cxxopts::value(progOpts.captureSaveStateSlot)->default_value("0"));
    options.add_options()("capture-no-present", "Run a deterministic frame capture without presenting GUI frames",
                          cxxopts::value(progOpts.captureNoPresent)->default_value("false"));
    options.add_options()("capture-no-instruction-trace",
                          "Keep SH-2 instruction tracing disabled during a debug capture",
                          cxxopts::value(progOpts.captureNoInstructionTrace)->default_value("false"));
    options.add_options()("capture-no-render", "Run a memory/trace-only capture with the VDP null renderer",
                          cxxopts::value(progOpts.captureNoRender)->default_value("false"));
    options.add_options()("trace-vdp2-writes", "Record bounded VDP2 VRAM/CRAM writes during a frame capture",
                          cxxopts::value(progOpts.captureVDP2MemoryWrites)->default_value("false"));
    options.add_options()("trace-scu-dsp-dma-frame-range",
                          "Capture SCU DSP DMA starts in the half-open VDP1 frame interval BEGIN:END",
                          cxxopts::value<std::string>());
    options.add_options()("trace-scu-dma", "Record SCU DMA transfer starts during a frame capture",
                          cxxopts::value(progOpts.captureSCUDMATrace)->default_value("false"));
    options.add_options()("trace-vdp2-render-state", "Write bounded NBG0 render-state CSV to this path",
                          cxxopts::value(progOpts.captureVDP2RenderStatePath));
    options.add_options()("trace-vdp2-rendered-frames",
                          "Write per-pass composed RGBX8888LE software-renderer frames for the selected frame range",
                          cxxopts::value(progOpts.captureVDP2RenderedFramesPath));
    options.add_options()("capture-vdp-frame-snapshots",
                          "Write VDP1/VDP2 VRAM, CRAM, registers, and framebuffers for a selected VDP1 frame range",
                          cxxopts::value(progOpts.captureVDPFrameSnapshotsPath));
    options.add_options()("capture-vdp-frame-snapshots-frame-range",
                          "Half-open VDP1 frame range BEGIN:END for hardware-state snapshots",
                          cxxopts::value<std::string>());
    options.add_options()("trace-vdp2-layer-outputs",
                          "Write bounded pre-composition VDP2 layer pixels and priorities to this path",
                          cxxopts::value(progOpts.captureVDP2LayerOutputsPath));
    options.add_options()("trace-vdp2-render-state-frame-range", "Half-open VDP1 frame range BEGIN:END for render-state samples",
                          cxxopts::value<std::string>());
    options.add_options()("trace-vdp2-render-state-row-range", "Half-open rendered row range BEGIN:END for render-state samples",
                          cxxopts::value<std::string>());
    options.add_options()("trace-vdp2-writes-max-rows", "Maximum VDP2 VRAM/CRAM writes to retain",
                          cxxopts::value(progOpts.captureVDP2MemoryMaxRows)->default_value("250000"));
    options.add_options()("trace-vdp2-writes-frame-range",
                          "Restrict VDP2 write tracing to VDP1 frames in the half-open BEGIN:END interval",
                          cxxopts::value<std::string>());
    options.add_options()("trace-sh2-reads-begin", "First physical bus address for a bounded SH-2 data-read trace",
                          cxxopts::value(progOpts.captureSH2MemoryReadBegin));
    options.add_options()("trace-sh2-reads-end", "Exclusive physical bus address for a bounded SH-2 data-read trace",
                          cxxopts::value(progOpts.captureSH2MemoryReadEnd));
    options.add_options()("trace-sh2-reads-frame-range",
                          "Restrict SH-2 data-read tracing to VDP1 frames in the half-open BEGIN:END interval",
                          cxxopts::value<std::string>());
    options.add_options()("trace-sh2-reads-pc", "Capture SH-2 data reads executed by this exact instruction PC",
                          cxxopts::value(progOpts.captureSH2MemoryReadPC));
    options.add_options()("trace-sh2-read-registers",
                          "Write a companion CSV of CPU registers at each address-matched SH-2 data read",
                          cxxopts::value(progOpts.captureSH2MemoryReadRegisterSnapshots)->default_value("false"));
    options.add_options()("trace-sh2-writes-begin", "First physical bus address for a bounded SH-2 data-write trace",
                          cxxopts::value(progOpts.captureSH2MemoryWriteBegin));
    options.add_options()("trace-sh2-writes-end", "Exclusive physical bus address for a bounded SH-2 data-write trace",
                          cxxopts::value(progOpts.captureSH2MemoryWriteEnd));
    options.add_options()("trace-sh2-writes-max-rows", "Maximum SH-2 data-write rows to retain",
                          cxxopts::value(progOpts.captureSH2MemoryWriteMaxRows)->default_value("250000"));
    options.add_options()("trace-sh2-writes-frame-range",
                          "Restrict SH-2 data-write tracing to VDP1 frames in the half-open BEGIN:END interval",
                          cxxopts::value<std::string>());
    options.add_options()("trace-scu-dma-payload-begin", "First bus address for a bounded SCU DMA payload trace",
                          cxxopts::value(progOpts.captureSCUDMADataBegin));
    options.add_options()("trace-scu-dma-payload-end", "Exclusive bus address for a bounded SCU DMA payload trace",
                          cxxopts::value(progOpts.captureSCUDMADataEnd));
    options.add_options()("trace-scu-dma-payload-max-rows", "Maximum matching SCU DMA payload writes to retain",
                          cxxopts::value(progOpts.captureSCUDMADataMaxRows)->default_value("1000000"));
    options.add_options()("pnd-fetch-trace", "Write bounded VDP2 NBG1/NBG2 PND fetch CSV",
                          cxxopts::value(progOpts.pndFetchTracePath));
    options.add_options()("pnd-fetch-first-frame", "First frame to trace (inclusive)",
                          cxxopts::value(progOpts.pndFetchFirstFrame)->default_value("0"));
    options.add_options()("pnd-fetch-end-frame", "Frame end to trace (exclusive, maximum 64-frame range)",
                          cxxopts::value(progOpts.pndFetchEndFrame)->default_value("64"));
    options.add_options()("pnd-fetch-first-row", "First VCNT row to trace (inclusive)",
                          cxxopts::value(progOpts.pndFetchFirstRow)->default_value("0"));
    options.add_options()("pnd-fetch-end-row", "VCNT row end to trace (exclusive)",
                          cxxopts::value(progOpts.pndFetchEndRow)->default_value("512"));
    options.add_options()("vdp2-pixel-fetch-trace", "Write a bounded VDP2 normal-scroll pixel provenance CSV",
                          cxxopts::value(progOpts.vdp2PixelFetchTracePath));
    options.add_options()("vdp2-pixel-fetch-first-frame", "First VDP2 frame index to trace (inclusive)",
                          cxxopts::value(progOpts.vdp2PixelFetchFirstFrame)->default_value("0"));
    options.add_options()("vdp2-pixel-fetch-end-frame", "VDP2 frame index end to trace (exclusive)",
                          cxxopts::value(progOpts.vdp2PixelFetchEndFrame)->default_value("1"));
    options.add_options()("vdp2-pixel-fetch-first-row", "First VCNT row to trace (inclusive)",
                          cxxopts::value(progOpts.vdp2PixelFetchFirstRow)->default_value("0"));
    options.add_options()("vdp2-pixel-fetch-end-row", "VCNT row end to trace (exclusive)",
                          cxxopts::value(progOpts.vdp2PixelFetchEndRow)->default_value("224"));
    options.add_options()("vdp2-pixel-fetch-first-x", "First output pixel column to trace (inclusive)",
                          cxxopts::value(progOpts.vdp2PixelFetchFirstX)->default_value("0"));
    options.add_options()("vdp2-pixel-fetch-end-x", "Output pixel column end to trace (exclusive)",
                          cxxopts::value(progOpts.vdp2PixelFetchEndX)->default_value("320"));
    options.add_options()("E,exceptions", "Capture all unhandled exceptions",
                          cxxopts::value(enableAllExceptions)->default_value("false"));
    options.parse_positional({"disc"});
    options.positional_help("path to disc image");
    options.show_positional_help();

#if !Ymir_LOCAL_BUILD
    try {
#endif
        auto result = options.parse(argc, argv);
        const auto parseRenderStateRange = [&](const char *option, bool &enabled, unsigned &begin, unsigned &end) {
            if (result.count(option) == 0) return true;
            const std::string spec = result[option].as<std::string>();
            const size_t separator = spec.find(':');
            const auto parseBound = [](std::string_view text, unsigned &value) {
                const auto [parsed, error] = std::from_chars(text.data(), text.data() + text.size(), value);
                return error == std::errc{} && parsed == text.data() + text.size();
            };
            if (separator == std::string::npos || spec.find(':', separator + 1) != std::string::npos ||
                !parseBound(std::string_view(spec).substr(0, separator), begin) ||
                !parseBound(std::string_view(spec).substr(separator + 1), end) || begin >= end) {
                fmt::println("invalid --{} '{}'; expected nonempty BEGIN:END", option, spec);
                return false;
            }
            enabled = true;
            return true;
        };
        if (!parseRenderStateRange("trace-vdp2-render-state-frame-range",
                                   progOpts.captureVDP2RenderStateFrameRange,
                                   progOpts.captureVDP2RenderStateFrameBegin,
                                   progOpts.captureVDP2RenderStateFrameEnd) ||
            !parseRenderStateRange("trace-vdp2-render-state-row-range",
                                   progOpts.captureVDP2RenderStateRowRange,
                                   progOpts.captureVDP2RenderStateRowBegin,
                                   progOpts.captureVDP2RenderStateRowEnd)) return -1;
        if (!parseRenderStateRange("capture-vdp-frame-snapshots-frame-range",
                                   progOpts.captureVDPFrameSnapshotsRange,
                                   progOpts.captureVDPFrameSnapshotsBegin,
                                   progOpts.captureVDPFrameSnapshotsEnd)) return -1;
        if (progOpts.captureVDPFrameSnapshotsRange != !progOpts.captureVDPFrameSnapshotsPath.empty() ||
            (progOpts.captureVDPFrameSnapshotsRange &&
             (!progOpts.enableDebugTracing || (progOpts.captureFramesAfterLoad == 0 && progOpts.captureFramesFromBoot == 0) ||
              !progOpts.dumpMemoryAtStartup || progOpts.captureNoRender ||
              progOpts.captureVDPFrameSnapshotsEnd - progOpts.captureVDPFrameSnapshotsBegin > 500))) {
            fmt::println("--capture-vdp-frame-snapshots requires its frame range, --debug, a rendered frame capture, and --dump-memory (maximum 500 frames)");
            return -1;
        }
        const bool renderStateTrace = !progOpts.captureVDP2RenderStatePath.empty();
        const bool renderedFrameTrace = !progOpts.captureVDP2RenderedFramesPath.empty();
        const bool layerOutputTrace = !progOpts.captureVDP2LayerOutputsPath.empty();
        if (renderedFrameTrace && (!renderStateTrace || !progOpts.captureVDP2RenderStateFrameRange)) {
            fmt::println("--trace-vdp2-rendered-frames requires --trace-vdp2-render-state and its frame range");
            return -1;
        }
        if (layerOutputTrace && (!renderStateTrace || !progOpts.captureVDP2RenderStateFrameRange)) {
            fmt::println("--trace-vdp2-layer-outputs requires --trace-vdp2-render-state and its frame range");
            return -1;
        }
        if ((progOpts.captureVDP2RenderStateFrameRange || progOpts.captureVDP2RenderStateRowRange) &&
            !renderStateTrace) {
            fmt::println("render-state frame/row ranges require --trace-vdp2-render-state");
            return -1;
        }
        if (renderStateTrace &&
            (!progOpts.captureVDP2RenderStateFrameRange || !progOpts.captureVDP2RenderStateRowRange ||
             !progOpts.enableDebugTracing ||
             (progOpts.captureFramesAfterLoad == 0 && progOpts.captureFramesFromBoot == 0) ||
             !progOpts.dumpMemoryAtStartup ||
             progOpts.captureNoRender || progOpts.captureVDP2RenderStateRowEnd > 1024)) {
            fmt::println("--trace-vdp2-render-state requires both ranges, --debug, a rendered frame capture, and --dump-memory");
            return -1;
        }
        if (renderStateTrace &&
            (static_cast<std::uint64_t>(progOpts.captureVDP2RenderStateFrameEnd -
                                   progOpts.captureVDP2RenderStateFrameBegin) *
                 (progOpts.captureVDP2RenderStateRowEnd - progOpts.captureVDP2RenderStateRowBegin) >
             500'000)) {
            fmt::println("--trace-vdp2-render-state range may cover at most 500000 frame-row pairs");
            return -1;
        }
        if (result.count("trace-vdp2-writes-frame-range") != 0) {
            const std::string spec = result["trace-vdp2-writes-frame-range"].as<std::string>();
            const size_t separator = spec.find(':');
            const auto parseFrame = [](std::string_view text, unsigned &value) {
                const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
                return error == std::errc{} && end == text.data() + text.size();
            };
            if (separator == std::string::npos || spec.find(':', separator + 1) != std::string::npos ||
                !parseFrame(std::string_view(spec).substr(0, separator), progOpts.captureVDP2FrameBegin) ||
                !parseFrame(std::string_view(spec).substr(separator + 1), progOpts.captureVDP2FrameEnd) ||
                progOpts.captureVDP2FrameBegin >= progOpts.captureVDP2FrameEnd) {
                fmt::println("invalid --trace-vdp2-writes-frame-range '{}'; expected nonempty BEGIN:END", spec);
                return -1;
            }
            progOpts.captureVDP2FrameRange = true;
        }
        if (result.count("trace-scu-dsp-dma-frame-range") != 0) {
            const std::string spec = result["trace-scu-dsp-dma-frame-range"].as<std::string>();
            const size_t separator = spec.find(':');
            const auto parseFrame = [](std::string_view text, unsigned &value) {
                const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
                return error == std::errc{} && end == text.data() + text.size();
            };
            if (separator == std::string::npos || spec.find(':', separator + 1) != std::string::npos ||
                !parseFrame(std::string_view(spec).substr(0, separator), progOpts.captureSCUDSPDMAFrameBegin) ||
                !parseFrame(std::string_view(spec).substr(separator + 1), progOpts.captureSCUDSPDMAFrameEnd) ||
                progOpts.captureSCUDSPDMAFrameBegin >= progOpts.captureSCUDSPDMAFrameEnd) {
                fmt::println("invalid --trace-scu-dsp-dma-frame-range '{}'; expected nonempty BEGIN:END", spec);
                return -1;
            }
            progOpts.captureSCUDSPDMATrace = true;
        }
        if (result.count("trace-sh2-reads-frame-range") != 0) {
            const std::string spec = result["trace-sh2-reads-frame-range"].as<std::string>();
            const size_t separator = spec.find(':');
            const auto parseFrame = [](std::string_view text, unsigned &value) {
                const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
                return error == std::errc{} && end == text.data() + text.size();
            };
            if (separator == std::string::npos || spec.find(':', separator + 1) != std::string::npos ||
                !parseFrame(std::string_view(spec).substr(0, separator), progOpts.captureSH2MemoryReadFrameBegin) ||
                !parseFrame(std::string_view(spec).substr(separator + 1), progOpts.captureSH2MemoryReadFrameEnd) ||
                progOpts.captureSH2MemoryReadFrameBegin >= progOpts.captureSH2MemoryReadFrameEnd) {
                fmt::println("invalid --trace-sh2-reads-frame-range '{}'; expected nonempty BEGIN:END", spec);
                return -1;
            }
            progOpts.captureSH2MemoryReadFrameRange = true;
        }
        if (result.count("trace-sh2-writes-frame-range") != 0) {
            const std::string spec = result["trace-sh2-writes-frame-range"].as<std::string>();
            const size_t separator = spec.find(':');
            const auto parseFrame = [](std::string_view text, unsigned &value) {
                const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
                return error == std::errc{} && end == text.data() + text.size();
            };
            if (separator == std::string::npos || spec.find(':', separator + 1) != std::string::npos ||
                !parseFrame(std::string_view(spec).substr(0, separator), progOpts.captureSH2MemoryWriteFrameBegin) ||
                !parseFrame(std::string_view(spec).substr(separator + 1), progOpts.captureSH2MemoryWriteFrameEnd) ||
                progOpts.captureSH2MemoryWriteFrameBegin >= progOpts.captureSH2MemoryWriteFrameEnd) {
                fmt::println("invalid --trace-sh2-writes-frame-range '{}'; expected nonempty BEGIN:END", spec);
                return -1;
            }
            progOpts.captureSH2MemoryWriteFrameRange = true;
        }
        progOpts.captureControlPadStart = result.count("capture-start-frame") != 0
                                           || result.count("capture-start-hold") != 0;
        progOpts.captureControlPadStartRepeat = result.count("capture-start-repeat-frame") != 0
                                                 || result.count("capture-start-repeat-hold") != 0;
        progOpts.captureControlPadA = result.count("capture-a-frame") != 0 || result.count("capture-a-hold") != 0;
        progOpts.captureControlPadARepeat = result.count("capture-a-repeat-frame") != 0
                                             || result.count("capture-a-repeat-hold") != 0;
        progOpts.captureControlPadDown = result.count("capture-down-frame") != 0
                                         || result.count("capture-down-hold") != 0;
        progOpts.captureControlPadC = result.count("capture-c-frame") != 0 || result.count("capture-c-hold") != 0;
        if (result.count("capture-pad-input") != 0) {
            using Button = ymir::peripheral::Button;
            const auto parseFrame = [](std::string_view text, unsigned &value) {
                const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
                return error == std::errc{} && end == text.data() + text.size();
            };
            const auto buttonMask = [](std::string_view name) -> std::uint16_t {
                if (name == "up") return static_cast<std::uint16_t>(Button::Up);
                if (name == "down") return static_cast<std::uint16_t>(Button::Down);
                if (name == "left") return static_cast<std::uint16_t>(Button::Left);
                if (name == "right") return static_cast<std::uint16_t>(Button::Right);
                if (name == "start") return static_cast<std::uint16_t>(Button::Start);
                if (name == "a") return static_cast<std::uint16_t>(Button::A);
                if (name == "b") return static_cast<std::uint16_t>(Button::B);
                if (name == "c") return static_cast<std::uint16_t>(Button::C);
                if (name == "x") return static_cast<std::uint16_t>(Button::X);
                if (name == "y") return static_cast<std::uint16_t>(Button::Y);
                if (name == "z") return static_cast<std::uint16_t>(Button::Z);
                if (name == "l") return static_cast<std::uint16_t>(Button::L);
                if (name == "r") return static_cast<std::uint16_t>(Button::R);
                return 0;
            };
            for (const std::string &spec : app::CaptureOptionValues(result.arguments(), "capture-pad-input")) {
                const size_t first = spec.find(':');
                const size_t second = first == std::string::npos ? first : spec.find(':', first + 1);
                app::ScheduledControlPadInput input{};
                const std::uint16_t mask = second == std::string::npos
                                               ? 0
                                               : buttonMask(std::string_view(spec).substr(first + 1, second - first - 1));
                if (first == std::string::npos || second == std::string::npos
                    || !parseFrame(std::string_view(spec).substr(0, first), input.frame)
                    || !parseFrame(std::string_view(spec).substr(second + 1), input.holdFrames) || mask == 0
                    || input.holdFrames == 0) {
                    fmt::println("invalid --capture-pad-input '{}'; expected FRAME:BUTTON:HOLD with a supported "
                                 "button and nonzero hold",
                                 spec);
                    return -1;
                }
                input.buttonMask = mask;
                progOpts.captureControlPadInputs.push_back(input);
            }
        }
        if (progOpts.captureShuttleMousePort < 1 || progOpts.captureShuttleMousePort > 2) {
            fmt::println("invalid --capture-mouse-port; expected 1 or 2");
            return -1;
        }
        if (result.count("capture-mouse-input") != 0) {
            const auto parseSigned = [](std::string_view text, int &value) {
                const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
                return error == std::errc{} && end == text.data() + text.size();
            };
            const auto parseFrame = [](std::string_view text, unsigned &value) {
                const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
                return error == std::errc{} && end == text.data() + text.size();
            };
            const auto buttonMask = [](std::string_view name) -> std::uint8_t {
                if (name == "none") return 0;
                if (name == "start") return 1U << 0;
                if (name == "left") return 1U << 1;
                if (name == "middle") return 1U << 2;
                if (name == "right") return 1U << 3;
                return 0xFF;
            };
            for (const std::string &spec : app::CaptureOptionValues(result.arguments(), "capture-mouse-input")) {
                size_t fields[4]{};
                fields[0] = spec.find(':');
                for (size_t i = 1; i < 4 && fields[i - 1] != std::string::npos; ++i) {
                    fields[i] = spec.find(':', fields[i - 1] + 1);
                }
                app::ScheduledShuttleMouseInput input{};
                const auto field = [&](size_t i) -> std::string_view {
                    const size_t start = i == 0 ? 0 : fields[i - 1] + 1;
                    const size_t end = i < 4 ? fields[i] : spec.size();
                    if (start > spec.size() || end == std::string::npos || end < start) return {};
                    return std::string_view(spec).substr(start, end - start);
                };
                const auto mask = buttonMask(field(3));
                if (fields[0] == std::string::npos || fields[1] == std::string::npos ||
                    fields[2] == std::string::npos || fields[3] == std::string::npos ||
                    spec.find(':', fields[3] + 1) != std::string::npos ||
                    !parseFrame(field(0), input.frame) || !parseSigned(field(1), input.deltaX) ||
                    !parseSigned(field(2), input.deltaY) || !parseFrame(field(4), input.holdFrames) ||
                    mask == 0xFF || input.holdFrames == 0 || input.deltaX < -256 || input.deltaX > 255 ||
                    input.deltaY < -256 || input.deltaY > 255) {
                    fmt::println("invalid --capture-mouse-input '{}'; expected FRAME:DX:DY:BUTTON:HOLD", spec);
                    return -1;
                }
                input.buttonMask = mask;
                input.port = progOpts.captureShuttleMousePort - 1;
                input.connectFrame = progOpts.captureShuttleMouseConnectFrame;
                progOpts.captureShuttleMouseInputs.push_back(input);
            }
        }
        const bool readAddressBeginSpecified = result.count("trace-sh2-reads-begin") != 0;
        const bool readAddressEndSpecified = result.count("trace-sh2-reads-end") != 0;
        progOpts.captureSH2MemoryReadAddressRange = readAddressBeginSpecified || readAddressEndSpecified;
        progOpts.captureSH2MemoryReadPCFilter = result.count("trace-sh2-reads-pc") != 0;
        progOpts.captureSH2MemoryReads = progOpts.captureSH2MemoryReadAddressRange
                                         || progOpts.captureSH2MemoryReadPCFilter;
        if (readAddressBeginSpecified != readAddressEndSpecified) {
            fmt::println("--trace-sh2-reads-begin and --trace-sh2-reads-end must be specified together");
            return -1;
        }
        if (progOpts.captureSH2MemoryReadFrameRange && !progOpts.captureSH2MemoryReads) {
            fmt::println("--trace-sh2-reads-frame-range requires an SH-2 read address range or PC filter");
            return -1;
        }
        if (progOpts.captureSH2MemoryReadRegisterSnapshots && !progOpts.captureSH2MemoryReads) {
            fmt::println("--trace-sh2-read-registers requires an SH-2 read address range or PC filter");
            return -1;
        }
        if (progOpts.captureSH2MemoryReadPCFilter && progOpts.captureSH2MemoryReadPC == 0) {
            fmt::println("--trace-sh2-reads-pc requires a nonzero instruction PC");
            return -1;
        }
        progOpts.captureSH2MemoryWrites = result.count("trace-sh2-writes-begin") != 0
                                          || result.count("trace-sh2-writes-end") != 0;
        if (progOpts.captureSH2MemoryWriteFrameRange && !progOpts.captureSH2MemoryWrites) {
            fmt::println("--trace-sh2-writes-frame-range requires --trace-sh2-writes-begin/end");
            return -1;
        }
        progOpts.captureSCUDMAData = result.count("trace-scu-dma-payload-begin") != 0
                                     || result.count("trace-scu-dma-payload-end") != 0;
        if (result.count("trace-scu-dma-payload-max-rows") != 0 && !progOpts.captureSCUDMAData) {
            fmt::println("--trace-scu-dma-payload-max-rows requires a payload address range");
            return -1;
        }
        if (progOpts.captureSCUDMAData
            && (progOpts.captureSCUDMADataMaxRows == 0 || progOpts.captureSCUDMADataMaxRows > kMaxSCUDMADataRows)) {
            fmt::println("--trace-scu-dma-payload-max-rows must be between 1 and {}", kMaxSCUDMADataRows);
            return -1;
        }
        if (progOpts.captureLoadStateSlot > 10) {
            fmt::println("--load-state must be between 1 and 10");
            return -1;
        }
        if (progOpts.captureSaveStateSlot > 10) {
            fmt::println("--capture-save-state must be between 1 and 10");
            return -1;
        }
        if (progOpts.captureFramesAfterLoad != 0
            && (progOpts.captureLoadStateSlot == 0 || !progOpts.dumpMemoryAtStartup)) {
            fmt::println("--capture-frames requires --load-state and --dump-memory");
            return -1;
        }
        if (progOpts.captureFramesAfterLoad != 0 && progOpts.captureFramesFromBoot != 0) {
            fmt::println("--capture-frames and --capture-boot-frames cannot be combined");
            return -1;
        }
        if (progOpts.captureFramesFromBoot != 0 && !progOpts.dumpMemoryAtStartup) {
            fmt::println("--capture-boot-frames requires --dump-memory");
            return -1;
        }
        if (progOpts.captureFramesAfterLoad > kMaxCaptureFrames || progOpts.captureFramesFromBoot > kMaxCaptureFrames) {
            fmt::println("frame capture must not exceed {} frames", kMaxCaptureFrames);
            return -1;
        }
        const unsigned captureFrameCount =
            progOpts.captureFramesAfterLoad != 0 ? progOpts.captureFramesAfterLoad : progOpts.captureFramesFromBoot;
        if (progOpts.captureScreenshotAtEnd && (captureFrameCount == 0 || !progOpts.dumpMemoryAtStartup)) {
            fmt::println("--capture-screenshot requires a frame capture and --dump-memory");
            return -1;
        }
        if (progOpts.captureSaveStateSlot != 0 && (captureFrameCount == 0 || !progOpts.dumpMemoryAtStartup)) {
            fmt::println("--capture-save-state requires a frame capture and --dump-memory");
            return -1;
        }
        if (progOpts.captureNoInstructionTrace &&
            (captureFrameCount == 0 || !progOpts.dumpMemoryAtStartup || !progOpts.enableDebugTracing)) {
            fmt::println("--capture-no-instruction-trace requires --debug, a frame capture, and --dump-memory");
            return -1;
        }
        if (progOpts.captureNoPresent && (captureFrameCount == 0 || !progOpts.dumpMemoryAtStartup)) {
            fmt::println("--capture-no-present requires a frame capture and --dump-memory");
            return -1;
        }
        if (progOpts.captureNoRender
            && (captureFrameCount == 0 || !progOpts.dumpMemoryAtStartup || !progOpts.captureNoPresent
                || progOpts.captureScreenshotAtEnd)) {
            fmt::println("--capture-no-render requires --capture-no-present, a frame capture, and --dump-memory; "
                         "it cannot be combined with screenshots");
            return -1;
        }
        if (progOpts.captureControlPadStart
            && (captureFrameCount == 0 || !progOpts.dumpMemoryAtStartup
                || progOpts.captureControlPadStartHoldFrames == 0
                || progOpts.captureControlPadStartFrame >= captureFrameCount)) {
            fmt::println("--capture-start-frame and --capture-start-hold require a frame capture and --dump-memory; "
                         "hold must be nonzero and start must be within the capture");
            return -1;
        }
        if (progOpts.captureControlPadStartRepeat
            && (captureFrameCount == 0 || !progOpts.dumpMemoryAtStartup
                || progOpts.captureControlPadStartRepeatHoldFrames == 0
                || progOpts.captureControlPadStartRepeatFrame >= captureFrameCount)) {
            fmt::println("--capture-start-repeat-frame and --capture-start-repeat-hold require a frame capture and "
                         "--dump-memory; hold must be nonzero and start must be within the capture");
            return -1;
        }
        if (progOpts.captureControlPadA
            && (captureFrameCount == 0 || !progOpts.dumpMemoryAtStartup || progOpts.captureControlPadAHoldFrames == 0
                || progOpts.captureControlPadAFrame >= captureFrameCount)) {
            fmt::println("--capture-a-frame and --capture-a-hold require a frame capture and --dump-memory; "
                         "hold must be nonzero and start must be within the capture");
            return -1;
        }
        if (progOpts.captureControlPadARepeat
            && (captureFrameCount == 0 || !progOpts.dumpMemoryAtStartup
                || progOpts.captureControlPadARepeatHoldFrames == 0
                || progOpts.captureControlPadARepeatFrame >= captureFrameCount)) {
            fmt::println("--capture-a-repeat-frame and --capture-a-repeat-hold require a frame capture and "
                         "--dump-memory; hold must be nonzero and start must be within the capture");
            return -1;
        }
        if (progOpts.captureControlPadDown
            && (captureFrameCount == 0 || !progOpts.dumpMemoryAtStartup
                || progOpts.captureControlPadDownHoldFrames == 0
                || progOpts.captureControlPadDownFrame >= captureFrameCount)) {
            fmt::println("--capture-down-frame and --capture-down-hold require a frame capture and --dump-memory; "
                         "hold must be nonzero and start must be within the capture");
            return -1;
        }
        if (progOpts.captureControlPadC
            && (captureFrameCount == 0 || !progOpts.dumpMemoryAtStartup || progOpts.captureControlPadCHoldFrames == 0
                || progOpts.captureControlPadCFrame >= captureFrameCount)) {
            fmt::println("--capture-c-frame and --capture-c-hold require a frame capture and --dump-memory; "
                         "hold must be nonzero and start must be within the capture");
            return -1;
        }
        if (!progOpts.captureControlPadInputs.empty()) {
            if (captureFrameCount == 0 || !progOpts.dumpMemoryAtStartup) {
                fmt::println("--capture-pad-input requires --capture-frames or --capture-boot-frames and --dump-memory");
                return -1;
            }
            for (const auto &input : progOpts.captureControlPadInputs) {
                if (input.frame >= captureFrameCount || input.holdFrames > captureFrameCount - input.frame) {
                    fmt::println("--capture-pad-input frame and hold must fit within the capture");
                    return -1;
                }
            }
        }
        if (result.count("capture-mouse-connect-frame") != 0 &&
            (progOpts.captureShuttleMouseConnectFrame < 0 ||
             static_cast<unsigned>(progOpts.captureShuttleMouseConnectFrame) >= captureFrameCount ||
             progOpts.captureShuttleMouseInputs.empty())) {
            fmt::println("--capture-mouse-connect-frame requires scheduled mouse input and a frame within the capture");
            return -1;
        }
        if (!progOpts.captureShuttleMouseInputs.empty()) {
            if (captureFrameCount == 0 || !progOpts.dumpMemoryAtStartup) {
                fmt::println("--capture-mouse-input requires --capture-frames or --capture-boot-frames and --dump-memory");
                return -1;
            }
            for (const auto &input : progOpts.captureShuttleMouseInputs) {
                if (input.frame >= captureFrameCount || input.holdFrames > captureFrameCount - input.frame ||
                    (input.connectFrame >= 0 && input.frame < static_cast<unsigned>(input.connectFrame))) {
                    fmt::println("--capture-mouse-input must fit within the capture and follow mouse connection");
                    return -1;
                }
            }
        }
        if (progOpts.captureSCUDSPDMATrace
            && (!progOpts.enableDebugTracing || captureFrameCount == 0 || !progOpts.dumpMemoryAtStartup)) {
            fmt::println("--trace-scu-dsp-dma-frame-range requires --debug, a frame capture, and --dump-memory");
            return -1;
        }
        if (progOpts.captureSCUDMATrace
            && (!progOpts.enableDebugTracing || captureFrameCount == 0 || !progOpts.dumpMemoryAtStartup)) {
            fmt::println("--trace-scu-dma requires --debug, a frame capture, and --dump-memory");
            return -1;
        }
        if ((progOpts.captureVDP2FrameRange || result.count("trace-vdp2-writes-max-rows") != 0) &&
            !progOpts.captureVDP2MemoryWrites) {
            fmt::println("--trace-vdp2-writes-frame-range and --trace-vdp2-writes-max-rows require "
                         "--trace-vdp2-writes");
            return -1;
        }
        if (progOpts.captureVDP2MemoryWrites &&
            (progOpts.captureVDP2MemoryMaxRows == 0 ||
             progOpts.captureVDP2MemoryMaxRows > kMaxVDP2MemoryTraceRows)) {
            fmt::println("--trace-vdp2-writes-max-rows must be between 1 and {}", kMaxVDP2MemoryTraceRows);
            return -1;
        }
        if (progOpts.captureVDP2MemoryWrites
            && (!progOpts.enableDebugTracing || captureFrameCount == 0 || !progOpts.dumpMemoryAtStartup)) {
            fmt::println("--trace-vdp2-writes requires --debug, a frame capture, and --dump-memory");
            return -1;
        }
        if (progOpts.captureSH2MemoryReads
            && (!progOpts.enableDebugTracing || captureFrameCount == 0 || !progOpts.dumpMemoryAtStartup
                || (progOpts.captureSH2MemoryReadAddressRange
                    && progOpts.captureSH2MemoryReadBegin >= progOpts.captureSH2MemoryReadEnd)
                || (!progOpts.captureSH2MemoryReadAddressRange && !progOpts.captureSH2MemoryReadPCFilter))) {
            fmt::println("SH-2 read tracing requires --debug, a frame capture, --dump-memory, and either a nonempty "
                         "address range or --trace-sh2-reads-pc");
            return -1;
        }
        if (result.count("trace-sh2-writes-max-rows") != 0 && !progOpts.captureSH2MemoryWrites) {
            fmt::println("--trace-sh2-writes-max-rows requires --trace-sh2-writes-begin/end");
            return -1;
        }
        if (progOpts.captureSH2MemoryWrites
            && (!progOpts.enableDebugTracing || captureFrameCount == 0 || !progOpts.dumpMemoryAtStartup
                || progOpts.captureSH2MemoryWriteBegin >= progOpts.captureSH2MemoryWriteEnd)) {
            fmt::println("--trace-sh2-writes-begin/end require --debug, a frame capture, --dump-memory, and a nonempty range");
            return -1;
        }
        if (progOpts.captureSH2MemoryWrites
            && (progOpts.captureSH2MemoryWriteMaxRows == 0
                || progOpts.captureSH2MemoryWriteMaxRows > kMaxSH2MemoryTraceRows)) {
            fmt::println("--trace-sh2-writes-max-rows must be between 1 and {}", kMaxSH2MemoryTraceRows);
            return -1;
        }
        if (progOpts.captureSCUDMAData
            && (!progOpts.enableDebugTracing || captureFrameCount == 0 || !progOpts.dumpMemoryAtStartup
                || result.count("trace-scu-dma-payload-begin") == 0
                || result.count("trace-scu-dma-payload-end") == 0
                || progOpts.captureSCUDMADataBegin >= progOpts.captureSCUDMADataEnd)) {
            fmt::println("--trace-scu-dma-payload-begin/end require --debug, a frame capture, --dump-memory, and a "
                         "nonempty range");
            return -1;
        }
        if (showHelp) {
            fmt::println("{}", options.help());
            return 0;
        }

        if (!progOpts.pndFetchTracePath.empty() &&
            (progOpts.pndFetchEndFrame <= progOpts.pndFetchFirstFrame ||
             progOpts.pndFetchEndFrame - progOpts.pndFetchFirstFrame > 64 ||
             progOpts.pndFetchEndRow <= progOpts.pndFetchFirstRow || progOpts.pndFetchEndRow > 2048)) {
            fmt::println(stderr, "Invalid PND fetch range (max 64 frames; VCNT rows must be within 0..2048)");
            return 2;
        }
        if (!progOpts.vdp2PixelFetchTracePath.empty()) {
            const uint64_t frameCount = progOpts.vdp2PixelFetchEndFrame - progOpts.vdp2PixelFetchFirstFrame;
            const uint64_t rowCount = progOpts.vdp2PixelFetchEndRow - progOpts.vdp2PixelFetchFirstRow;
            const uint64_t xCount = progOpts.vdp2PixelFetchEndX - progOpts.vdp2PixelFetchFirstX;
            if (progOpts.vdp2PixelFetchEndFrame <= progOpts.vdp2PixelFetchFirstFrame || frameCount > 64 ||
                progOpts.vdp2PixelFetchEndRow <= progOpts.vdp2PixelFetchFirstRow ||
                progOpts.vdp2PixelFetchEndRow > 2048 || progOpts.vdp2PixelFetchEndX <= progOpts.vdp2PixelFetchFirstX ||
                progOpts.vdp2PixelFetchEndX > 1024 || frameCount * rowCount * xCount > 200000) {
                fmt::println(stderr,
                             "Invalid VDP2 pixel-fetch range (max 64 frames and 200000 pixels; rows must be within "
                             "0..2048 and columns within 0..1024)");
                return 2;
            }
        }
        util::RegisterExceptionHandler(enableAllExceptions);

        auto app = std::make_unique<app::App>();
        return app->Run(progOpts);
#if !Ymir_LOCAL_BUILD
    } catch (const cxxopts::exceptions::exception &e) {
        std::string msg = fmt::format("Failed to parse arguments: {}", e.what());
        fmt::println("{}", msg);
        util::ShowFatalErrorDialog(msg.c_str());
        return -1;
    } catch (const std::system_error &e) {
        std::string msg = fmt::format("System error: {}", e.what());
        fmt::println("{}", msg);
        util::ShowFatalErrorDialog(msg.c_str());
        return e.code().value();
    } catch (const std::exception &e) {
        std::string msg = fmt::format("Unhandled exception: {}", e.what());
        fmt::println("{}", msg);
        util::ShowFatalErrorDialog(msg.c_str());
        return -1;
    #if defined(__APPLE__)
    } catch (id e) {
        SEL sel_reason = sel_registerName("reason");
        id reason = ((id (*)(id, SEL))objc_msgSend)(e, sel_reason); // NSString

        SEL sel_UTF8String = sel_registerName("UTF8String");
        const char *failureReason = ((const char *(*)(id, SEL))objc_msgSend)(reason, sel_UTF8String);
        util::ShowFatalErrorDialog(failureReason);
        return -1;
    #endif
    } catch (...) {
        std::string msg = "Unspecified exception";
        fmt::println("{}", msg);
        util::ShowFatalErrorDialog(msg.c_str());
        return -1;
    }
#endif

    return 0;
}
