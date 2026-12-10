#pragma once

#include <vector>
#include <utility>
#include <bit>
#include <stdexcept>
#include <string>

namespace mpcalc {
	inline constexpr size_t Unlimited = 0; // definice neomezene presnosti

	template<size_t N>
	concept ValidPrecision = (N == Unlimited || N >= 4); // presnost minimalne 4 nebo neomezena

	class MPIntOverflowException; // dopredna deklarace

	template<size_t MaxBytes = Unlimited>
		requires ValidPrecision<MaxBytes>
	class MPInt {
	private:
		std::vector<uint32_t> digits_; // 32bitove bloky v little-endian (cislice v soustave o zakladu 2^32)
		bool is_negative_ = false; // znamenko

		// udrzuje zakladni podminky - zadne nuly na konci a neexistuje -0
		void normalize() noexcept {
			while (!digits_.empty() && digits_.back() == 0) {
				digits_.pop_back();
			}
			if (digits_.empty()) {
				is_negative_ = false;
			}
		}

		// umozneni propojeni vsech variant MPInt
		template <size_t OtherBytes>
			requires ValidPrecision<OtherBytes>
		friend class MPInt;
	
	public:
		// defaultni konstruktor - tvori nulu
		MPInt() noexcept = default;

		// konsturktor ze standardniho cisla (64bitoveho)
		explicit MPInt(int64_t value);

		// copy move semantika - rule of zero - RAII implementovana ve vector - diky noexcept pouziva move semantiku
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

		// vraci pocet bytu, ktere cislo aktualne zabira
		size_t byte_size() const noexcept {
			if (digits_.empty())
				return 0;
			const int top_bits = std::bit_width(digits_.back());
			const size_t top_bytes = (static_cast<size_t>(top_bits) + 7U) / 8U;
			return (digits_.size() - 1U) * sizeof(int32_t) + top_bytes;
		}

		// TODO: docasna metoda pro testovani parsovani
		const std::vector<uint32_t>& raw_digits() const noexcept {
			return digits_;
		}
	};

	class MPIntOverflowException : public std::overflow_error {
	private:
		MPInt<Unlimited> overflowed_value_;

	public:
		MPIntOverflowException(const std::string& message, MPInt<Unlimited> overflowed_vlaue)
			: std::overflow_error(message), overflowed_value_(std::move(overflowed_vlaue)) {}

		const MPInt<Unlimited>& overflowed_value() const noexcept {
			return overflowed_value_;
		}
	};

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
			digits_.push_back(static_cast<uint32_t>(abs_val & 0xFFFFFFFFULL)); // vafiltrovani aktualniho prvniho bloku - bitovy soucin - vynuluje vse mimo prvnich 32 bitu
			abs_val >>= 32; // posun o 32 bitu doprava pro ziskani dalsiho bloku (cislice)
		}

		// kontrola bytoveho limitu vyhodnocena pri prekladu
		if constexpr (MaxBytes != Unlimited) {
			if (byte_size() > MaxBytes) {
				MPInt<Unlimited> overflowed;
				overflowed.digits_ = std::move(digits_);
				overflowed.is_negative_ = is_negative_;
				digits_.clear();
				is_negative_ = false;

				throw MPIntOverflowException(
					"Cislo preteklo maximalni velikost " + std::to_string(MaxBytes) + "bytu.",
					std::move(overflowed)
				);
			}

		}
	}


}
