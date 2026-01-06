#include <iostream>
#include <string>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <optional>
#include <limits> 

static std::string strip_binary(const std::string& in) {
    std::string s;
    s.reserve(in.size());
    for (char c : in) {
        if (c == ' ' || c == '\t' || c == '_' || c == '\n' || c == '\r') continue;
        s.push_back(c);
    }
    if (s.rfind("0b", 0) == 0 || s.rfind("0B", 0) == 0) {
        s = s.substr(2);
    }
    return s;
}

static std::optional<uint32_t> parse_bin32(const std::string& input) {
    std::string s = strip_binary(input);
    if (s.empty()) return std::nullopt;
    if (s.size() > 32) return std::nullopt;

    uint32_t value = 0;
    for (char c : s) {
        if (c != '0' && c != '1') return std::nullopt;
        value = (value << 1) | (c == '1' ? 1u : 0u);
    }
    // jeśli podano mniej niż 32 bity – to jest „naturalny” zapis, więc traktujemy jak liczbę i
    // dopisujemy zera z lewej (czyli po prostu zostaje wartość).
    return value;
}

static std::string to_bin32(uint32_t x) {
    std::string out;
    out.reserve(32);
    for (int i = 31; i >= 0; --i) {
        out.push_back(((x >> i) & 1u) ? '1' : '0');
        if (i % 4 == 0 && i != 0) out.push_back(' '); // grupowanie po 4 bity
    }
    return out;
}

static float bits_to_float(uint32_t bits) {
    float f;
    static_assert(sizeof(float) == sizeof(uint32_t), "float musi mieć 32 bity");
    std::memcpy(&f, &bits, sizeof(bits));
    return f;
}

static uint32_t float_to_bits(float f) {
    uint32_t bits;
    std::memcpy(&bits, &f, sizeof(bits));
    return bits;
}

// Konwersja: KOD WEWNĘTRZNY -> IEEE754 (bity float32)
static bool internal_to_ieee(uint32_t internalBits, uint32_t& ieeeBits) {
    if (internalBits == 0) {
        ieeeBits = 0; // +0.0
        return true;
    }

    uint32_t Eprime = (internalBits >> 24) & 0xFFu;   // bity 31..24
    uint32_t S      = (internalBits >> 23) & 0x1u;    // bit 23
    uint32_t F      =  internalBits        & 0x7FFFFFu; // bity 22..0

    if (Eprime == 0) {
        // Zgodnie z założeniem: 0 ma być 0000 0000. Innych przypadków E'=0 nie przewidujemy.
        return false;
    }

    uint32_t E = (Eprime - 1u) & 0xFFu;  // E = E' - 1

    // Złożenie IEEE: S na bicie 31, E na 30..23, F na 22..0
    ieeeBits = (S << 31) | (E << 23) | F;
    return true;
}

// Konwersja: IEEE754 (bity float32) -> KOD WEWNĘTRZNY
static bool ieee_to_internal(uint32_t ieeeBits, uint32_t& internalBits) {
    uint32_t S = (ieeeBits >> 31) & 0x1u;
    uint32_t E = (ieeeBits >> 23) & 0xFFu;
    uint32_t F =  ieeeBits        & 0x7FFFFFu;

    // Zero (zarówno +0 jak i -0) mapujemy na 0x00000000 w kodzie wewnętrznym
    if (E == 0 && F == 0) {
        internalBits = 0;
        return true;
    }

    // IEEE: E==255 to Inf/NaN. W naszej regule E' = E+1 nie ma reprezentacji (256).
    // Dokument zwykle operuje na liczbach skończonych, więc tu zgłaszamy brak obsługi.
    if (E == 0xFFu) {
        return false;
    }

    uint32_t Eprime = (E + 1u) & 0xFFu; // E' = E + 1 (dla E=254 daje 255)

    // Złożenie wewnętrzne: E' w 31..24, S w 23, F w 22..0
    internalBits = (Eprime << 24) | (S << 23) | F;
    return true;
}

static void print_word_info(const std::string& label, uint32_t bits, bool asIEEE) {
    std::cout << label << ":\n";
    std::cout << "  BIN: " << to_bin32(bits) << "\n";
    std::cout << "  HEX: 0x" << std::hex << std::uppercase << std::setw(8) << std::setfill('0') << bits
              << std::dec << std::nouppercase << "\n";
    if (asIEEE) {
        float f = bits_to_float(bits);
        std::cout << "  FLOAT: " << std::setprecision(10) << f << "\n";
    }
}

int main() {
    std::cout << "Konwerter: kod WEWNETRZNY <-> IEEE 754 float32\n";
    std::cout << "Wejscie: 32-bitowy zapis binarny (0/1). Dopuszczalne spacje, '_' i prefix 0b.\n\n";

    while (true) {
        std::cout << "Wybierz tryb:\n";
        std::cout << "  1) WEWNETRZNY -> IEEE754\n";
        std::cout << "  2) IEEE754 -> WEWNETRZNY\n";
        std::cout << "  0) Wyjscie\n";
        std::cout << "Twoj wybor: ";

        int mode = -1;
        if (!(std::cin >> mode)) return 0;
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');

        if (mode == 0) break;
        if (mode != 1 && mode != 2) {
            std::cout << "Niepoprawny wybor.\n\n";
            continue;
        }

        std::cout << "Podaj 32-bitowe slowo w zapisie binarnym: ";
        std::string line;
        std::getline(std::cin, line);

        auto maybe = parse_bin32(line);
        if (!maybe.has_value()) {
            std::cout << "Blad: podaj max 32 bity (tylko 0/1).\n\n";
            continue;
        }

        uint32_t inBits = *maybe;
        uint32_t outBits = 0;
        bool ok = false;

        if (mode == 1) {
            ok = internal_to_ieee(inBits, outBits);
            if (!ok) {
                std::cout << "Blad: nieobslugiwany przypadek kodu wewnetrznego (np. E'=0 dla niezera).\n\n";
                continue;
            }
            print_word_info("WEWNETRZNY (wejscie)", inBits, false);
            print_word_info("IEEE754 (wynik)", outBits, true);
        } else {
            ok = ieee_to_internal(inBits, outBits);
            if (!ok) {
                std::cout << "Blad: nieobslugiwany przypadek IEEE (Inf/NaN: E=255).\n\n";
                continue;
            }
            print_word_info("IEEE754 (wejscie)", inBits, true);
            print_word_info("WEWNETRZNY (wynik)", outBits, false);
        }

        std::cout << "\n";
    }

    std::cout << "Koniec.\n";
    return 0;
}
