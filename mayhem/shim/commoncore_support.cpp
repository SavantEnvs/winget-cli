// AppInstaller::Utility helpers that the CommonCore sources fuzzed here (MsiExecArguments.cpp)
// call. Their real definitions are in src/AppInstallerSharedLib/AppInstallerStrings.cpp, which does not compile
// on Linux (CompareStringEx, ICU via <icu.h> with 16-bit wchar_t). Bodies below are copied from that file.
#include "pch.h"
#include "Public/AppInstallerStrings.h"

namespace AppInstaller::Utility
{
    using namespace std::string_view_literals;
    namespace
    {
        constexpr std::string_view s_SpaceChars = " \f\n\r\t\v"sv;    // AICLI_SPACE_CHARS
        constexpr std::wstring_view s_WideSpaceChars = L" \f\n\r\t\v"sv;
    }

    bool IsEmptyOrWhitespace(std::string_view str)
    {
        if (str.empty())
        {
            return true;
        }

        return str.find_last_not_of(s_SpaceChars) == std::string_view::npos;
    }

    bool IsEmptyOrWhitespace(std::wstring_view str)
    {
        if (str.empty())
        {
            return true;
        }

        return str.find_last_not_of(s_WideSpaceChars) == std::wstring_view::npos;
    }
}
