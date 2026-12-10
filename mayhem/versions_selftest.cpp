// Known-answer tests for winget version ordering, ported from upstream's Catch2 cases in
// src/AppInstallerCLITests/Versions.cpp (VersionCompare, VersionLatest, VersionUnknown, parts parsing).
// Prints one "PASS"/"FAIL" line per case; mayhem/test.sh counts them.
#include <cstdio>
#include <string>
#include "pch.h"
#include "Public/AppInstallerVersions.h"

using namespace AppInstaller::Utility;
static int passed, failed;

static void report(bool ok, const char* what, const std::string& a, const std::string& b)
{
    std::printf("%s %s [%s] [%s]\n", ok ? "PASS" : "FAIL", what, a.c_str(), b.c_str());
    (ok ? passed : failed)++;
}

static void LessThan(const std::string& a, const std::string& b)
{
    Version vA(a), vB(b);
    report(vA < vB && !(vB < vA) && vA <= vB && !(vB <= vA) && vB > vA && vA != vB, "less", a, b);
}

static void Equal(const std::string& a, const std::string& b)
{
    Version vA(a), vB(b);
    report(vA == vB && !(vA < vB) && !(vB < vA) && vA <= vB && vA >= vB, "equal", a, b);
}

int main()
{
    LessThan("1", "2");
    LessThan("1.0.0", "2.0.0");
    LessThan("0.0.1-beta", "0.0.2-alpha");
    LessThan("13.9.8", "14.1");
    LessThan("1-rc", "1");
    LessThan("1.0.0-rc", "1");
    LessThan("22.0.0-rc.1", "22.0.0.1-rc");
    LessThan("22.0.0-rc.1.2", "22.0.0-rc.2");
    Equal("1.0", "1.0.0");
    Equal("1.2.003.4", "1.2.3.4");
    Equal("01.02.03.04", "1.2.3.4");
    Equal("1.0", "1. 0");
    Equal("1.0", "Version 1.0");
    LessThan("v0.0.1", "v0.0.2");
    LessThan("1.a2", "1.b1");
    LessThan("1.0", "latest");
    Equal("latest", "LATEST");
    LessThan("unknown", "1.0");
    Equal("< 1.0", "< 1.0.0");

    Version parts("1.2.3.4-alpha");
    report(parts.GetParts().size() == 4 && parts.PartAt(3).Integer == 4 && parts.PartAt(3).Other == "-alpha", "parts", "1.2.3.4-alpha", "");
    UInt64Version u("1.2.3.4");
    report(u.Major() == 1 && u.Minor() == 2 && u.Build() == 3 && u.Revision() == 4, "uint64", "1.2.3.4", "");

    std::printf("versions_selftest: %d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
