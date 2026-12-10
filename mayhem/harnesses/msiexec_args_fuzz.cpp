// libFuzzer harness: AppInstaller::Msi::ParseMSIArguments (src/AppInstallerCommonCore/MsiExecArguments.cpp),
// which winget runs on the manifest's InstallerSwitches / user --override for MSI installers.
#include "pch.h"
#include "winget/MsiExecArguments.h"
#include <cstddef>
#include <cstdint>
#include <string_view>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    std::string_view input(reinterpret_cast<const char*>(data), size);
    try
    {
        auto args = AppInstaller::Msi::ParseMSIArguments(input);
        volatile size_t sink = args.Properties.size();
        if (args.LogFile) sink += args.LogFile->size();
        sink += static_cast<size_t>(args.LogMode) + static_cast<size_t>(args.LogAttributes) + static_cast<size_t>(args.UILevel);
        (void)sink;
    }
    catch (const wil::ResultException&) {}
    return 0;
}
