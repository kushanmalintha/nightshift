#include "core/log.h"

#include <cstdlib>
#include <exception>
#include <iostream>

int main() {
    try {
        ns::core::Logger log(&std::cout);
        if (!log.openFile("logs/nightshift.log")) {
            log.warn("Could not open logs/nightshift.log, logging to the console only");
        }
        log.info("NIGHTSHIFT starting");
        log.info("Nothing to run yet. The window arrives in milestone M1.");
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << std::endl;
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
