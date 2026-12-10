// Known-answer test for AppInstaller::YAML::Load on Linux (shim build).
#include <pch.h>
#include "winget/Yaml.h"

#include <cstdio>
#include <string>
#include <string_view>

using AppInstaller::YAML::Node;
static int g_fail = 0;

#define CHECK(name, expr) do { bool ok_ = false; try { ok_ = (expr); } catch (const std::exception& e) { std::printf("  exception: %s\n", e.what()); } \
    std::printf("%s %s\n", ok_ ? "PASS" : "FAIL", name); if (!ok_) ++g_fail; } while (0)

int main()
{
    CHECK("mapping_scalar", ([] {
        Node n = AppInstaller::YAML::Load(std::string_view("PackageIdentifier: Foo.Bar\nPackageVersion: 1.2.3\n"));
        return n.IsMap() && n.size() == 2 && n["PackageIdentifier"].as<std::string>() == "Foo.Bar" &&
            n.GetChildNode("packageversion").as<std::string>() == "1.2.3";
    })());

    CHECK("sequence_len_int_bool", ([] {
        Node n = AppInstaller::YAML::Load(std::string_view("list: [1, 2, 3]\nflag: true\nnum: 42\n"));
        return n["list"].IsSequence() && n["list"].size() == 3 && n["list"][2].as<int>() == 3 &&
            n["flag"].as<bool>() && n["num"].as<int64_t>() == 42;
    })());

    CHECK("alias", ([] {
        Node n = AppInstaller::YAML::Load(std::string_view("a: &x hello\nb: *x\n"));
        return n["b"].as<std::string>() == "hello";
    })());

    CHECK("utf16le_bom", ([] {
        std::string s("\xFF\xFE", 2);
        const char16_t* text = u"key: valu\u00e9\n";
        for (const char16_t* p = text; *p; ++p) { s.push_back(static_cast<char>(*p & 0xFF)); s.push_back(static_cast<char>(*p >> 8)); }
        Node n = AppInstaller::YAML::Load(std::string_view(s));
        return n["key"].as<std::string>() == "valu\xC3\xA9";
    })());

    CHECK("utf8_bom_and_wstring", ([] {
        Node n = AppInstaller::YAML::Load(std::string_view("\xEF\xBB\xBFname: \xE2\x82\xAC\n"));
        return n["name"].as<std::string>() == "\xE2\x82\xAC" && n["name"].as<std::wstring>() == std::wstring(1, L'\x20AC');
    })());

    CHECK("cp1252_fallback", ([] {
        // 0x80 is not valid UTF-8 -> treated as Windows-1252 euro sign.
        Node n = AppInstaller::YAML::Load(std::string_view("price: 5\x80\n"));
        return n["price"].as<std::string>() == "5\xE2\x82\xAC";
    })());

    CHECK("schema_header", ([] {
        auto d = AppInstaller::YAML::LoadDocument(std::string_view("# yaml-language-server: $schema=https://x/y.json\nk: v\n"));
        return d.GetSchemaHeader().SchemaHeader.find("$schema=https://x/y.json") != std::string::npos;
    })());

    CHECK("bad_input_throws", ([] {
        try { AppInstaller::YAML::Load(std::string_view("a: [1, 2\n")); } catch (const AppInstaller::YAML::Exception&) { return true; }
        return false;
    })());

    CHECK("control_char_rejected", ([] {
        try { AppInstaller::YAML::Load(std::string_view("a: \"x\\x01\"\n")); } catch (const AppInstaller::YAML::Exception&) { return true; }
        return false;
    })());

    return g_fail ? 1 : 0;
}
