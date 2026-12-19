#if defined(_WIN32) && defined(_DEBUG)
#define _CRTDBG_MAP_ALLOC
#include <crtdbg.h>
#endif

#include <iostream>
#include <string_view>
#include "mpcalc/mpcalc.hpp"
#include <type_traits> // pridej nahoru do main.cpp pro std::is_same_v

void run_tests_step3() {
    using namespace mpcalc;

    // 1. Overeni vyslednych typu pri ruznych presnostech (compile-time)
    MPInt<12> p12("1000000000000");
    MPInt<16> p16("2000000000000");
    MPInt<> punlim("3000000000000");

    auto sum_12_16 = p12 + p16;
    auto prod_16_unlim = p16 * punlim;
    static_assert(std::is_same_v<decltype(sum_12_16), MPInt<16>>);
    static_assert(std::is_same_v<decltype(prod_16_unlim), MPInt<Unlimited>>);

    std::cout << "12B + 16B = " << sum_12_16 << "\n";
    std::cout << "16B * Unlim = " << prod_16_unlim << "\n";

    // 2. Zaporna cisla a odecitani pres nulu
    MPInt<> a("50000000000000000000");
    MPInt<> b("70000000000000000000");
    std::cout << "a - b = " << (a - b) << "\n";
    std::cout << "(-a) * (-b) = " << ((-a) * (-b)) << "\n";

    // 3. Test preteceni u += a zachovani puvodni hodnoty (Strong Exception Guarantee)
    MPInt<4> small("3000000000"); // 3 miliardy (vejde se do 4 B, max je cca 4.29 miliardy)
    try {
        small += MPInt<4>("2000000000"); // 5 miliard -> pretece 4 bajty!
        std::cout << "CHYBA: Vyjimka nebyla vyhozena!\n";
    }
    catch (const MPIntOverflowException& e) {
        std::cout << "OK - Vyjimka pri +=, preteceny vysledek: " << e.overflowed_value() << "\n";
        std::cout << "OK - Puvodni hodnota small zustala nezmenena: " << small << "\n";
    }
}

// Compile-time overeni konceptu ValidPrecision
static_assert(mpcalc::ValidPrecision<mpcalc::Unlimited>);
static_assert(mpcalc::ValidPrecision<4>);
static_assert(mpcalc::ValidPrecision<32>);
static_assert(!mpcalc::ValidPrecision<3>);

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
        run_tests_step3();
    }
    else {
        print_help(argv[0]);
        return 1;
    }

    return 0;
}