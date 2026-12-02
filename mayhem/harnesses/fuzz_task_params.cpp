// AsstAppendTask(handle, type, params) + AsstSetTaskParams(handle, id, params): the task-params JSON
// every front end sends, for every task type MaaCore accepts (Assistant::append_task → json::parse →
// <Task>::set_params). Input: first byte selects the task type, the rest is the params string.
#include "maa_common.h"

static const char* const kTypes[] = {
    "Fight",       "StartUp",     "CloseDown",        "Award",         "Mall",        "Infrast",
    "OperProgress", "Recruit",    "Roguelike",        "Copilot",       "SSSCopilot",  "ParadoxCopilot",
    "SingleStep",  "VideoRecognition", "Depot",       "OperBox",       "Reclamation", "StrongholdProtocol",
    "SwitchTheme", "Custom",
};

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
    maa_init();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    if (size < 1) {
        return -1;
    }
    const char* type = kTypes[data[0] % (sizeof(kTypes) / sizeof(kTypes[0]))];
    std::string params(reinterpret_cast<const char*>(data + 1), size - 1); // C API takes a C string
    AsstTaskId id = AsstAppendTask(g_maa, type, params.c_str());
    if (id > 0) {
        AsstSetTaskParams(g_maa, id, params.c_str());
    }
    AsstStop(g_maa);
    return 0;
}
