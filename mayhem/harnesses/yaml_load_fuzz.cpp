// libFuzzer harness for AppInstaller::YAML::Load / LoadDocument (winget-cli).
#include <pch.h>
#include "winget/Yaml.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

using AppInstaller::YAML::Node;

namespace
{
    // Exercise the accessors of one node; library exceptions for bad input are expected.
    void Touch(const Node& node)
    {
        (void)node.IsDefined(); (void)node.IsNull(); (void)node.GetType(); (void)node.GetTagType();
        (void)node.size(); (void)node.Mark();
        if (node.IsScalar())
        {
            try { (void)node.as<std::string>(); } catch (...) {}
            try { (void)node.try_as<int64_t>(); } catch (...) {}
            try { (void)node.try_as<int>(); } catch (...) {}
            try { (void)node.try_as<bool>(); } catch (...) {}
            try { (void)node.try_as<std::wstring>(); } catch (...) {}
            try { (void)node.as<int64_t>(); } catch (...) {}
            try { (void)node.as<bool>(); } catch (...) {}
            try { (void)node.as<std::wstring>(); } catch (...) {}
        }
    }

    void Walk(const Node& root)
    {
        // Iterative walk with a node budget, so the harness itself never overflows the stack.
        std::vector<const Node*> stack{ &root };
        size_t budget = 100000;
        while (!stack.empty() && budget--)
        {
            const Node* n = stack.back();
            stack.pop_back();
            Touch(*n);
            if (n->IsSequence())
            {
                const auto& seq = n->Sequence();
                for (size_t i = 0; i < seq.size(); ++i)
                {
                    const Node& child = (*n)[i];
                    stack.push_back(&child);
                }
            }
            else if (n->IsMap())
            {
                for (const auto& kv : n->Mapping())
                {
                    Touch(kv.first);
                    stack.push_back(&kv.second);
                    if (kv.first.IsScalar())
                    {
                        try
                        {
                            std::string key = kv.first.as<std::string>();
                            (void)(*n)[key].IsDefined();
                            (void)n->GetChildNode(key).IsDefined();
                        }
                        catch (...) {}
                    }
                }
                try { (void)(*n)["PackageIdentifier"]; } catch (...) {}
            }
        }
    }
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    std::string_view input(reinterpret_cast<const char*>(data), size);
    try
    {
        Node root = AppInstaller::YAML::Load(input);
        Walk(root);
    }
    catch (...) {}

    try
    {
        AppInstaller::YAML::Document doc = AppInstaller::YAML::LoadDocument(input);
        (void)doc.GetSchemaHeader().SchemaHeader.size();
        Node root = std::move(doc).GetRoot();
        (void)root.size();
    }
    catch (...) {}
    return 0;
}
