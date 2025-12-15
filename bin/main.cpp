#include <iostream>
#include <string>

#include "../lib/lib.cpp"

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "not enough arguments\n";
        return 1;
    }
    std::string config = argv[1];
    std::string dest = argv[2];

    Generator generator(config, dest);
    generator.Generate();
    return 0;
}
