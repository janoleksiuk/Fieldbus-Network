#define UNICODE
#define _UNICODE

#include <windows.h>
#include <cstdint>
#include <cstring>
#include <string>
#include <sstream>
#include <iomanip>
#include <optional>

enum : int {
    ID_RAD_INTERNAL_TO_IEEE = 101,
    ID_RAD_IEEE_TO_INTERNAL = 102,
    ID_EDIT_INPUT           = 201,
    ID_BTN_CONVERT          = 301,
    ID_EDIT_OUTPUT          = 401
};

static std::wstring strip_binary_ws(const std::wstring& in) {
    std::wstring s;
    s.reserve(in.size());
    for (wchar_t c : in) {
        if (c == L' ' || c == L'\t' || c == L'\n' || c == L'\r' || c == L'_') continue;
        s.push_back(c);
    }
    if (s.rfind(L"0b", 0) == 0 || s.rfind(L"0B", 0) == 0) {
        s = s.substr(2);
    }
    return s;
}

static std::optional<uint32_t> parse_bin32_ws(const std::wstring& input) {
    std::wstring s = strip_binary_ws(input);
    if (s.empty()) return std::nullopt;
    if (s.size() > 32) return std::nullopt;

    uint32_t value = 0;
    for (wchar_t c : s) {
        if (c != L'0' && c != L'1') return std::nullopt;
        value = (value << 1) | (c == L'1' ? 1u : 0u);
    }
    return value; // jeśli mniej niż 32 bity — naturalny zapis liczby, zera „z lewej” są domyślne
}

static std::wstring to_bin32_ws(uint32_t x) {
    std::wstring out;
    out.reserve(32 + 7); // spacje co 4 bity
    for (int i = 31; i >= 0; --i) {
        out.push_back(((x >> i) & 1u) ? L'1' : L'0');
        if (i % 4 == 0 && i != 0) out.push_back(L' ');
    }
    return out;
}

static std::wstring to_hex8_ws(uint32_t x) {
    std::wstringstream ss;
    ss << L"0x" << std::hex << std::uppercase << std::setw(8) << std::setfill(L'0') << x;
    return ss.str();
}

static float bits_to_float(uint32_t bits) {
    float f;
    static_assert(sizeof(float) == sizeof(uint32_t), "float musi miec 32 bity");
    std::memcpy(&f, &bits, sizeof(bits));
    return f;
}

// Konwersja: KOD WEWNĘTRZNY -> IEEE754 (bity float32)
// WEW: [31..24]=E' , [23]=S , [22..0]=F
// IEEE: [31]=S, [30..23]=E, [22..0]=F, gdzie E = E' - 1, E' = E + 1
static bool internal_to_ieee(uint32_t internalBits, uint32_t& ieeeBits) {
    if (internalBits == 0) {
        ieeeBits = 0; // +0.0
        return true;
    }
    uint32_t Eprime = (internalBits >> 24) & 0xFFu;
    uint32_t S      = (internalBits >> 23) & 0x1u;
    uint32_t F      =  internalBits        & 0x7FFFFFu;

    if (Eprime == 0) {
        // według założenia zero jest 0x00000000; inne przypadki E'=0 uznajemy za błąd
        return false;
    }

    uint32_t E = (Eprime - 1u) & 0xFFu;
    ieeeBits = (S << 31) | (E << 23) | F;
    return true;
}

// Konwersja: IEEE754 -> KOD WEWNĘTRZNY
static bool ieee_to_internal(uint32_t ieeeBits, uint32_t& internalBits) {
    uint32_t S = (ieeeBits >> 31) & 0x1u;
    uint32_t E = (ieeeBits >> 23) & 0xFFu;
    uint32_t F =  ieeeBits        & 0x7FFFFFu;

    // +0 i -0 mapujemy na 0 w kodzie wewnętrznym
    if (E == 0 && F == 0) {
        internalBits = 0;
        return true;
    }

    // Inf/NaN (E=255) nie ma reprezentacji w naszym E' = E+1 (wyszłoby 256)
    if (E == 0xFFu) {
        return false;
    }

    uint32_t Eprime = (E + 1u) & 0xFFu;
    internalBits = (Eprime << 24) | (S << 23) | F;
    return true;
}

static std::wstring format_block_ws(const std::wstring& title, uint32_t bits, bool asIEEE) {
    std::wstringstream ss;
    ss << title << L"\r\n";
    ss << L"  BIN: " << to_bin32_ws(bits) << L"\r\n";
    ss << L"  HEX: " << to_hex8_ws(bits) << L"\r\n";
    if (asIEEE) {
        float f = bits_to_float(bits);
        ss << L"  FLOAT: " << std::setprecision(10) << f << L"\r\n";
    }
    ss << L"\r\n";
    return ss.str();
}

static void set_text(HWND hWnd, const std::wstring& text) {
    SetWindowTextW(hWnd, text.c_str());
}

static std::wstring get_text(HWND hWnd) {
    int len = GetWindowTextLengthW(hWnd);
    std::wstring s(len, L'\0');
    GetWindowTextW(hWnd, s.data(), len + 1);
    return s;
}

static void show_error(HWND parent, const std::wstring& msg) {
    MessageBoxW(parent, msg.c_str(), L"Błąd", MB_ICONERROR | MB_OK);
}

struct AppState {
    bool modeInternalToIeee = true;
    HWND hInput = nullptr;
    HWND hOutput = nullptr;
    HWND hRad1 = nullptr;
    HWND hRad2 = nullptr;
};

static void do_convert(HWND hWnd, AppState& st) {
    std::wstring input = get_text(st.hInput);
    auto maybe = parse_bin32_ws(input);
    if (!maybe.has_value()) {
        show_error(hWnd, L"Podaj liczbę binarną (0/1), maks. 32 bity.\nDopuszczalne: spacje, '_', prefix 0b.");
        return;
    }

    uint32_t inBits = *maybe;
    uint32_t outBits = 0;

    std::wstringstream out;

    if (st.modeInternalToIeee) {
        // WEW -> IEEE
        if (!internal_to_ieee(inBits, outBits)) {
            show_error(hWnd, L"Nieobsługiwany kod wewnętrzny (np. E'=0 dla niezera).");
            return;
        }
        out << format_block_ws(L"WEJŚCIE: KOD WEWNĘTRZNY", inBits, false);
        out << format_block_ws(L"WYNIK: IEEE 754 (float32)", outBits, true);
    } else {
        // IEEE -> WEW
        if (!ieee_to_internal(inBits, outBits)) {
            show_error(hWnd, L"Nieobsługiwany przypadek IEEE: Inf/NaN (E=255).");
            return;
        }
        out << format_block_ws(L"WEJŚCIE: IEEE 754 (float32)", inBits, true);
        out << format_block_ws(L"WYNIK: KOD WEWNĘTRZNY", outBits, false);
    }

    set_text(st.hOutput, out.str());
}

static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    static AppState st;

    switch (msg) {
    case WM_CREATE: {
        // Font systemowy
        HFONT hFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);

        CreateWindowW(L"STATIC", L"Tryb konwersji:", WS_CHILD | WS_VISIBLE,
                      12, 12, 140, 20, hWnd, nullptr, nullptr, nullptr);

        st.hRad1 = CreateWindowW(L"BUTTON", L"WEWNETRZNY -> IEEE 754",
                                 WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON,
                                 12, 36, 220, 22, hWnd, (HMENU)ID_RAD_INTERNAL_TO_IEEE, nullptr, nullptr);

        st.hRad2 = CreateWindowW(L"BUTTON", L"IEEE 754 -> WEWNETRZNY",
                                 WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON,
                                 12, 60, 220, 22, hWnd, (HMENU)ID_RAD_IEEE_TO_INTERNAL, nullptr, nullptr);

        SendMessageW(st.hRad1, BM_SETCHECK, BST_CHECKED, 0); // domyślnie WEW->IEEE
        st.modeInternalToIeee = true;

        CreateWindowW(L"STATIC", L"Wejście (binarnie, max 32 bity):", WS_CHILD | WS_VISIBLE,
                      12, 92, 260, 20, hWnd, nullptr, nullptr, nullptr);

        st.hInput = CreateWindowW(L"EDIT", L"",
                                  WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
                                  12, 114, 520, 24, hWnd, (HMENU)ID_EDIT_INPUT, nullptr, nullptr);

        HWND hBtn = CreateWindowW(L"BUTTON", L"Konwertuj",
                                  WS_CHILD | WS_VISIBLE,
                                  12, 150, 120, 28, hWnd, (HMENU)ID_BTN_CONVERT, nullptr, nullptr);

        CreateWindowW(L"STATIC", L"Wynik:", WS_CHILD | WS_VISIBLE,
                      12, 190, 80, 20, hWnd, nullptr, nullptr, nullptr);

        st.hOutput = CreateWindowW(L"EDIT", L"",
                                   WS_CHILD | WS_VISIBLE | WS_BORDER |
                                   ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | WS_VSCROLL,
                                   12, 212, 520, 260, hWnd, (HMENU)ID_EDIT_OUTPUT, nullptr, nullptr);

        // Ustaw font dla kontrolek
        for (HWND h : { st.hRad1, st.hRad2, st.hInput, hBtn, st.hOutput }) {
            SendMessageW(h, WM_SETFONT, (WPARAM)hFont, TRUE);
        }

        // Podpowiedź przykładowa (możesz usunąć)
        set_text(st.hInput, L"10000000000000000000000000000000"); // 0x80000000
        set_text(st.hOutput, L"");
        return 0;
    }

    case WM_COMMAND: {
        int id = LOWORD(wParam);

        if (id == ID_RAD_INTERNAL_TO_IEEE) {
            st.modeInternalToIeee = true;
            SendMessageW(st.hRad1, BM_SETCHECK, BST_CHECKED, 0);
            SendMessageW(st.hRad2, BM_SETCHECK, BST_UNCHECKED, 0);
            return 0;
        }
        if (id == ID_RAD_IEEE_TO_INTERNAL) {
            st.modeInternalToIeee = false;
            SendMessageW(st.hRad2, BM_SETCHECK, BST_CHECKED, 0);
            SendMessageW(st.hRad1, BM_SETCHECK, BST_UNCHECKED, 0);
            return 0;
        }
        if (id == ID_BTN_CONVERT) {
            do_convert(hWnd, st);
            return 0;
        }
        return 0;
    }

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    const wchar_t CLASS_NAME[] = L"ConverterWin32Class";

    WNDCLASSW wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);

    RegisterClassW(&wc);

    HWND hWnd = CreateWindowExW(
        0, CLASS_NAME, L"Konwerter: kod WEWNETRZNY <-> IEEE 754 (float32)",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 570, 540,
        nullptr, nullptr, hInstance, nullptr
    );

    if (!hWnd) return 0;

    ShowWindow(hWnd, nCmdShow);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
