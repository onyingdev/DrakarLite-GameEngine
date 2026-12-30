//main file is the launcher for engine.cpp, manages engine state, running on or off
// NOTE: Some of the files,specially config files are extracted from the main engine.

#include <iostream>

#include "Core/engine.h"

using namespace std;

int main() {
    try {
        cout << "Launching engine... ";
        Engine engine;
        engine.init();
        engine.run();
    } catch (const std::exception& e) {
        std::cerr << "Fatal: " << e.what() << "\n";
        return -1;
    }
    return 0;
}