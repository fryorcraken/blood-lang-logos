// Times a module's calls through the module C ABI, with a stand-in for the Logos protocol that
// answers `modules_state.list_modules` from memory. Link it with either module's static
// library, and for Blood with sdk/shim/logos_blood_shim.cpp:
//   clang++ -std=c++17 -O2 -I<logos-protocol>/cpp bench.cpp librust_census.a -lpthread -ldl -lm
#include "logos_module_impl.h"
#include "logos_protocol.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static std::string listing;

static void make_listing(int modules)
{
    listing = "{\"modules\":[";
    for (int i = 0; i < modules; i++) {
        const std::string n = std::to_string(i);
        listing += std::string(i ? "," : "") + "{\"module\":\"module_" + n + "\",\"state\":\"ready\",\"path\":\"/modules/" +
                   n + "/plugin.so\",\"type\":\"core\",\"version\":\"1.0.0\",\"dependencies\":[" +
                   (i ? "\"module_" + std::to_string(i / 2) + "\"" : "") +
                   "],\"dependents\":[],\"loadedAt\":1798689861,\"seq\":" + n + "}";
    }
    listing += "],\"partial\":false,\"seq\":9}";
}

extern "C" {
lp_client* lp_client_create(const char*, const char*, const char*, const char*) { return (lp_client*)&listing; }
void lp_client_destroy(lp_client*) {}
int lp_invoke(lp_client*, const char*, const char*, int, char** out, char** err)
{
    *out = strdup(listing.c_str());
    if (err) *err = nullptr;
    return LP_OK;
}
int lp_invoke_async(lp_client*, const char*, const char*, int, lp_result_cb, void*) { return -1; }
lp_subscription* lp_subscribe(lp_client*, const char*, lp_event_cb, void*) { return (lp_subscription*)&listing; }
void lp_unsubscribe(lp_subscription*) {}
int lp_client_set_subscription_status_cb(lp_client*, lp_subscription_status_cb, void*) { return 0; }
unsigned long long lp_client_subscription_generation(lp_client*) { return 0; }
int lp_client_set_subscription_options(lp_client*, const char*) { return 0; }
int lp_client_rearm_subscriptions(lp_client*) { return 0; }
void lp_string_free(char* s) { free(s); }
int lp_token_save(const char*, const char*) { return 0; }
int lp_token_save_inbound(const char*, const char*) { return 0; }
int lp_grant_host_services(const char*) { return 0; }
int lp_protocol_abi_major(void) { return 0; }
const char* lp_protocol_version(void) { return LOGOS_PROTOCOL_VERSION_STRING; }
}

static long rss_kb()
{
    long pages = 0, resident = 0;
    if (FILE* f = fopen("/proc/self/statm", "r")) {
        if (fscanf(f, "%ld %ld", &pages, &resident) != 2) resident = 0;
        fclose(f);
    }
    return resident * 4;
}

static void run(const char* method, const char* args, int calls)
{
    std::vector<double> us;
    us.resize(calls); // touched before measuring, so that it does not count as growth
    long before = 0;
    for (int i = 0; i < calls; i++) {
        if (i == calls / 10) before = rss_kb();
        const auto start = std::chrono::steady_clock::now();
        char* answer = logos_module_dispatch(method, args);
        us[i] = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count();
        if (i == 0) printf("    %.90s\n", answer ? answer : "(null)");
        logos_module_string_free(answer);
    }
    std::sort(us.begin(), us.end());
    printf("  %-22s median %8.1f us   p99 %8.1f us   memory %+ld KB over %d calls\n", method, us[calls / 2],
           us[calls * 99 / 100], rss_kb() - before, calls - calls / 10);
}

int main(int argc, char** argv)
{
    const int calls = argc > 1 ? atoi(argv[1]) : 20000;
    logos_module_set_context("", "bench", "/tmp");
    logos_module_set_emit_callback([](const char*, const char*, void*) {}, nullptr);
    for (int modules : {6, 200}) {
        make_listing(modules);
        printf("%d modules\n", modules);
        run("summary", "[]", modules > 6 ? calls / 5 : calls);
        run("find", "[\"module_3\"]", modules > 6 ? calls / 5 : calls);
        run("nope", "[]", calls);
    }
    if (argc > 2) run("find", argv[2], calls);
}
