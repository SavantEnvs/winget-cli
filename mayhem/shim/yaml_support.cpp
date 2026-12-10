// Linux stand-ins for the symbols Yaml.cpp / YamlWrapper.cpp need from the rest of
// AppInstallerSharedLib and from Win32 (Trim, CaseInsensitiveEquals and FoldCase are in strings_shim.cpp).
// Win32: IsTextUnicode (heuristic after Wine's), MultiByteToWideChar (strict UTF-8 / Windows-1252 into
// UTF-16 code units, as on Windows), WideCharToMultiByte, GetLastError. Logging is disabled (upstream's
// default with no channel enabled); Hash::ComputeHash is only reached by Load overloads not fuzzed here.
// Upstream Yaml.cpp and YamlWrapper.cpp are compiled unmodified, in place.
#include <pch.h>
#include "AppInstallerLogging.h"
#include "AppInstallerStrings.h"
#include "winget/Hash.h"

#include <algorithm>
#include <cctype>
#include <istream>
#include <limits>
#include <string>
#include <string_view>

using namespace std::string_view_literals;

// ---------------------------------------------------------------------------
// Win32 API emulation (declared in shim/winshim.h)
// ---------------------------------------------------------------------------
namespace
{
    thread_local DWORD t_lastError = 0;

    // Windows-1252 0x80..0x9F. Undefined slots (0x81, 0x8D, 0x8F, 0x90, 0x9D) map to
    // the same code point, which is what MultiByteToWideChar(1252) does on Windows.
    constexpr uint16_t c_cp1252High[32] = {
        0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
        0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178,
    };

    // Decodes one UTF-8 sequence strictly (no overlongs, no surrogates, <= U+10FFFF).
    // Returns number of bytes consumed, 0 if invalid (then cp is unset).
    size_t DecodeUtf8(const unsigned char* s, size_t n, uint32_t& cp)
    {
        unsigned char c = s[0];
        if (c < 0x80) { cp = c; return 1; }
        size_t len; uint32_t min;
        if ((c & 0xE0) == 0xC0) { len = 2; cp = c & 0x1F; min = 0x80; }
        else if ((c & 0xF0) == 0xE0) { len = 3; cp = c & 0x0F; min = 0x800; }
        else if ((c & 0xF8) == 0xF0) { len = 4; cp = c & 0x07; min = 0x10000; }
        else return 0;
        if (n < len) return 0;
        for (size_t i = 1; i < len; ++i)
        {
            if ((s[i] & 0xC0) != 0x80) return 0;
            cp = (cp << 6) | (s[i] & 0x3F);
        }
        if (cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return 0;
        return len;
    }

    // Converts to UTF-16 code units (stored in wchar_t, as on Windows). Returns false on
    // invalid input when strict; otherwise substitutes U+FFFD per bad byte.
    bool ToUtf16(UINT cp, bool strict, const char* in, size_t inLen, std::u16string& out)
    {
        const unsigned char* s = reinterpret_cast<const unsigned char*>(in);
        if (cp == 1252)
        {
            for (size_t i = 0; i < inLen; ++i)
            {
                unsigned char c = s[i];
                out.push_back(c >= 0x80 && c < 0xA0 ? c_cp1252High[c - 0x80] : c);
            }
            return true;
        }
        // CP_UTF8 (anything else treated as UTF-8 too)
        size_t i = 0;
        while (i < inLen)
        {
            uint32_t code;
            size_t used = DecodeUtf8(s + i, inLen - i, code);
            if (!used)
            {
                if (strict) return false;
                out.push_back(0xFFFD);
                ++i;
                continue;
            }
            i += used;
            if (code >= 0x10000)
            {
                code -= 0x10000;
                out.push_back(static_cast<char16_t>(0xD800 + (code >> 10)));
                out.push_back(static_cast<char16_t>(0xDC00 + (code & 0x3FF)));
            }
            else
            {
                out.push_back(static_cast<char16_t>(code));
            }
        }
        return true;
    }

    uint16_t Unit(const unsigned char* b, size_t i, bool reverse)
    {
        return reverse ? static_cast<uint16_t>((b[2 * i] << 8) | b[2 * i + 1]) : static_cast<uint16_t>(b[2 * i] | (b[2 * i + 1] << 8));
    }
}

DWORD GetLastError() { return t_lastError; }

int MultiByteToWideChar(UINT cp, DWORD flags, const char* in, int inLen, wchar_t* out, int outLen)
{
    if (!in || inLen == 0) { t_lastError = E_INVALIDARG & 0xFFFF; return 0; }
    size_t len = inLen < 0 ? std::strlen(in) + 1 : static_cast<size_t>(inLen);
    std::u16string units;
    if (!ToUtf16(cp, (flags & MB_ERR_INVALID_CHARS) != 0, in, len, units))
    {
        t_lastError = ERROR_NO_UNICODE_TRANSLATION;
        return 0;
    }
    if (outLen == 0) { t_lastError = 0; return static_cast<int>(units.size()); }
    if (static_cast<size_t>(outLen) < units.size()) { t_lastError = 122; /* ERROR_INSUFFICIENT_BUFFER */ return 0; }
    std::copy(units.begin(), units.end(), out);
    t_lastError = 0;
    return static_cast<int>(units.size());
}

int WideCharToMultiByte(UINT, DWORD, const wchar_t* in, int inLen, char* out, int outLen, const char*, BOOL*)
{
    // Input is UTF-16 code units held in wchar_t; output UTF-8. Lone surrogates -> U+FFFD.
    if (!in || inLen == 0) { t_lastError = E_INVALIDARG & 0xFFFF; return 0; }
    size_t len = static_cast<size_t>(inLen);
    std::string r;
    for (size_t i = 0; i < len; ++i)
    {
        uint32_t c = static_cast<uint32_t>(in[i]) & 0xFFFF;
        if (c >= 0xD800 && c <= 0xDBFF && i + 1 < len && (static_cast<uint32_t>(in[i + 1]) & 0xFC00) == 0xDC00)
        {
            c = 0x10000 + ((c - 0xD800) << 10) + ((static_cast<uint32_t>(in[i + 1]) & 0xFFFF) - 0xDC00);
            ++i;
        }
        else if (c >= 0xD800 && c <= 0xDFFF)
        {
            c = 0xFFFD;
        }
        if (c < 0x80) r += static_cast<char>(c);
        else if (c < 0x800) { r += static_cast<char>(0xC0 | (c >> 6)); r += static_cast<char>(0x80 | (c & 0x3F)); }
        else if (c < 0x10000) { r += static_cast<char>(0xE0 | (c >> 12)); r += static_cast<char>(0x80 | ((c >> 6) & 0x3F)); r += static_cast<char>(0x80 | (c & 0x3F)); }
        else { r += static_cast<char>(0xF0 | (c >> 18)); r += static_cast<char>(0x80 | ((c >> 12) & 0x3F)); r += static_cast<char>(0x80 | ((c >> 6) & 0x3F)); r += static_cast<char>(0x80 | (c & 0x3F)); }
    }
    if (outLen == 0) { t_lastError = 0; return static_cast<int>(r.size()); }
    if (static_cast<size_t>(outLen) < r.size()) { t_lastError = 122; return 0; }
    std::memcpy(out, r.data(), r.size());
    t_lastError = 0;
    return static_cast<int>(r.size());
}

// Heuristic modelled on Wine's RtlIsTextUnicode (Windows checks only the first 256
// characters). Only the requested tests are run; *pResult receives those that passed.
BOOL IsTextUnicode(const void* buf, int len, INT* pResult)
{
    const unsigned char* b = static_cast<const unsigned char*>(buf);
    if (len < 2) { if (pResult) *pResult = 0; return FALSE; }
    INT flags = pResult ? *pResult : ~0;
    INT out = 0;
    size_t n = static_cast<size_t>(len) / 2;
    if (n > 256) n = 256;

    for (bool reverse : { false, true })
    {
        INT fAscii = reverse ? IS_TEXT_UNICODE_REVERSE_ASCII16 : IS_TEXT_UNICODE_ASCII16;
        INT fStats = reverse ? IS_TEXT_UNICODE_REVERSE_STATISTICS : IS_TEXT_UNICODE_STATISTICS;
        INT fCtrl = reverse ? IS_TEXT_UNICODE_REVERSE_CONTROLS : IS_TEXT_UNICODE_CONTROLS;

        if (flags & fAscii)
        {
            bool all = true;
            for (size_t i = 0; i < n && all; ++i) { uint16_t u = Unit(b, i, reverse); all = (u >> 8) == 0 && u != 0; }
            if (all) out |= fAscii;
        }
        if (flags & fStats)
        {
            long lo = 0, hi = 0;
            for (size_t i = 0; i + 1 < n; ++i)
            {
                uint16_t a = Unit(b, i, reverse), c = Unit(b, i + 1, reverse);
                lo += std::abs(static_cast<int>(a & 0xFF) - static_cast<int>(c & 0xFF));
                hi += std::abs(static_cast<int>(a >> 8) - static_cast<int>(c >> 8));
            }
            if (3 * hi < lo) out |= fStats;
        }
        if (flags & fCtrl)
        {
            for (size_t i = 0; i < n; ++i)
            {
                uint16_t u = Unit(b, i, reverse);
                if (u == '\r' || u == '\n' || u == '\t' || u == ' ' || u == 0x3000) { out |= fCtrl; break; }
            }
        }
    }

    if (pResult) *pResult = out;
    // Reverse results mean "not (LE) Unicode"; IS_TEXT_UNICODE_UNICODE_MASK == 0xF.
    if (out & 0xF0) return FALSE;
    return (out & 0x0F) ? TRUE : FALSE;
}

// ---------------------------------------------------------------------------
// AppInstallerStrings.cpp subset (bodies copied from upstream where portable)
// ---------------------------------------------------------------------------
namespace AppInstaller::Utility
{
    std::string ConvertToUTF8(std::wstring_view input)
    {
        if (input.empty()) return {};
        int n = WideCharToMultiByte(CP_UTF8, 0, input.data(), wil::safe_cast<int>(input.length()), nullptr, 0, nullptr, nullptr);
        THROW_LAST_ERROR_IF(n == 0);
        std::string result(static_cast<size_t>(n), '\0');
        int w = WideCharToMultiByte(CP_UTF8, 0, input.data(), wil::safe_cast<int>(input.length()), &result[0], n, nullptr, nullptr);
        if (w != n) abort();
        return result;
    }

    std::wstring ConvertToUTF16(std::string_view input, UINT codePage)
    {
        if (input.empty()) return {};
        int n = MultiByteToWideChar(codePage, 0, input.data(), wil::safe_cast<int>(input.length()), nullptr, 0);
        THROW_LAST_ERROR_IF(n == 0);
        std::wstring result(static_cast<size_t>(n), L'\0');
        int w = MultiByteToWideChar(codePage, 0, input.data(), wil::safe_cast<int>(input.length()), &result[0], n);
        if (w != n) abort();
        return result;
    }

    std::optional<std::wstring> TryConvertToUTF16(std::string_view input, UINT codePage)
    {
        if (input.empty()) return std::wstring{};
        int n = MultiByteToWideChar(codePage, 0, input.data(), wil::safe_cast<int>(input.length()), nullptr, 0);
        if (n == 0) return {};
        std::wstring result(static_cast<size_t>(n), L'\0');
        int w = MultiByteToWideChar(codePage, 0, input.data(), wil::safe_cast<int>(input.length()), &result[0], n);
        if (w != n) return {};
        return std::optional{ result };
    }

    std::string ReadEntireStream(std::istream& stream)
    {
        std::streampos currentPos = stream.tellg();
        stream.seekg(0, std::ios_base::end);
        auto offset = stream.tellg() - currentPos;
        stream.seekg(currentPos);
        THROW_HR_IF(E_OUTOFMEMORY, offset > static_cast<std::streamoff>(std::numeric_limits<uint32_t>::max()));
        std::string result(static_cast<size_t>(offset), '\0');
        stream.read(&result[0], offset);
        return result;
    }

    size_t FindControlCodeToConvert(std::string_view input, size_t offset)
    {
        size_t nextControl = offset;
        while (nextControl < input.size())
        {
            char currentChar = input[nextControl];
            if (currentChar >= 0 && currentChar < 0x20 && currentChar != '\t' && currentChar != '\n' && currentChar != '\r')
            {
                break;
            }
            if (currentChar == 0x7F)
            {
                break;
            }
            ++nextControl;
        }
        return nextControl < input.size() ? nextControl : std::string::npos;
    }
}

// ---------------------------------------------------------------------------
// AppInstallerLogging.cpp: logging disabled (no loggers configured == upstream default)
// ---------------------------------------------------------------------------
namespace AppInstaller::Logging
{
    DiagnosticLogger& Log()
    {
        static DiagnosticLogger s_logger;
        return s_logger;
    }

    bool DiagnosticLogger::IsEnabled(Channel, Level) const { return false; }
    void DiagnosticLogger::Write(Channel, Level, std::string_view) {}
}

// ---------------------------------------------------------------------------
// Hash.cpp (BCrypt): only reached by the file/stream Load overloads with a hash
// out-param, never by Load(std::string_view).
// ---------------------------------------------------------------------------
namespace AppInstaller::Cryptography
{
    Hash::HashBuffer Hash::ComputeHash(HashAlgorithm, const uint8_t*, std::uint32_t)
    {
        THROW_HR(E_NOTIMPL);
    }
}
