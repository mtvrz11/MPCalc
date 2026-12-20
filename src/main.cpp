#if defined(_WIN32) && defined(_DEBUG)
#define _CRTDBG_MAP_ALLOC
#include <crtdbg.h>
#endif

#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>

#include "mpcalc/mpcalc.hpp"

// Compile-time overeni konceptu ValidPrecision
static_assert(mpcalc::ValidPrecision<mpcalc::Unlimited>);
static_assert(mpcalc::ValidPrecision<4>);
static_assert(mpcalc::ValidPrecision<32>);
static_assert(!mpcalc::ValidPrecision<3>);
static_assert(!mpcalc::ValidPrecision<1>);

int run_tests_mpint() {
    using namespace mpcalc;

    int passed = 0;
    int failed = 0;
    auto check = [&](bool condition, std::string_view label) {
        if (condition) {
            std::cout << "[OK]    " << label << '\n';
            ++passed;
        }
        else {
            std::cout << "[CHYBA] " << label << '\n';
            ++failed;
        }
        };

    // 1. Zakladni konstrukce, int64_t hranice a parsovani retezcu
    const MPInt<> zero;
    check(zero.is_zero() && !zero.is_negative() && zero.byte_size() == 0, "Nula");
    check(MPInt<>("-0000").is_zero() && !MPInt<>("-0000").is_negative(), "Normalizace -0000 na 0");
    check(MPInt<>("+00042") == MPInt<>(42), "Parsovani +00042");

    const MPInt<> min64(std::numeric_limits<int64_t>::min());
    const MPInt<> max64(std::numeric_limits<int64_t>::max());
    check(min64 == MPInt<>("-9223372036854775808"), "Prevod INT64_MIN");
    check(max64 == MPInt<>("9223372036854775807"), "Prevod INT64_MAX");

    const MPInt<> huge("1234567890123456789012345678901234567890");
    check(huge.to_string() == "1234567890123456789012345678901234567890", "Round-trip velkeho cisla");

    for (const std::string_view bad : { std::string_view{ "" }, std::string_view{ "-" }, std::string_view{ "12a3" } }) {
        bool threw = false;
        try {
            static_cast<void>(MPInt<>(bad));
        }
        catch (const std::invalid_argument&) {
            threw = true;
        }
        check(threw, std::string_view("Neplatny retezec vyhodi std::invalid_argument"));
    }

    // 2. Porovnavani napric presnostmi
    const MPInt<8> cmp_a("1000000000");
    const MPInt<16> cmp_b("2000000000");
    check(cmp_a < cmp_b && cmp_b > cmp_a && cmp_a != cmp_b, "Porovnani MPInt<8> a MPInt<16>");
    check(MPInt<>(-500) < MPInt<>(-100), "Porovnani zapornych cisel (-500 < -100)");
    check(cmp_a == MPInt<>(1'000'000'000LL), "Rovnost MPInt<8> == MPInt<Unlimited>");
    check(MPInt<4>(0) == zero, "Rovnost nul ruznych presnosti");

    // 3. Const binarni operatory +, -, *, / a vysledne typy
    const MPInt<12> p12("1000000000000");
    const MPInt<16> p16("2000000000000");
    const MPInt<> punlim("3000000000000");

    static_assert(std::is_same_v<decltype(p12 + p16), MPInt<16>>);
    static_assert(std::is_same_v<decltype(p12 - p16), MPInt<16>>);
    static_assert(std::is_same_v<decltype(p16 * punlim), MPInt<Unlimited>>);
    static_assert(std::is_same_v<decltype(p16 / p12), MPInt<16>>);
    static_assert(std::is_same_v<decltype(p12.factorial()), MPInt<12>>);

    check((p12 + p16) == MPInt<>("3000000000000"), "const MPInt<12> + const MPInt<16>");
    check((p12 - p16) == MPInt<>("-1000000000000"), "const MPInt<12> - const MPInt<16> (otoceni znamenka)");
    check((p16 * punlim) == MPInt<>("6000000000000000000000000"), "const MPInt<16> * const MPInt<Unlimited>");
    check((p16 / p12) == MPInt<>(2), "const MPInt<16> / const MPInt<12>");
    check((p12 - p12).is_zero() && !(p12 - p12).is_negative(), "p12 - p12 == 0 bez zaporne nuly");

    // 4. Test sub_abs() / sub_abs_in_place() s vypujckou pres dva nulove 32bitove bloky (2^64 - 1)
    const MPInt<> pow2_64("18446744073709551616");
    check((pow2_64 - MPInt<>(1)) == MPInt<>("18446744073709551615"), "Vypujcka pres nulove bloky: 2^64 - 1");
    check((MPInt<>(1) - pow2_64) == MPInt<>("-18446744073709551615"), "1 - 2^64");

    // 5. Deleni (zaokrouhleni k nule, velka cisla, deleni nulou)
    check((MPInt<>(100) / MPInt<>(3)) == MPInt<>(33), "100 / 3 == 33");
    check((MPInt<>(-100) / MPInt<>(3)) == MPInt<>(-33), "-100 / 3 == -33");
    check((MPInt<>(100) / MPInt<>(-3)) == MPInt<>(-33), "100 / -3 == -33");
    check((MPInt<>(-100) / MPInt<>(-3)) == MPInt<>(33), "-100 / -3 == 33");

    const MPInt<> small_quot = MPInt<>(-2) / MPInt<>(5);
    check(small_quot.is_zero() && !small_quot.is_negative(), "-2 / 5 == 0 bez zaporne nuly");

    const MPInt<> c("123456789012345678901234567890");
    const MPInt<> d("98765432109876543210");
    check((((c * d) / d) == c), "((c * d) / d) == c");
    check((MPInt<>("1000000000000000000000000000000") / MPInt<>("333333333333333333333333333333")) == MPInt<>(3), "10^30 / 333...333 == 3");

    try {
        static_cast<void>(c / zero);
        check(false, "Deleni nulou vyhodi std::domain_error");
    }
    catch (const std::domain_error&) {
        check(true, "Deleni nulou vyhodi std::domain_error");
    }

    // 6. Slozene operatory (self-operace + strong exception guarantee)
    MPInt<> self_val(25);
    self_val += self_val;
    check(self_val == MPInt<>(50), "self +=");
    self_val *= self_val;
    check(self_val == MPInt<>(2500), "self *=");
    self_val /= self_val;
    check(self_val == MPInt<>(1), "self /=");
    self_val -= self_val;
    check(self_val.is_zero() && !self_val.is_negative(), "self -=");

    MPInt<4> small("3000000000");
    try {
        small += MPInt<4>("2000000000");
        check(false, "Preteceni pri += vyhodi vyjimku");
    }
    catch (const MPIntOverflowException& e) {
        check(e.overflowed_value() == MPInt<>("5000000000"), "+= nese spravnou pretecenou hodnotu");
        check(small == MPInt<>("3000000000"), "+= nemodifikuje puvodni operand pri vyjimce");
        check(std::string_view(e.what()).find("4 bytu.") != std::string_view::npos, "verify_precision() ma mezeru pred 'bytu.'");
    }

    // 7. Move konverze z jine presnosti (bez cteni presunuteho objektu kvuli C26800 v /analyze)
    MPInt<> mv_src("-12345678901234567890");
    const MPInt<16> mv_dst(std::move(mv_src));
    check(mv_dst == MPInt<>("-12345678901234567890"), "Move konverze Unlimited -> MPInt<16>");

    try {
        MPInt<> mv_too_big("-12345678901234567890");
        static_cast<void>(MPInt<4>(std::move(mv_too_big)));
        check(false, "Preteceni pri move konverzi vyhodi vyjimku");
    }
    catch (const MPIntOverflowException& e) {
        check(e.overflowed_value() == MPInt<>("-12345678901234567890"), "Move konverze pri preteceni vraci presnou hodnotu");
    }

    // 8. Faktorial (zakladni hodnoty, presny vysledek vs. pojistka nad MaxFactArgument)
    check(MPInt<>(0).factorial() == MPInt<>(1), "0! == 1");
    check(MPInt<>(1).factorial() == MPInt<>(1), "1! == 1");

    const MPInt<> fact58 = MPInt<>(58).factorial();
    const MPInt<> fact100 = MPInt<>(100).factorial();
    constexpr std::string_view ExpectedFact100 =
        "93326215443944152681699238856266700490715968264381621468592963895217599993229915608941463976156518286253697920827223758251185210916864000000000000000000000000";
    check(fact100.to_string() == ExpectedFact100 && fact100.byte_size() == 66, "100! sedi presne (66 B)");

    try {
        static_cast<void>(MPInt<>(-5).factorial());
        check(false, "Zaporny faktorial vyhodi std::domain_error");
    }
    catch (const std::domain_error&) {
        check(true, "Zaporny faktorial vyhodi std::domain_error");
    }

    check(MPInt<32>(57).factorial().byte_size() == 32, "57! se vejde do MPInt<32> (32 B)");

    try {
        static_cast<void>(MPInt<32>(58).factorial());
        check(false, "58! pretece MPInt<32>");
    }
    catch (const MPIntOverflowException& e) {
        check(e.overflowed_value() == fact58 && e.overflowed_value().byte_size() == 33, "58! na MPInt<32> vraci presne 58! (33 B)");
    }

    try {
        static_cast<void>(MPInt<32>(100).factorial());
        check(false, "100! pretece MPInt<32>");
    }
    catch (const MPIntOverflowException& e) {
        check(e.overflowed_value() == fact100 && e.overflowed_value().byte_size() == 66, "100! na MPInt<32> vraci presne 100! (66 B)");
        check(std::string_view(e.what()).find("faktorialu") != std::string_view::npos, "100! vraci zpravu o preteceni faktorialu");
    }

    try {
        static_cast<void>(MPInt<32>(100001).factorial());
        check(false, "100001! pretece MPInt<32>");
    }
    catch (const MPIntOverflowException& e) {
        check(e.overflowed_value() == fact58, "100001! (nad MaxFactArgument) zastavi na 58!");
    }

    try {
        static_cast<void>(MPInt<32>("10000000000").factorial());
        check(false, "MPInt<32>(10^10)! pretece");
    }
    catch (const MPIntOverflowException& e) {
        check(e.overflowed_value() == fact58, "MPInt<32>(10^10)! zastavi na 58!");
    }

    try {
        static_cast<void>(MPInt<Unlimited>("10000000000").factorial());
        check(false, "Unlimited(10^10)! vyhodi std::overflow_error");
    }
    catch (const MPIntOverflowException&) {
        check(false, "Unlimited(10^10)! nemel vyhodit MPIntOverflowException");
    }
    catch (const std::overflow_error&) {
        check(true, "Unlimited(10^10)! vyhodi std::overflow_error");
    }

    std::cout << "\nVysledek testu: " << passed << " OK, " << failed << " CHYB\n";
    return failed == 0 ? 0 : 1;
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
        std::cout << "Rezim 1 (bude doplneno v kroku 5)\n";
    }
    else if (mode == "2") {
        std::cout << "Rezim 2 (bude doplneno v kroku 5)\n";
    }
    else if (mode == "3") {
        return run_tests_mpint();
    }
    else {
        print_help(argv[0]);
        return 1;
    }

    return 0;
}