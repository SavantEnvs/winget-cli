// Win32 API emulation for CommonCore sources (declared in shim/winshim.h).
// IsCharAlphaNumericA: on Windows this classifies the byte in the ANSI code page; emulated here for
// Windows-1252 (en-US default): ASCII letters/digits, the 1252 letters in 0x80..0x9F (S/Z/OE caron etc.),
// and the Latin-1 letters 0xAA, 0xB5, 0xBA, 0xC0..0xFF except 0xD7 and 0xF7.
#include "winshim.h"

BOOL IsCharAlphaNumericA(CHAR ch)
{
    unsigned char c = static_cast<unsigned char>(ch);
    if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) return TRUE;
    switch (c)
    {
    case 0x83: case 0x8A: case 0x8C: case 0x8E: case 0x9A: case 0x9C: case 0x9E: case 0x9F:
    case 0xAA: case 0xB5: case 0xBA:
        return TRUE;
    default:
        break;
    }
    return (c >= 0xC0 && c != 0xD7 && c != 0xF7) ? TRUE : FALSE;
}

// IsValidURL (urlmon): S_OK when the string parses as an absolute URL ("scheme:..." with a valid scheme:
// ALPHA *( ALPHA / DIGIT / "+" / "-" / "." )), S_FALSE otherwise, E_INVALIDARG for null.
HRESULT IsValidURL(void*, PCWSTR szURL, DWORD)
{
    if (!szURL) return E_INVALIDARG;
    const wchar_t* p = szURL;
    auto alpha = [](wchar_t c) { return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z'); };
    if (!alpha(*p)) return S_FALSE;
    ++p;
    while (alpha(*p) || (*p >= L'0' && *p <= L'9') || *p == L'+' || *p == L'-' || *p == L'.') ++p;
    return (*p == L':' && p - szURL >= 2) ? S_OK : S_FALSE;
}
