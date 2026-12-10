#include <iostream>
#include <string_view>

void print_help(std::string_view program_name) {
    std::cout << "Pouziti: " << program_name << " <mode>\n"
        << "  1 - konzolove rozhrani s neomezenou presnosti\n"
        << "  2 - konzolove rozhrani s omezenou presnosti (32 bajtu)\n"
        << "  3 - demonstracni rezim (showcase)\n";
}

int main(int argc, char* argv[]) {

    if (argc != 2) {
        print_help(argc > 0 ? argv[0] : "mpcalc");
        return 1;
    }

    const std::string_view mode{ argv[1] };
    if (mode == "1") {
        std::cout << "Spoustim rezim 1 (neomezena presnost)...\n";
    }
    else if (mode == "2") {
        std::cout << "Spoustim rezim 2 (omezena presnost 32 B)...\n";
    }
    else if (mode == "3") {
        std::cout << "Spoustim rezim 3 (showcase)...\n";
    }
    else {
        print_help(argv[0]);
        return 1;
    }

    return 0;
}