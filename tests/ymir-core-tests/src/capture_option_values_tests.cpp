#include "../../../apps/ymir-sdl3/src/app/capture_option_values.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Capture options retain repeated and comma-separated values") {
    struct Argument {
        std::string name, text;
        const std::string &key() const { return name; }
        const std::string &value() const { return text; }
    };
    const std::vector<Argument> args = {
        {"capture-pad-input", "30:right:20"},
        {"capture-pad-input", "60:a:20,90:start:2"},
        {"capture-mouse-input", "4:1:0:left:2"},
    };
    const std::vector<std::string> expected = {"30:right:20", "60:a:20", "90:start:2"};
    const std::vector<std::string> mouse = {"4:1:0:left:2"};
    CHECK(app::CaptureOptionValues(args, "capture-pad-input") == expected);
    CHECK(app::CaptureOptionValues(args, "capture-mouse-input") == mouse);
}
