// Known-answer tests for ParseMSIArguments, ported from src/AppInstallerCLITests/MsiExecArguments.cpp.
#include "pch.h"
#include "winget/MsiExecArguments.h"
#include "AppInstallerErrors.h"
#include <cstdio>
#include <functional>

using namespace std::string_view_literals;
using namespace AppInstaller;
static int g_fail = 0;
static void Check(const char* name, bool ok) { std::printf("%s %s\n", ok ? "PASS" : "FAIL", name); if (!ok) ++g_fail; }
static void CheckThrows(const char* name, std::string_view in)
{
    bool ok = false;
    try { Msi::ParseMSIArguments(in); } catch (const wil::ResultException& e) { ok = e.GetErrorCode() == APPINSTALLER_CLI_ERROR_INVALID_MSIEXEC_ARGUMENT; }
    Check(name, ok);
}
template <class F> static void Run(const char* name, F f) { try { Check(name, f()); } catch (...) { Check(name, false); } }

int main()
{
    Run("empty", [] { auto a = Msi::ParseMSIArguments("  "sv); return !a.LogFile && a.UILevel == INSTALLUILEVEL_DEFAULT && a.Properties.empty(); });
    Run("qn", [] { auto a = Msi::ParseMSIArguments("/qn"sv); return a.UILevel == (INSTALLUILEVEL_NONE | INSTALLUILEVEL_UACONLY); });
    Run("qb+", [] { auto a = Msi::ParseMSIArguments("/qb+"sv); return a.UILevel == (INSTALLUILEVEL_BASIC | INSTALLUILEVEL_ENDDIALOG); });
    Run("qr", [] { auto a = Msi::ParseMSIArguments("/qr"sv); return a.UILevel == INSTALLUILEVEL_REDUCED; });
    CheckThrows("qr-_throws", "/qr-"sv);
    CheckThrows("q_arg_throws", "/q arg"sv);
    Run("l_default", [] { auto a = Msi::ParseMSIArguments("/l file.txt"sv); return a.LogMode == Msi::DefaultLogMode && a.LogAttributes == 0 && a.LogFile == L"file.txt"sv; });
    Run("le", [] { auto a = Msi::ParseMSIArguments("/le errors.txt"sv); return a.LogMode == INSTALLLOGMODE_ERROR && a.LogFile == L"errors.txt"sv; });
    Run("l_quoted", [] { auto a = Msi::ParseMSIArguments("/l\"i\" \"quoted path.txt\""sv); return a.LogMode == INSTALLLOGMODE_INFO && a.LogFile == L"quoted path.txt"sv; });
    Run("liwpx+!", [] { auto a = Msi::ParseMSIArguments("/liwpx+! log.txt"sv);
        return a.LogMode == (INSTALLLOGMODE_INFO | INSTALLLOGMODE_WARNING | INSTALLLOGMODE_PROPERTYDUMP | INSTALLLOGMODE_EXTRADEBUG) &&
               a.LogAttributes == (INSTALLLOGATTRIBUTES_FLUSHEACHLINE | INSTALLLOGATTRIBUTES_APPEND) && a.LogFile == L"log.txt"sv; });
    Run("l*", [] { auto a = Msi::ParseMSIArguments("/l* all.txt"sv); return a.LogMode == Msi::AllLogMode && a.LogFile == L"all.txt"sv; });
    CheckThrows("l_nofile_throws", "/l"sv);
    CheckThrows("lz_throws", "/lz log.txt"sv);
    Run("property", [] { return Msi::ParseMSIArguments("PROPERTY=value"sv).Properties == L" PROPERTY=value"sv; });
    Run("property_empty", [] { return Msi::ParseMSIArguments("EMPTY="sv).Properties == L" EMPTY="sv; });
    Run("property_quoted", [] { return Msi::ParseMSIArguments("PROPERTY=\"quoted value\""sv).Properties == L" PROPERTY=\"quoted value\""sv; });
    Run("property_escaped", [] { return Msi::ParseMSIArguments("PROPERTY=\"escaped \"\" quotes\""sv).Properties == L" PROPERTY=\"escaped \"\" quotes\""sv; });
    Run("two_properties", [] { return Msi::ParseMSIArguments("PROPERTY1=value1       PROPERTY2=value2"sv).Properties == L" PROPERTY1=value1 PROPERTY2=value2"sv; });
    CheckThrows("noseparator_throws", "NOSEPARATOR"sv);
    CheckThrows("notaproperty_throws", "$NOTAPROPERTY=value"sv);
    CheckThrows("unquoted_space_throws", "PROPERTY=not quoted"sv);
    CheckThrows("mismatched_quote_throws", "PROPERTY=\"mismatched quote"sv);
    Run("last_log_wins", [] { auto a = Msi::ParseMSIArguments("/li first.txt /le second.txt"sv); return a.LogMode == INSTALLLOGMODE_ERROR && a.LogFile == L"second.txt"sv; });
    std::printf("%s\n", g_fail ? "SELFTEST FAILED" : "ALL PASS");
    return g_fail ? 1 : 0;
}
