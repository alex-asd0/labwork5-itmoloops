#include <iostream>
#include <string>

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "not enough arguments\n";
        return 1;
    }
    std::string config = argv[1];
    std::string file = argv[2];
    return 0;
}
