#pragma once

#include <vector>
#include <bit>
#include <stdexcept>
#include <string>
#include <compare>
#include <algorithm>
#include <ostream>
#include <string_view>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>

namespace mpcalc {
	inline constexpr size_t Unlimited = 0; // definice neomezene presnosti
	inline constexpr unsigned int DigitBits = 32U; // 32 bitu zabira jedna cislice v soustave 2^32
	inline constexpr uint64_t DigitMask = 0xFFFFFFFFULL; // maska pro ziskani dolnich 32 bitu z 64bitoveho cisla

	template<size_t N>
	concept ValidPrecision = (N == Unlimited || N >= 4); // presnost minimalne 4 nebo neomezena

	// urci vyslednou presnost pro operace nad dvema cisly s ruznou presnosti
	template <size_t L, size_t R>
		requires ValidPrecision<L> && ValidPrecision<R>
	inline constexpr size_t ResultPrecision = (L == Unlimited || R == Unlimited) ? Unlimited : std::max(L, R);

	class MPIntOverflowException; // dopredna deklarace

	namespace detail {
		// pomocna metody pro odstraneni uvozujicich nul
		inline void trim_zeros(std::vector<uint32_t>& vec) noexcept {
			while (!vec.empty() && vec.back() == 0) {
				vec.pop_back();
			}
		}

		// porovna absolutni hodnoty (velikosti vektoru)
		inline std::strong_ordering compare_abs(const std::vector<uint32_t>& a, const std::vector<uint32_t>& b) noexcept {
			if (a.size() != b.size()) {
				return a.size() <=> b.size(); // pokud je nektery z vektoru delsi (cislo ma vice cislic), je to cislo vetsi
			}
			for (size_t i = a.size(); i > 0; i--) {
				size_t idx = i - 1;
				if (a[idx] != b[idx]) { // nejvyznamnejsi cislice, ve ktere se cisla lisi
					return a[idx] <=> b[idx];
				}
			}
			return std::strong_ordering::equal;
		}

		// provede soucet absolutnich hodnot dvou cisel
		inline std::vector<uint32_t> add_abs(const std::vector<uint32_t>& a, const std::vector<uint32_t>& b) {
			const size_t max_len = std::max(a.size(), b.size());
			std::vector<uint32_t> res(max_len, 0U);
			uint64_t carry = 0;

			for (size_t i = 0; i < max_len; i++) {
				uint64_t sum = carry;
				if (i < a.size()) {
					sum += static_cast<uint64_t>(a[i]);
				}
				if (i < b.size()) {
					sum += static_cast<uint64_t>(b[i]);
				}
				res[i] = static_cast<uint32_t>(sum & DigitMask);
				carry = sum >> DigitBits;
			}

			if (carry > 0ULL)
				res.push_back(static_cast<uint32_t>(carry));

			return res;
		}

		// odecte b od a bez alokaci dalsich zdroju 
		inline void sub_abs_in_place(std::vector<uint32_t>& a, const std::vector<uint32_t>& b) noexcept {
			uint64_t borrow = 0;

			for (size_t i = 0; i < a.size(); i++) {
				const uint64_t ai = static_cast<uint64_t>(a[i]);
				const uint64_t bi = (i < b.size() ? static_cast<uint64_t>(b[i]) : 0ULL) + borrow;

				if (ai >= bi) {
					a[i] = static_cast<uint32_t>(ai - bi);
					borrow = 0;
				}
				else {
					// pujcuju si 2^32 (jednotku) z vyssiho bloku (z vyssi cislice
					a[i] = static_cast<uint32_t>((1ULL << DigitBits) + ai - bi);
					borrow = 1;
				}
				if (i >= b.size() && borrow == 0) { // zastavovaci podminka
					break;
				}
			}
		}

		// provede rozdil absolutnich hodnot dvou cisel, vyzaduje |a| >= |b|
		inline std::vector<uint32_t> sub_abs(const std::vector<uint32_t>& a, const std::vector<uint32_t>& b) {
			std::vector<uint32_t> res = a;
			sub_abs_in_place(res, b);
			return res;
		}

		// provede soucin absolutnich hodnot dvou cisel (skolni algoritmus v soustave 2^32)
		inline std::vector<uint32_t> mul_abs(const std::vector<uint32_t>& a, const std::vector<uint32_t>& b) {
			if (a.empty() || b.empty()) {
				return {}; // pokud je jeden z cinitelu 0, je soucinem 0
			}

			std::vector<uint32_t> res(a.size() + b.size(), 0U);
			for (size_t i = 0; i < a.size(); i++) {
				uint64_t carry = 0;
				const uint64_t ai = static_cast<uint64_t>(a[i]);
				for (size_t j = 0; j < b.size(); j++) {
					const uint64_t prod = ai * static_cast<uint64_t>(b[j]) + static_cast<uint64_t>(res[i + j]) + carry;
					res[i + j] = static_cast<uint32_t>(prod & DigitMask);
					carry = prod >> DigitBits;
				}
				res[i + b.size()] = static_cast<uint32_t>(carry);
			}
			return res;
		}

		// celociselne binarni deleni absolutnich hodnot, vyzaduje b != 0
		inline std::vector<uint32_t> div_abs(const std::vector<uint32_t>& dividend, const std::vector<uint32_t>& divisor) {
			if (detail::compare_abs(dividend, divisor) == std::strong_ordering::less) {
				return {}; // pokud je delitel vetsi nez delenec, vysledek celociselneho deleni je 0
			}

			std::vector<uint32_t> quotient(dividend.size(), 0U);
			std::vector<uint32_t> rem;

			// prochazi delenec od nejvyssiho po nejnizsi bit
			for (size_t i = dividend.size(); i > 0; i--) {
				const size_t limb_idx = i - 1;
				const int start_bit = (limb_idx == dividend.size() - 1) ? (std::bit_width(dividend[limb_idx]) - 1) : static_cast<int>(DigitBits - 1);

				for (int bit = start_bit; bit >= 0; bit--) {
					const uint32_t current_bit = (dividend[limb_idx] >> static_cast<unsigned int>(bit)) & 1U;
					uint32_t carry = current_bit;

					// posun zbytku o 1 doleva
					for (uint32_t& rem_digit : rem) {
						const uint32_t next_carry = rem_digit >> (DigitBits - 1);
						rem_digit = (rem_digit << 1) | carry;
						carry = next_carry;
					}
					if (carry != 0U) {
						rem.push_back(carry);
					}
					if (detail::compare_abs(rem, divisor) != std::strong_ordering::less) { // delitel se vejde do zbytku -> odectu ho a zapisu 1 do podilu
						sub_abs_in_place(rem, divisor);
						trim_zeros(rem);
						quotient[limb_idx] |= (1U << static_cast<unsigned int>(bit));
					}
				}
			}
			detail::trim_zeros(quotient);
			return quotient;
		}
	}

	template<size_t MaxBytes = Unlimited>
		requires ValidPrecision<MaxBytes>
	class MPInt {
	private:
		std::vector<uint32_t> digits_; // 32bitove bloky v little-endian (cislice v soustave o zakladu 2^32)
		bool is_negative_ = false; // znamenko

		// udrzuje zakladni podminky - zadne nuly na konci a neexistuje -0
		void normalize() noexcept {
			detail::trim_zeros(digits_);
			if (digits_.empty()) {
				is_negative_ = false;
			}
		}

		// overi, zda se cislo vejde do MaxBytes - pokud ne, vynuluje objekt a vyhodi vyjimku
		void verify_precision();

		void mul_add_u32(uint32_t multiplier, uint32_t addend) {
			uint64_t carry = addend;
			for (uint32_t& digit : digits_) {
				const uint64_t prod = static_cast<uint64_t>(digit) * multiplier + carry;
				digit = static_cast<uint32_t>(prod & DigitMask); // spodnich 32 bitu ulozim
				carry = prod >> DigitBits; // hornich 32 bitu je prenos
			}
			// cislo se rozrostlo o dalsi 32 bitovy blok
			if (carry > 0ULL) {
				digits_.push_back(static_cast<uint32_t>(carry));
			}
			normalize();
		}

		// umozneni propojeni vsech variant MPInt
		template <size_t OtherBytes>
			requires ValidPrecision<OtherBytes>
		friend class MPInt;

		// secte dve cisla s libovolnymi znamenky do vysledku s neomezenou presnosti
		static MPInt<Unlimited> add_signed_raw(
			const std::vector<uint32_t>& lhs_digits, bool lhs_neg,
			const std::vector<uint32_t>& rhs_digits, bool rhs_neg) {

			MPInt<Unlimited> raw;
			// pokud maji oba scitanci stejne znamenko, znemanko vysledku zustava a staci secist abs. hodnoty
			if (lhs_neg == rhs_neg) {
				raw.digits_ = detail::add_abs(lhs_digits, rhs_digits);
				raw.is_negative_ = lhs_neg;
			}
			else { // ruzna znamenka
				const std::strong_ordering cmp = detail::compare_abs(lhs_digits, rhs_digits);
				if (cmp == std::strong_ordering::equal) {
					return raw; // vysledkem je nula (stejna hodnota, rozdilna znamenka)
				}
				// leva strana vetsi (v absolutni hodnote) - vysledek ma jeji znamenko a zmensi se o pravou stranu
				if (cmp == std::strong_ordering::greater) {
					raw.digits_ = detail::sub_abs(lhs_digits, rhs_digits);
					raw.is_negative_ = lhs_neg;
				}
				else {
					raw.digits_ = detail::sub_abs(rhs_digits, lhs_digits);
					raw.is_negative_ = rhs_neg;
				}
			}
			raw.normalize();
			return raw;
		}
	
	public:
		// defaultni konstruktor - tvori nulu
		MPInt() noexcept = default;

		// konsturktor ze standardniho cisla (64bitoveho)
		explicit MPInt(int64_t value);

		// kosntruktor z retezce v desitkove ssoustave
		explicit MPInt(std::string_view str);

		// copy konverzni konstruktor z jine presnosti
		template<size_t OtherBytes>
			requires ValidPrecision<OtherBytes> && (OtherBytes != MaxBytes)
		MPInt(const MPInt<OtherBytes>& other)
			: digits_(other.digits_), is_negative_(other.is_negative_) {
			verify_precision();
		}

		//move konverzni konstruktor z jine presnosti
		template<size_t OtherBytes>
			requires ValidPrecision<OtherBytes> && (OtherBytes != MaxBytes)
		MPInt(MPInt<OtherBytes>&& other)
			: digits_(std::move(other.digits_)), is_negative_(other.is_negative_) {
			other.is_negative_ = false;
			verify_precision();
		}

		// copy move semantika
		MPInt(const MPInt&) = default;
		MPInt& operator=(const MPInt&) = default;
		MPInt(MPInt&&) noexcept = default;
		MPInt& operator=(MPInt&&) noexcept = default;
		~MPInt() = default;
		 
		bool is_zero() const noexcept {
			return digits_.empty();
		}

		bool is_negative() const noexcept {
			return is_negative_;
		}

		// unarni plus - nic nemeni
		MPInt operator+() const {
			return *this;
		}

		// unarni minus - meni znamenko, pokud se nejedna o nulu
		MPInt operator-() const {
			MPInt res(*this);
			if (!res.is_zero()) {
				res.is_negative_ = !res.is_negative_;
			}
			return res;
		}

		template<size_t R>
			requires ValidPrecision<R>
		MPInt& operator+=(const MPInt<R>& rhs) {
			MPInt<Unlimited> raw = add_signed_raw(digits_, is_negative_, rhs.digits_, rhs.is_negative_);
			MPInt<MaxBytes> checked(std::move(raw));
			*this = std::move(checked);
			return *this;
		}

		template<size_t R>
			requires ValidPrecision<R>
		MPInt& operator-=(const MPInt<R>& rhs) {
			const bool rhs_flipped_neg = !rhs.is_zero() && !rhs.is_negative_;
			MPInt<Unlimited> raw = add_signed_raw(digits_, is_negative_, rhs.digits_, rhs_flipped_neg);
			MPInt<MaxBytes> checked(std::move(raw));
			*this = std::move(checked);
			return *this;
		}

		template<size_t R>
			requires ValidPrecision<R>
		MPInt& operator*=(const MPInt<R>& rhs) {
			MPInt<Unlimited> raw;
			if (!is_zero() && !rhs.is_zero()) {
				raw.digits_ = detail::mul_abs(digits_, rhs.digits_);
				raw.is_negative_ = (is_negative_ != rhs.is_negative_);
				raw.normalize();
			}
			MPInt<MaxBytes> checked(std::move(raw));
			*this = std::move(checked);
			return *this;
		}

		template<size_t R>
			requires ValidPrecision<R>
		MPInt& operator/=(const MPInt<R>& rhs) {
			if (rhs.is_zero()) {
				throw std::domain_error("Nelze delit nulou.");
			}
			
			MPInt<Unlimited> raw;
			if (!is_zero()) {
				raw.digits_ = detail::div_abs(digits_, rhs.digits_);
				raw.is_negative_ = (is_negative_ != rhs.is_negative_);
				raw.normalize();
			}
			MPInt<MaxBytes> checked(std::move(raw));
			*this = std::move(checked);
			return *this;
		}

		// vypocet faktorialu 
		MPInt<MaxBytes> factorial() const {
			if (is_negative_) {
				throw std::domain_error("Nelze udelat faktorial zaporneho cisla");
			}

			MPInt<Unlimited> raw(1LL);
			if (is_zero()) {
				return MPInt<MaxBytes>(std::move(raw)); // 0! = 1
			}

			// pokud ma cislo vice nez jednu cislici v soustave 2^32, tak jeho faktorial nespocitam (zabral by treba 16 GB v pameti) -> urcite to nekde pretece...
			if (digits_.size() > 1) {
				if constexpr (MaxBytes != Unlimited) { // podminka vyhodnocena pri prekladu
					for (uint32_t i = 2U; i < std::numeric_limits<uint32_t>::max(); i++) {
						raw.mul_add_u32(i, 0U);
						if (raw.byte_size() > MaxBytes) {
							throw MPIntOverflowException("Vysledek faktorialu pretekl maximalni velikost " + std::to_string(MaxBytes) + " bajtu", std::move(raw));
						}
					}
				}
				throw std::overflow_error("Argument faktorialu je prilis velky.");
			}

			// pro normalni cislo od 0 do 2^32
			const uint32_t n = digits_[0];
			constexpr uint32_t MaxFactArgument = 100000U; // nad 100000 uz nebudu dopocitavat cely vysledek pri preteceni - pojistka proti extremnim vstupum
			bool overflowed = false;

			for (uint64_t i = 2; i <= static_cast<uint64_t>(n); i++) {
				raw.mul_add_u32(static_cast<uint32_t>(i), 0U);
				if constexpr (MaxBytes != Unlimited) {
					if (!overflowed && raw.byte_size() > MaxBytes) {
						overflowed = true;
						// pri prekroceni omezeni vratim ve vyjimce aktualni mezivysledek a nedopocitavam do konce
						if (n > MaxFactArgument) {
							throw MPIntOverflowException("Vysledek faktorialu pretekl maximalni velikost " + std::to_string(MaxBytes) + " bajtu.", std::move(raw));
						}
					}
				}
			}

			if constexpr (MaxBytes != Unlimited) {
				if (overflowed) {
					throw MPIntOverflowException("Vysledek faktorialu pretekl maximalni velikost " + std::to_string(MaxBytes) + " bajtu.", std::move(raw));
				}
			}

			return MPInt<MaxBytes>(std::move(raw)); // faktorial zachovava presnost vstupu
		}

		// vraci pocet bytu, ktere cislo aktualne zabira
		size_t byte_size() const noexcept {
			if (digits_.empty())
				return 0;
			const int top_bits = std::bit_width(digits_.back());
			const size_t top_bytes = (static_cast<size_t>(top_bits) + 7U) / 8U;
			return (digits_.size() - 1U) * sizeof(uint32_t) + top_bytes;
		}

		// prevede cislo do citelneho desitkoveho retezce
		std::string to_string() const;

		// porovna se s jinym cislem i s jinou presnosti
		template <size_t OtherBytes>
			requires ValidPrecision<OtherBytes>
		std::strong_ordering compare(const MPInt<OtherBytes>& other) const noexcept {
			if (is_negative_ != other.is_negative_) {
				return is_negative_ ? std::strong_ordering::less : std::strong_ordering::greater;
			}
			const std::strong_ordering abs_cmp = detail::compare_abs(digits_, other.digits_);
			if (is_negative_) {
				// u zapornych cisel znamena vetsi absolutni hodnota mensi cislo
				if (abs_cmp == std::strong_ordering::less) {
					return std::strong_ordering::greater;
				}
				if (abs_cmp == std::strong_ordering::greater) {
					return std::strong_ordering::less;
				}
				return std::strong_ordering::equal;
			}
			return abs_cmp;
		}

		// implementace binarnich operatoru +, -, *, / s automatickym vyberem vysledne presnosti
		template <size_t R>
			requires ValidPrecision<R>
		MPInt<ResultPrecision<MaxBytes, R>> operator+(const MPInt<R>& rhs) const {
			MPInt<Unlimited> raw = add_signed_raw(digits_, is_negative_, rhs.digits_, rhs.is_negative_);
			return MPInt<ResultPrecision<MaxBytes, R>>(std::move(raw));
		}

		template <size_t R>
			requires ValidPrecision<R>
		MPInt<ResultPrecision<MaxBytes, R>> operator-(const MPInt<R>& rhs) const {
			const bool rhs_flipped_neg = !rhs.is_zero() && !rhs.is_negative_;
			MPInt<Unlimited> raw = add_signed_raw(digits_, is_negative_, rhs.digits_, rhs_flipped_neg);
			return MPInt<ResultPrecision<MaxBytes, R>>(std::move(raw));
		}

		template <size_t R>
			requires ValidPrecision<R>
		MPInt<ResultPrecision<MaxBytes, R>> operator*(const MPInt<R>& rhs) const {
			MPInt<Unlimited> raw;
			if (!is_zero() && !rhs.is_zero()) { // pri jednom nulovem ciniteli vratim nulu
				raw.digits_ = detail::mul_abs(digits_, rhs.digits_);
				raw.is_negative_ = (is_negative_ != rhs.is_negative_);
				raw.normalize();
			}
			return MPInt<ResultPrecision<MaxBytes, R>>(std::move(raw));
		}

		template <size_t R>
			requires ValidPrecision<R>
		MPInt<ResultPrecision<MaxBytes, R>> operator/(const MPInt<R>& rhs) const {
			if (rhs.is_zero()) {
				throw std::domain_error("Nelze delit nulou.");
			}
			MPInt<Unlimited> raw;
			if (!is_zero()) { // pokud je citatel nula, nic nedelim a vratim nulu (prazdny vektor)
				raw.digits_ = detail::div_abs(digits_, rhs.digits_);
				raw.is_negative_ = (is_negative_ != rhs.is_negative_);
				raw.normalize();
			}
			return MPInt<ResultPrecision<MaxBytes, R>>(std::move(raw));
		}
	};

	class MPIntOverflowException final : public std::overflow_error {
	private:
		MPInt<Unlimited> overflowed_value_;

	public:
		MPIntOverflowException(const std::string& message, MPInt<Unlimited> overflowed_value)
			: std::overflow_error(message), overflowed_value_(std::move(overflowed_value)) {}

		const MPInt<Unlimited>& overflowed_value() const noexcept {
			return overflowed_value_;
		}
	};

	template<size_t MaxBytes>
		requires ValidPrecision<MaxBytes>
	void MPInt<MaxBytes>::verify_precision() {
		// kontrola bytoveho limitu vyhodnocena pri prekladu
		if constexpr (MaxBytes != Unlimited) {
			if (byte_size() > MaxBytes) {
				MPInt<Unlimited> overflowed;
				overflowed.digits_ = std::move(digits_);
				overflowed.is_negative_ = is_negative_;
				digits_.clear();
				is_negative_ = false;

				throw MPIntOverflowException(
					"Cislo preteklo maximalni velikost " + std::to_string(MaxBytes) + " bytu.",
					std::move(overflowed)
				);
			}

		}
	}

	// implementace konstruktoru z normalniho cisla
	template <size_t MaxBytes>
		requires ValidPrecision<MaxBytes>
	MPInt<MaxBytes>::MPInt(int64_t value) {
		if (value == 0) {
			return; // vektor zustava prazdny, znamenko kladne
		}

		uint64_t abs_val = 0;
		if (value < 0) {
			is_negative_ = true;
			abs_val = static_cast<uint64_t>(-(value + 1)) + 1ULL; // -1 +1 zajistuje spravne chovani i pri prevodu minimalni hodnoty int64_t - do bezznamenkove uz se urcite vejde i -MIN => muzu zase pricist 1 bez preteceni
		}
		else {
			abs_val = static_cast<uint64_t>(value);
		}

		while (abs_val > 0ULL) {
			digits_.push_back(static_cast<uint32_t>(abs_val & DigitMask)); // vafiltrovani aktualniho prvniho bloku - bitovy soucin - vynuluje vse mimo prvnich 32 bitu
			abs_val >>= DigitBits; // posun o 32 bitu doprava pro ziskani dalsiho bloku (cislice)
		}

		verify_precision();
	}

	template <size_t MaxBytes>
		requires ValidPrecision<MaxBytes>
	MPInt<MaxBytes>::MPInt(std::string_view str) {
		if (str.empty()) {
			throw std::invalid_argument("Prazdny retezec nelze prevest na cislo");
		}

		size_t pos = 0;
		if (str[0] == '-') {
			is_negative_ = true;
			pos = 1;
		}
		else if (str[0] == '+') {
			pos = 1; // jen posunuti pozice za znamenko
		}

		const std::string_view digits = str.substr(pos);
		if (digits.empty()) {
			throw std::invalid_argument("Retezec obsahuje pouze znamenko bez cislic");
		}

		const bool all_digits = std::all_of(digits.begin(), digits.end(), [](char c) noexcept {
			return c >= '0' && c <= '9';
		});
		if (!all_digits) {
			throw std::invalid_argument("Retezec obsahuje neplatne znaky");
		}

		constexpr std::size_t ChunkSize = 9; // zpracovani po blocich deviti cislic - to je jesle vejde do jedne moji velke cislice
		for (size_t i = 0; i < digits.size(); i += ChunkSize) {
			const std::string_view chunk = digits.substr(i, ChunkSize);
			uint32_t chunk_val = 0;
			uint32_t chunk_pow = 1;
			for (char c : chunk) {
				chunk_val = chunk_val * 10U + static_cast<uint32_t>(c - '0');
				chunk_pow *= 10U;
			}
			mul_add_u32(chunk_pow, chunk_val);
		}

		normalize();
		verify_precision();
	}

	template <size_t MaxBytes>
		requires ValidPrecision<MaxBytes>
	std::string MPInt<MaxBytes>::to_string() const {
		if (digits_.empty())
			return "0";

		std::vector<uint32_t> temp = digits_;
		std::vector<uint32_t> decimal_blocks;
		constexpr uint32_t Base10_pow9 = 1000000000U;

		while (!temp.empty()) {
			uint64_t rem = 0;
			for (size_t i = temp.size(); i > 0; i--) {
				const uint64_t cur = (rem << DigitBits) | temp[i - 1];
				temp[i - 1] = static_cast<uint32_t>(cur / Base10_pow9);
				rem = cur % Base10_pow9;
			}
			detail::trim_zeros(temp);
			decimal_blocks.push_back(static_cast<uint32_t>(rem));
		}

		std::string result;
		if (is_negative_) {
			result.push_back('-');
		}

		result += std::to_string(decimal_blocks.back()); // prvni blok nedoplnuji nulami zleva

		// ostatni bloky uprostred nulami doplnit musim
		for (size_t i = decimal_blocks.size() - 1; i > 0; i--) {
			const std::string block_str = std::to_string(decimal_blocks[i - 1]);
			result.append(9U - block_str.size(), '0');
			result.append(block_str);
		}

		return result;
	}

	template<size_t L, size_t R>
		requires ValidPrecision<L> && ValidPrecision<R>
	std::strong_ordering operator<=>(const MPInt<L>& lhs, const MPInt<R>& rhs) noexcept {
		return lhs.compare(rhs);
	}

	template<size_t L, size_t R>
		requires ValidPrecision<L>&& ValidPrecision<R>
	bool operator==(const MPInt<L>& lhs, const MPInt<R>& rhs) noexcept {
		return lhs.compare(rhs) == std::strong_ordering::equal;
	}

	template <size_t MaxBytes>
		requires ValidPrecision<MaxBytes>
	std::ostream& operator<<(std::ostream& os, const MPInt<MaxBytes>& value) {
		return os << value.to_string();
	}
}
