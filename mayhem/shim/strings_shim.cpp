// Linux stand-ins for the few AppInstaller::Utility string helpers that Versions.cpp calls.
// The real definitions live in src/AppInstallerSharedLib/AppInstallerStrings.cpp, which cannot be
// compiled on Linux (Win32 CompareStringEx/MultiByteToWideChar, ICU through <icu.h> with a 16-bit
// wchar_t). The bodies below are copied from that file; FoldCase uses the same ICU call
// (ucasemap_utf8FoldCase) through Debian's libicu.
#include "pch.h"
#include "Public/AppInstallerStrings.h"
#include <unicode/ucasemap.h>

namespace AppInstaller::Utility
{
    using namespace std::string_view_literals;
    namespace
    {
        constexpr std::string_view s_SpaceChars = " \f\n\r\t\v"sv;  // AICLI_SPACE_CHARS

        template <typename StringType>
        StringType& TrimTemplate(StringType& input, std::basic_string_view<typename StringType::value_type> spaceChars)
        {
            if (!input.empty())
            {
                size_t begin = input.find_first_not_of(spaceChars);
                size_t end = input.find_last_not_of(spaceChars);

                if (begin == StringType::npos || end == StringType::npos)
                {
                    input = {};
                }
                else if (begin != 0 || end != input.length() - 1)
                {
                    input = input.substr(begin, (end - begin) + 1);
                }
            }
            return input;
        }
    }

    std::string& Trim(std::string& str) { return TrimTemplate(str, s_SpaceChars); }
    std::string Trim(const std::string& str) { std::string r = str; Trim(r); return r; }
    std::string Trim(std::string&& str) { std::string r = std::move(str); Trim(r); return r; }
    std::string_view& Trim(std::string_view& str) { return TrimTemplate(str, s_SpaceChars); }
    std::string_view Trim(std::string_view&& str) { std::string_view r = str; Trim(r); return r; }

    std::string ToLower(std::string_view in)
    {
        std::string result(in);
        std::transform(result.begin(), result.end(), result.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return result;
    }

    bool CaseInsensitiveEquals(std::string_view a, std::string_view b)
    {
        return ToLower(a) == ToLower(b);
    }

    bool CaseInsensitiveStartsWith(std::string_view a, std::string_view b)
    {
        return a.length() >= b.length() && CaseInsensitiveEquals(a.substr(0, b.length()), b);
    }

    std::vector<std::string> Split(const std::string& input, char separator, bool trim)
    {
        std::vector<std::string> result;
        size_t startIndex = 0;
        size_t endIndex = 0;

        while ((endIndex = input.find(separator, startIndex)) != std::string::npos)
        {
            std::string substring = input.substr(startIndex, endIndex - startIndex);
            if (trim)
            {
                Utility::Trim(substring);
            }
            result.emplace_back(std::move(substring));
            startIndex = endIndex + 1;
        }

        result.emplace_back(trim ? Utility::Trim(input.substr(startIndex)) : input.substr(startIndex));
        return result;
    }

    std::string FoldCase(std::string_view input)
    {
        if (input.empty())
        {
            return {};
        }

        UErrorCode errorCode = U_ZERO_ERROR;
        std::unique_ptr<UCaseMap, decltype(&ucasemap_close)> caseMap(ucasemap_open(nullptr, U_FOLD_CASE_DEFAULT, &errorCode), &ucasemap_close);
        THROW_HR_IF(E_UNEXPECTED, U_FAILURE(errorCode));

        int32_t cch = ucasemap_utf8FoldCase(caseMap.get(), nullptr, 0, input.data(), static_cast<int32_t>(input.size()), &errorCode);
        THROW_HR_IF(E_UNEXPECTED, errorCode != U_BUFFER_OVERFLOW_ERROR);

        errorCode = U_ZERO_ERROR;
        std::string result(cch, '\0');
        cch = ucasemap_utf8FoldCase(caseMap.get(), &result[0], cch, input.data(), static_cast<int32_t>(input.size()), &errorCode);
        THROW_HR_IF(E_UNEXPECTED, U_FAILURE(errorCode));
        result.resize(cch);
        return result;
    }

    bool ICUCaseInsensitiveEquals(std::string_view a, std::string_view b)
    {
        return FoldCase(a) == FoldCase(b);
    }

    std::string Join(std::string_view separator, const std::vector<std::string>& vector)
    {
        if (vector.empty())
        {
            return {};
        }
        std::ostringstream ssJoin;
        ssJoin << vector[0];
        for (size_t i = 1; i < vector.size(); ++i)
        {
            ssJoin << separator << vector[i];
        }
        return ssJoin.str();
    }
}
