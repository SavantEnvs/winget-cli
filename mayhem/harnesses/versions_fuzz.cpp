// libFuzzer harness for winget's version parsing and ordering (src/AppInstallerSharedLib/Versions.cpp).
// Version strings come from untrusted manifests / REST sources (PackageVersion, MinimumOSVersion,
// dependency MinimumVersion, ARP DisplayVersion ranges) and are compared to pick what to install.
// Input: two version strings separated by the first NUL byte (the second may be empty).
#include <cstdint>
#include <cstddef>
#include <string>
#include "pch.h"
#include "Public/AppInstallerVersions.h"

using namespace AppInstaller::Utility;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    std::string all(reinterpret_cast<const char*>(data), size);
    size_t nul = all.find('\0');
    std::string s1 = all.substr(0, nul);
    std::string s2 = nul == std::string::npos ? std::string{} : all.substr(nul + 1);

    try
    {
        Version a(s1), b(s2);
        volatile bool r = (a < b) ^ (a == b) ^ (a >= b) ^ a.IsLatest() ^ a.IsUnknown() ^ a.IsApproximate();
        (void)r;
        for (size_t i = 0; i < 6; ++i) (void)a.PartAt(i);
        if (a.IsApproximate()) (void)a.GetBaseVersion();
        if (!a.IsApproximate() && !b.IsApproximate())
        {
            VersionRange range(a <= b ? a : b, a <= b ? b : a);
            (void)range.ContainsVersion(Version(s1 + s2));
            (void)range.IsSameAsSingleVersion(a);
        }
    }
    catch (...) {}

    try { UInt64Version u(s1); (void)u.Major(); (void)u.Revision(); } catch (...) {}
    try { SemanticVersion sv(s1), sv2(s2); (void)(sv < sv2); (void)sv.PrereleaseVersion(); } catch (...) {}
    try { RawVersion rv(s1); (void)rv.GetParts().size(); } catch (...) {}
    try { GatedVersion g(s2); (void)g.IsValidVersion(Version(s1)); } catch (...) {}
    return 0;
}
