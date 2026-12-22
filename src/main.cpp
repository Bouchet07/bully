#include "uci.hpp"

#include <iostream>
#include <string_view>
#include <vector>

int main(int argc, char* argv[]) {
    if (argc > 1) {
        std::vector<std::string_view> args;
        args.reserve(static_cast<std::size_t>(argc - 1));
        for (int i = 1; i < argc; ++i) {
            args.emplace_back(argv[i]);
        }
        return bully::run_cli_args(args, std::cout);
    }

    bully::uci_loop(std::cin, std::cout);
    return 0;
}
