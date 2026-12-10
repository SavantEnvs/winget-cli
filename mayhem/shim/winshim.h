#pragma once
// Minimal Win32/WIL stand-ins so winget's portable parsers compile on Linux with their REAL pch.h.
// Only types, HRESULT codes and the WIL THROW_* macros (which throw wil::ResultException, as WIL does).
// The other headers in mayhem/shim/ are empty placeholders for Windows SDK / WIL / C++-WinRT names.
#include <cstdint>
#include <cstring>
#include <exception>
#include <stdexcept>
#include <string>
#include <limits>
typedef int32_t HRESULT; typedef uint32_t DWORD; typedef unsigned int UINT; typedef int INT; typedef int BOOL;
typedef uint32_t UINT32; typedef uint64_t UINT64; typedef wchar_t WCHAR; typedef const wchar_t* PCWSTR; typedef void* HANDLE;
struct GUID { uint32_t Data1; uint16_t Data2, Data3; uint8_t Data4[8]; };
#define S_OK ((HRESULT)0)
#define E_UNEXPECTED ((HRESULT)0x8000FFFF)
#define E_INVALIDARG ((HRESULT)0x80070057)
#define E_BOUNDS ((HRESULT)0x8000000B)
#define E_NOT_VALID_STATE ((HRESULT)0x8007139F)
#define E_NOTIMPL ((HRESULT)0x80004001)
#define E_FAIL ((HRESULT)0x80004005)
#define E_OUTOFMEMORY ((HRESULT)0x8007000E)
#define TRUE 1
#define FALSE 0
#define CP_UTF8 65001
#define CP_ACP 0
#define MB_ERR_INVALID_CHARS 8
#define ERROR_NO_UNICODE_TRANSLATION 1113
#define HRESULT_FROM_WIN32(x) ((HRESULT)(0x80070000 | ((x)&0xFFFF)))
#define SUCCEEDED(hr) ((hr)>=0)
#define FAILED(hr) ((hr)<0)
enum NORM_FORM { NormalizationC=1, NormalizationD=2, NormalizationKC=5, NormalizationKD=6 };
namespace wil {
  struct FailureInfo { HRESULT hr = 0; const wchar_t* pszMessage = nullptr; };
  struct ResultException : std::exception { HRESULT m_hr; FailureInfo m_fi; ResultException(HRESULT hr=E_FAIL):m_hr(hr){ m_fi.hr = hr; } HRESULT GetErrorCode() const {return m_hr;} const FailureInfo& GetFailureInfo() const { return m_fi; } const char* what() const noexcept override {return "wil";} };
  template<class T, class U> T safe_cast(U v){ if (v > (U)std::numeric_limits<T>::max()) throw ResultException(E_BOUNDS); return (T)v; }
}
#define THROW_HR(hr) throw wil::ResultException(hr)
#define THROW_HR_IF(hr,c) do{ if(c) throw wil::ResultException(hr);}while(0)
#define THROW_HR_IF_MSG(hr,c,...) THROW_HR_IF(hr,c)
#define THROW_HR_MSG(hr,...) THROW_HR(hr)
#define THROW_IF_FAILED(hr) do{ HRESULT _h=(hr); if(_h<0) throw wil::ResultException(_h);}while(0)
#define THROW_EXCEPTION(e) throw e
#define THROW_EXCEPTION_MSG(e,...) throw e
#define FAIL_FAST() abort()
#define FAIL_FAST_HR(hr) abort()
#define E_NOT_SET ((HRESULT)0x80070490)
#define DEFINE_ENUM_FLAG_OPERATORS(T) \
 inline constexpr T operator|(T a,T b){return (T)((int)a|(int)b);} inline constexpr T operator&(T a,T b){return (T)((int)a&(int)b);} \
 inline constexpr T operator~(T a){return (T)(~(int)a);} inline T& operator|=(T&a,T b){return a=a|b;} inline T& operator&=(T&a,T b){return a=a&b;} inline constexpr T operator^(T a,T b){return (T)((int)a^(int)b);}
#define THROW_LAST_ERROR_IF(c) do{ if(c) throw wil::ResultException(E_FAIL);}while(0)
#define LOG_CAUGHT_EXCEPTION() do{}while(0)
#define CATCH_LOG() catch(...){}
#define CATCH_RETURN() catch(...){ return E_FAIL; }
#define RETURN_IF_FAILED(hr) do{ HRESULT _h=(hr); if(_h<0) return _h;}while(0)
#define LOG_HR(hr) (hr)
#define LOG_IF_FAILED(hr) (hr)
#define IS_TEXT_UNICODE_ASCII16 1
#define IS_TEXT_UNICODE_STATISTICS 2
#define IS_TEXT_UNICODE_CONTROLS 4
#define IS_TEXT_UNICODE_REVERSE_ASCII16 0x10
#define IS_TEXT_UNICODE_REVERSE_STATISTICS 0x20
#define IS_TEXT_UNICODE_REVERSE_CONTROLS 0x40
BOOL IsTextUnicode(const void*, int, INT*);
int MultiByteToWideChar(UINT cp, DWORD flags, const char* in, int inLen, wchar_t* out, int outLen);
int WideCharToMultiByte(UINT cp, DWORD flags, const wchar_t* in, int inLen, char* out, int outLen, const char*, BOOL*);
DWORD GetLastError();
// WIL flag helpers (wil/common.h semantics).
#define WI_SetFlag(var, flag) ((var) |= (flag))
#define WI_ClearFlag(var, flag) ((var) &= ~(flag))
#define WI_SetFlagIf(var, flag, cond) do { if (cond) { WI_SetFlag(var, flag); } } while (0)
#define WI_ClearFlagIf(var, flag, cond) do { if (cond) { WI_ClearFlag(var, flag); } } while (0)
#define WI_UpdateFlag(var, flag, isOn) do { if (isOn) { WI_SetFlag(var, flag); } else { WI_ClearFlag(var, flag); } } while (0)
#define WI_IsFlagSet(val, flag) ((((val) & (flag)) == (flag)))
#define WI_IsFlagClear(val, flag) ((((val) & (flag)) == 0))
#define WI_IsAnyFlagSet(val, flags) ((((val) & (flags)) != 0))
#define WI_AreAllFlagsSet(val, flags) WI_IsFlagSet(val, flags)
typedef char CHAR;
BOOL IsCharAlphaNumericA(CHAR ch);  // shim/win32_support.cpp (Windows-1252 ANSI code page)
typedef unsigned char BYTE;
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
// Minimal wil::unique_any / unique_handle (wil/resource.h semantics: owns a value, calls close_fn on reset).
#include <utility>
namespace wil {
  template <typename T, typename CloseFnT, CloseFnT CloseFn, typename = void, T Invalid = T{}>
  class unique_any {
  public:
    unique_any() = default;
    explicit unique_any(T v) : m_v(v) {}
    unique_any(const unique_any&) = delete; unique_any& operator=(const unique_any&) = delete;
    unique_any(unique_any&& o) noexcept : m_v(o.release()) {}
    unique_any& operator=(unique_any&& o) noexcept { if (this != &o) reset(o.release()); return *this; }
    ~unique_any() { reset(); }
    void reset(T v = Invalid) { T old = m_v; m_v = v; if (old != Invalid) CloseFn(old); }
    T release() { T v = m_v; m_v = Invalid; return v; }
    T get() const { return m_v; }
    T* put() { reset(); return &m_v; }
    T* addressof() { return &m_v; }
    explicit operator bool() const { return m_v != Invalid; }
  private:
    T m_v = Invalid;
  };
  namespace details { inline void CloseHandleShim(HANDLE) {} }  // no Win32 handles are ever opened on Linux
  using unique_handle = unique_any<HANDLE, decltype(&details::CloseHandleShim), details::CloseHandleShim>;
}
// Window-message types referenced by declarations only (winget/Authentication.h).
typedef void* HWND; typedef intptr_t LRESULT; typedef uintptr_t WPARAM; typedef intptr_t LPARAM;
#define WINAPI
// <Windows.h> pulls these in transitively on MSVC; winget headers rely on it.
#include <atomic>
#include <thread>
#include <map>
#include <algorithm>
// ---- Declarations referenced by CommonCore/SharedLib public headers (types only; Windows SDK values) ----
#include <memory>
#include <mutex>
#include <shared_mutex>
typedef unsigned char byte; typedef uint32_t LCID; typedef uint32_t REGSAM; typedef long LONG;
struct HKEY__; typedef HKEY__* HKEY;
#define S_FALSE ((HRESULT)1)
#define KEY_READ 0x20019
#define KEY_ALL_ACCESS 0xF003F
#define REG_OPTION_NON_VOLATILE 0
#define REG_NONE 0
#define REG_SZ 1
#define REG_EXPAND_SZ 2
#define REG_BINARY 3
#define REG_DWORD 4
#define REG_DWORD_LITTLE_ENDIAN 4
#define REG_DWORD_BIG_ENDIAN 5
#define REG_MULTI_SZ 7
#define REG_QWORD 11
#define REG_QWORD_LITTLE_ENDIAN 11
typedef GUID KNOWNFOLDERID; typedef const GUID& REFKNOWNFOLDERID;
struct IStream; struct IAppxManifestReader; struct IAppxManifestPackageId; struct IAppxManifestTargetDeviceFamily;
struct IAppxPackageReader; struct IAppxBundleReader;
struct _CERT_CONTEXT; typedef const _CERT_CONTEXT* PCCERT_CONTEXT;
struct _CERT_CHAIN_CONTEXT; typedef const _CERT_CHAIN_CONTEXT* PCCERT_CHAIN_CONTEXT;
typedef void* HCERTSTORE; typedef void* HCERTCHAINENGINE;
#define CERT_CHAIN_REVOCATION_CHECK_CHAIN 0x20000000
HRESULT IsValidURL(void* pBC, PCWSTR szURL, DWORD dwReserved);  // shim/win32_support.cpp (urlmon)
namespace Microsoft::WRL {
  // ComPtr stand-in: holds an interface pointer (no COM objects exist on Linux; never dereferenced here).
  template <typename T> class ComPtr {
  public:
    ComPtr() = default; ComPtr(std::nullptr_t) {}
    T* Get() const { return m_p; } T** GetAddressOf() { return &m_p; } T* operator->() const { return m_p; }
    explicit operator bool() const { return m_p != nullptr; }
  private:
    T* m_p = nullptr;
  };
}
namespace wil {
  namespace details { inline void NoopClose(void*) {} }
  using unique_hcertstore = unique_any<HCERTSTORE, decltype(&details::NoopClose), details::NoopClose>;
  using unique_cert_context = std::unique_ptr<const _CERT_CONTEXT, void(*)(const _CERT_CONTEXT*)>;
  using unique_cert_chain_context = std::unique_ptr<const _CERT_CHAIN_CONTEXT, void(*)(const _CERT_CHAIN_CONTEXT*)>;
  using shared_cert_context = std::shared_ptr<const _CERT_CONTEXT>;
  using shared_hkey = std::shared_ptr<HKEY__>;
  using unique_hkey = std::unique_ptr<HKEY__, void(*)(HKEY__*)>;
  class srwlock {
  public:
    std::unique_lock<std::shared_mutex> lock_exclusive() { return std::unique_lock<std::shared_mutex>(m_m); }
    std::shared_lock<std::shared_mutex> lock_shared() { return std::shared_lock<std::shared_mutex>(m_m); }
  private:
    std::shared_mutex m_m;
  };
}
#define ERROR_SUCCESS 0L
#define ERROR_INVALID_PARAMETER 87L
#define ERROR_DISK_FULL 112L
#define ERROR_NOT_SUPPORTED 50L
#define ERROR_DIRECTORY_NOT_SUPPORTED 336L
#define ERROR_INSTALL_USEREXIT 1602L
#define ERROR_INSTALL_ALREADY_RUNNING 1618L
#define ERROR_INSTALL_PACKAGE_REJECTED 1625L
#define ERROR_INSTALL_TRANSFORM_REJECTED 1644L
#define ERROR_INSTALL_REMOTE_DISALLOWED 1640L
#define ERROR_INSTALL_SERVICE_FAILURE 1601L
#define ERROR_INSTALL_PLATFORM_UNSUPPORTED 1633L
#define ERROR_INSTALL_LANGUAGE_UNSUPPORTED 1623L
#define ERROR_INSTALL_REJECTED 1654L
#define ERROR_INVALID_COMMAND_LINE 1639L
#define ERROR_INVALID_TABLE 1628L
#define ERROR_INVALID_PATCH_XML 1650L
#define ERROR_PATCH_PACKAGE_REJECTED 1643L
#define ERROR_PATCH_REMOVAL_DISALLOWED 1649L
#define ERROR_PRODUCT_VERSION 1638L
#define ERROR_SUCCESS_REBOOT_INITIATED 1641L
#define ERROR_SUCCESS_REBOOT_REQUIRED 3010L
#define ERROR_INSTALL_OUT_OF_DISK_SPACE 15604L
#define ERROR_INSTALL_CANCEL 15608L
#define ERROR_PACKAGE_ALREADY_EXISTS 15611L
#define ERROR_INSTALL_PACKAGE_DOWNGRADE 15622L
#define ERROR_DEPLOYMENT_BLOCKED_BY_POLICY 15617L
#define ERROR_INSTALL_POLICY_FAILURE 15615L
#define ERROR_PACKAGES_IN_USE 15618L
#define ERROR_INSTALL_WRONG_PROCESSOR_ARCHITECTURE 15620L
#define ERROR_PACKAGE_NOT_SUPPORTED_ON_FILESYSTEM 15635L
#define ERROR_DEPLOYMENT_OPTION_NOT_SUPPORTED 15645L
#define ERROR_PACKAGE_LACKS_CAPABILITY_TO_DEPLOY_ON_HOST 15662L
#define ERROR_INSTALL_PREREQUISITE_FAILED 15613L
#define ERROR_INSTALL_RESOLVE_DEPENDENCY_FAILED 15603L
#define ERROR_INSTALL_OPTIONAL_PACKAGE_REQUIRES_MAIN_PACKAGE 15634L
