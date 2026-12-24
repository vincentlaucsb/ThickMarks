#include "workbench.hpp"
#include <iostream>
int main(int argc, char** argv) {
    try {
        const std::filesystem::path output = argc == 2 ? argv[1] : "Workbench.thickmarks";
        if (std::filesystem::exists(output))
            throw std::runtime_error("Choose a new filename");
        thickmarks::saveProject(thickmarks::workbench(), output);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
