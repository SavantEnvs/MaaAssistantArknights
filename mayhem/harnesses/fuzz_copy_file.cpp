// File-format targets: a user-supplied / community-shared JSON file named by a task's params.
//   MAA_FUZZ_COPILOT     AsstAppendTask("Copilot",    {"filename": f})  copilot (作业) file: CopilotConfig
//   MAA_FUZZ_SSS         AsstAppendTask("SSSCopilot", {"filename": f})  SSS copilot file:   SSSCopilotConfig
//   MAA_FUZZ_INFRAST     AsstAppendTask("Infrast", {"mode":10000 (custom), "filename": f, ...})
//                        custom infrast plan: InfrastTask::parse_and_set_custom_config
//   MAA_FUZZ_OPERBOX     AsstAppendTask("Copilot", {"filename": <fixed valid copilot>,
//                                                   "operbox_data_path": f})
//                        operator-box export (the GUI's 干员识别 result): OperBoxDataConfig::parse,
//                        then OperBoxDataConfig::precheck matches it against the copilot's groups.
#include "maa_common.h"

#if defined(MAA_FUZZ_OPERBOX)
// A fixed, valid copilot file whose groups and opers carry requirements, so precheck has something
// to match the fuzzed operator box against. Written once; CopilotTask re-loads it on every input.
static const char kOperboxCopilot[] = R"({
  "minimum_required": "v4.0.0",
  "stage_name": "OF-1",
  "doc": { "title": "operbox fuzz copilot" },
  "actions": [ { "type": "Deploy", "name": "pioneers", "location": [5, 3], "direction": "Right" } ],
  "opers": [
    { "name": "能天使", "skill": 3, "requirements": { "elite": 2, "level": 60, "skill_level": 10, "module": 1 } },
    { "name": "银灰", "skill": 2, "requirements": { "elite": 2, "level": 1, "skill_level": 7 } },
    { "name": "闪灵", "skill": 1 }
  ],
  "groups": [
    { "name": "pioneers", "opers": [
      { "name": "推进之王", "skill": 2, "requirements": { "elite": 2, "level": 40, "skill_level": 7 } },
      { "name": "风笛", "skill": 2, "requirements": { "elite": 2, "module": 2 } },
      { "name": "德克萨斯", "skill": 2 },
      { "name": "芬" }, { "name": "香草" }
    ] },
    { "name": "casters", "opers": [ { "name": "艾雅法拉", "skill": 3, "requirements": { "elite": 2 } } ] }
  ]
})";
static std::string g_copilot;
#endif

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
    maa_init();
#if defined(MAA_FUZZ_OPERBOX)
    g_copilot = maa_json_str(maa_write_input(
        "copilot.json",
        reinterpret_cast<const uint8_t*>(kOperboxCopilot),
        sizeof(kOperboxCopilot) - 1));
#endif
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    std::string f = maa_json_str(maa_write_input("input.json", data, size));
#if defined(MAA_FUZZ_COPILOT)
    AsstAppendTask(g_maa, "Copilot", ("{\"filename\":" + f + "}").c_str());
#elif defined(MAA_FUZZ_SSS)
    AsstAppendTask(g_maa, "SSSCopilot", ("{\"filename\":" + f + "}").c_str());
#elif defined(MAA_FUZZ_INFRAST)
    AsstAppendTask(
        g_maa,
        "Infrast",
        ("{\"mode\":10000,\"facility\":[\"Mfg\",\"Trade\",\"Power\",\"Control\",\"Reception\",\"Office\",\"Dorm\"],"
         "\"drones\":\"Money\",\"filename\":" +
         f + ",\"plan_index\":0}")
            .c_str());
#elif defined(MAA_FUZZ_OPERBOX)
    AsstAppendTask(g_maa, "Copilot", ("{\"filename\":" + g_copilot + ",\"operbox_data_path\":" + f + "}").c_str());
#else
#error "define one of MAA_FUZZ_COPILOT / MAA_FUZZ_SSS / MAA_FUZZ_INFRAST / MAA_FUZZ_OPERBOX"
#endif
    AsstStop(g_maa);
    return 0;
}
