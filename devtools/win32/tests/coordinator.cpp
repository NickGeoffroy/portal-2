#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "gcsdk/gcsdk.h"
#include "gcsdk/webapi_response.h"
#include "gcsdk_gcmessages.pb.h"
#include "tier0/memdbgoff.h"

using namespace GCSDK;

int main(int argc, char **argv)
{
    if (argc != 2) return 1;
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
    setvbuf(stdout, NULL, _IONBF, 0);
    CommandLine()->CreateCmdLine(argc, argv);
    CWebAPIValues *tree = CWebAPIValues::ParseJSON(
        "{/* fixture */\"name\":\"caf\\u00e9\",\"payload\":[7,-2.5,null,true,{\"key\":\"value\"}]}");
    if (!tree || !tree->IsObject()) return 2;
    CWebAPIValues *node = tree->FindChild("name");
    CUtlString label;
    if (!node) return 3;
    node->GetStringValue(label);
    if (strcmp(label.Get(), "caf\xc3\xa9")) return 4;
    CWebAPIValues *list = tree->FindChild("payload");
    if (!list || !list->IsArray()) return 5;
    node = list->GetFirstChild();
    if (!node || node->GetUInt64Value() != 7) return 6;
    node = node->GetNextChild();
    if (!node || node->GetDoubleValue() != -2.5) return 7;
    node = node->GetNextChild();
    if (!node || !node->IsNullValue()) return 8;
    node = node->GetNextChild();
    if (!node || !node->GetBoolValue()) return 9;
    node = node->GetNextChild();
    if (!node || !node->IsObject() || !node->FindChild("key") || node->GetNextChild()) return 10;
    node->FindChild("key")->GetStringValue(label);
    if (strcmp(label.Get(), "value")) return 11;
    delete tree;

    tree = CWebAPIValues::ParseJSON("{\"missing\":}");
    if (tree) { delete tree; return 12; }
    CWebAPIResponse response;
    CWebAPIValues *root = response.CreateRootValue("fixture");
    root->SetChildBoolValue("ok", true);
    root->SetChildInt32Value("count", 12);
    root->SetChildStringValue("label", "quote \" and newline\n");
    CUtlBuffer json(0, 0, CUtlBuffer::TEXT_BUFFER);
    if (!response.BEmitFormattedOutput(k_EWebAPIOutputFormat_JSON, json, 8192)) return 13;
    tree = CWebAPIValues::ParseJSON(json);
    if (!tree) return 14;
    node = tree->FindChild("fixture");
    if (!node || !node->FindChild("ok") || !node->FindChild("ok")->GetBoolValue() ||
        !node->FindChild("count") || node->FindChild("count")->GetUInt32Value() != 12 ||
        !node->FindChild("label")) return 15;
    node->FindChild("label")->GetStringValue(label);
    if (strcmp(label.Get(), "quote \" and newline\n")) return 16;
    delete tree;
    puts("GC SDK JSON nesting, types, escapes, and round trip passed");

    CMsgSOSingleObject message, decoded;
    message.set_owner(0x123456789abcdef0ULL);
    message.set_type_id(42);
    message.set_object_data("a\0b", 3);
    message.set_version(256);
    std::string bytes;
    if (!message.SerializeToString(&bytes) || !decoded.ParseFromString(bytes)) return 22;
    if (decoded.owner() != message.owner() || decoded.type_id() != 42 ||
        decoded.object_data() != std::string("a\0b", 3) || decoded.version() != 256) return 23;
    if (decoded.ParseFromArray(bytes.data(), static_cast<int>(bytes.size()) - 1)) return 24;
    const google::protobuf::Descriptor *messageDescriptor = message.GetDescriptor();
    if (!messageDescriptor || messageDescriptor->field_count() != 4 || !messageDescriptor->FindFieldByName("object_data")) return 25;
    puts("Protobuf descriptor, binary round trip and truncated message checks passed");

    for (int attempt = 0; attempt < 2; ++attempt)
    {
        HMODULE module = LoadLibraryA(argv[1]);
        if (!module) { printf("LoadLibrary error %lu\n", GetLastError()); return 17; }
        CreateInterfaceFn create = reinterpret_cast<CreateInterfaceFn>(GetProcAddress(module, "CreateInterface"));
        if (!create) return 18;
        int status = IFACE_FAILED;
        void *first = create(GAMECOORDINATOR_INTERFACE_VERSION, &status);
        if (!first || status != IFACE_OK || first != create(GAMECOORDINATOR_INTERFACE_VERSION, NULL)) return 19;
        if (create("GAMECOORDINATOR000", &status) || status != IFACE_FAILED) return 20;
        if (!FreeLibrary(module)) return 21;
    }
    printf("Coordinator DLL loaded and exposed %s twice\n", GAMECOORDINATOR_INTERFACE_VERSION);
    return 0;
}
