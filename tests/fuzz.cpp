#include <thickmarks/markdown.hpp>

// Exercise both the single-expression path and stateful document evaluation.
// Domain errors during presentation can occur at numeric growth limits.
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (size > 4096)
        return 0;
    const std::string_view source(reinterpret_cast<const char*>(data), size);
    if (auto result = thickmarks::evaluate(source)) {
        try {
            (void)thickmarks::format(*result);
            if (result->dim == thickmarks::Dimension{1})
                (void)thickmarks::tape(*result);
        } catch (const std::domain_error&) {
        }
    }
    if (source.find_first_of("=\n#") != source.npos) {
        thickmarks::Scratchpad pad;
        pad.update(source.substr(0, size / 2));
        pad.update(source);
        try {
            (void)thickmarks::markdown(pad.lines());
        } catch (const std::domain_error&) {
        }
    }
    return 0;
}
