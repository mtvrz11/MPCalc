#if defined(_WIN32) && defined(_DEBUG)
#define _CRTDBG_MAP_ALLOC
#include <crtdbg.h>
#endif

#include <iostream>
#include <string_view>
#include "mpcalc/mpcalc.hpp"

// Compile-time overeni konceptu ValidPrecision
static_assert(mpcalc::ValidPrecision<mpcalc::Unlimited>);
static_assert(mpcalc::ValidPrecision<4>);
static_assert(mpcalc::ValidPrecision<32>);
static_assert(!mpcalc::ValidPrecision<3>);

void run_tests_step1() {
    using namespace mpcalc;

    // 1. Nula
    MPInt<> zero;
    std::cout << "Nula: is_zero=" << zero.is_zero()
        << ", byte_size=" << zero.byte_size() << "\n";

    // 2. Velke cislo (10 miliard = 2 * 2^32 + 1410065408 -> zabira 5 bajtu = 2 bloky)
    MPInt<> big(10'000'000'000LL);
    std::cout << "10 miliard: byte_size=" << big.byte_size()
        << ", pocet bloku=" << big.raw_digits().size()
        << " [0]=" << big.raw_digits()[0]
        << ", [1]=" << big.raw_digits()[1] << "\n";

    // 3. Test preteceni: 10 miliard (5 B) se nesmi vejit do MPInt<4>
    try {
        MPInt<4> too_small(10'000'000'000LL);
        std::cout << "CHYBA: Vyjimka nebyla vyhozena!\n";
    }
    catch (const MPIntOverflowException& e) {
        std::cout << "OK - Zachycena vyjimka: " << e.what() << "\n";
        std::cout << "Pretecena hodnota ma velikost: "
            << e.overflowed_value().byte_size() << " B\n";
    }
}

void print_help(std::string_view program_name) {
    std::cout << "Pouziti: " << program_name << " <mode>\n"
        << "  1 - konzolove rozhrani s neomezenou presnosti\n"
        << "  2 - konzolove rozhrani s omezenou presnosti (32 bajtu)\n"
        << "  3 - demonstracni rezim (showcase)\n";
}

int main(int argc, char* argv[]) {
#if defined(_WIN32) && defined(_DEBUG)
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
#endif

    if (argc != 2) {
        print_help(argc > 0 ? argv[0] : "mpcalc");
        return 1;
    }

    const std::string_view mode{ argv[1] };
    if (mode == "1") {
        std::cout << "Rezim 1\n";
    }
    else if (mode == "2") {
        std::cout << "Rezim 2\n";
    }
    else if (mode == "3") {
        run_tests_step1();
    }
    else {
        print_help(argv[0]);
        return 1;
    }

    return 0;
}