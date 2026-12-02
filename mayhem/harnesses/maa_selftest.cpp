// Known-answer checks of MaaCore's public C API against the shipped resources, for mayhem/test.sh.
// Prints one "PASS <name>" / "FAIL <name>" line per check and "SUMMARY <passed> <failed>".
#include "maa_common.h"

#include <vector>

static int passed = 0, failed = 0;

static void check(const char* name, bool ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", name);
    (ok ? passed : failed)++;
}

int main(int argc, char** argv)
{
    if (argc > 1) {
        setenv("MAA_RESOURCE_ROOT", argv[1], 1);
    }
    maa_init();
    std::string root = getenv("MAA_RESOURCE_ROOT") ? getenv("MAA_RESOURCE_ROOT") : maa_exe_dir();
    std::string res = root + "/resource";

    const char* ver = AsstGetVersion();
    check("version_nonempty", ver && *ver);

    int ok_tasks = 0;
    AsstTaskId id = AsstAppendTask(g_maa, "Copilot",
                                   ("{\"filename\":" + maa_json_str(res + "/copilot/OF-1_credit_fight.json") + "}").c_str());
    check("copilot_valid_file_accepted", id > 0);
    ok_tasks += id > 0;

    check("copilot_missing_file_rejected",
          AsstAppendTask(g_maa, "Copilot", "{\"filename\":\"/nonexistent/maa-copilot.json\"}") == 0);
    check("copilot_without_filename_rejected", AsstAppendTask(g_maa, "Copilot", "{}") == 0);
    check("unknown_task_type_rejected", AsstAppendTask(g_maa, "NoSuchTaskType", "{}") == 0);
    check("malformed_params_json_rejected", AsstAppendTask(g_maa, "Fight", "{\"stage\":") == 0);

    id = AsstAppendTask(g_maa, "Fight", "{\"stage\":\"1-7\",\"medicine\":0}");
    check("fight_task_accepted", id > 0);
    ok_tasks += id > 0;
    check("set_task_params_on_existing_task", id > 0 && AsstSetTaskParams(g_maa, id, "{\"stage\":\"CE-6\"}"));
    check("set_task_params_on_unknown_id_rejected", !AsstSetTaskParams(g_maa, 999999, "{}"));

    std::string infra = "{\"mode\":10000,\"facility\":[\"Mfg\",\"Trade\",\"Dorm\"],\"filename\":" +
                        maa_json_str(res + "/custom_infrast/153_layout_3_times_a_day.json") + ",\"plan_index\":1}";
    id = AsstAppendTask(g_maa, "Infrast", infra.c_str());
    check("infrast_custom_plan_accepted", id > 0);
    ok_tasks += id > 0;
    check("infrast_custom_without_filename_rejected",
          AsstAppendTask(g_maa, "Infrast", "{\"mode\":10000,\"facility\":[\"Mfg\"]}") == 0);

    id = AsstAppendTask(
        g_maa, "SSSCopilot",
        ("{\"filename\":" +
         maa_json_str(res + "/copilot/荒废灯塔_Abandoned_Lighthouse/SSS_AbandonedLighthouse_SkadiAlterEyjaAlter.json") + "}")
            .c_str());
    check("sss_copilot_valid_file_accepted", id > 0);
    ok_tasks += id > 0;

    std::vector<AsstTaskId> ids(64);
    AsstSize n = AsstGetTasksList(g_maa, ids.data(), ids.size());
    check("tasks_list_counts_accepted_tasks", n == static_cast<AsstSize>(ok_tasks));
    AsstStop(g_maa);
    // After AsstStop the list is empty; AsstGetTasksList is not called on an empty list here because it
    // memcpy()s from a null vector data() pointer then (UBSan nonnull-attribute, AsstCaller.cpp).
    id = AsstAppendTask(g_maa, "Fight", "{\"stage\":\"1-7\"}");
    check("stop_clears_tasks", id > 0 && AsstGetTasksList(g_maa, ids.data(), ids.size()) == 1);

    printf("SUMMARY %d %d\n", passed, failed);
    fflush(stdout);
    _exit(failed ? 1 : 0);
}
