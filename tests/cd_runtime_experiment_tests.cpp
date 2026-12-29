#include "rayman2fix/cd_runtime_experiment.hpp"

#include <iostream>
#include <stdexcept>

int main(int argc, char** argv) {
    using namespace r2fix::cd_experiment;
    if (requested_value(nullptr) || requested_value("") ||
        requested_value("0") || requested_value("true") ||
        !requested_value("1"))
        return 1;
    if (preflight("rayman2fix-nonexistent-experimental-cd-file"))
        return 2;
    // Optional real-owner files: never shipped as test fixtures.
    // On the command line: CD sample, original CD EXE, GOG EXE.
    if (argc == 4) {
        if (!preflight(argv[1]) || preflight(argv[2]) || preflight(argv[3]))
            return 3;
        if (!static_layout(r2fix::gog::read_pe_diagnostic(argv[2])) ||
            static_layout(r2fix::gog::read_pe_diagnostic(argv[3])))
            return 4;
    } else if (argc != 1) {
        return 5;
    }
    std::cout << "Experimental CD approval policy tests passed\n";
    return 0;
}
