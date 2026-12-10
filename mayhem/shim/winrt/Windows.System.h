#pragma once
// C++/WinRT Windows.System stand-in: only the ProcessorArchitecture enum (Windows SDK values).
#include <cstdint>
namespace winrt::Windows::System
{
    enum class ProcessorArchitecture : int32_t { X86 = 0, Arm = 5, X64 = 9, Neutral = 11, Arm64 = 12, X86OnArm64 = 14, Unknown = 65535 };
}
namespace winrt::Windows::ApplicationModel { struct PackageVersion { uint16_t Major, Minor, Build, Revision; }; }
