// The C++ half of the Blood SDK: it exports the module-impl C ABI
// (logos_module_impl.h) and forwards it to the three functions that every
// Blood module exports.
//
// It exists because Blood has no mutable globals, and this ABI needs some: the
// host's emit callback, the clients of other modules, and the module's state
// have to outlive a call. Everything that crosses to Blood is a pointer with a
// length or an opaque u64, so the Blood side needs no `std.Unsafe`.

#include "logos_module_impl.h"
#include "logos_protocol.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#ifndef LOGOS_BLOOD_MODULE_NAME
#error "LOGOS_BLOOD_MODULE_NAME must be the module's name from metadata.json"
#endif

// What a Blood module exports: see the end of its generated contract.blood.
extern "C" {
void logos_blood_dispatch(const uint8_t* method, size_t method_len, const uint8_t* args, size_t args_len,
                          uint64_t reply);
void logos_blood_ready(void);
void logos_blood_event(const uint8_t* module, size_t module_len, const uint8_t* event, size_t event_len,
                       const uint8_t* payload, size_t payload_len);

// Blood's embedding runtime. A trap in an exported function ends the call, not
// the process, and is reported here.
int32_t blood_last_trap_code(void);
const char* blood_last_trap_msg(void);
}

namespace {

struct Subscription {
    std::string module;
    std::string event;
    lp_subscription* handle = nullptr;
};

struct Runtime {
    // Recursive because lp_client_create may run the event loop, which can
    // deliver a call that needs a client itself.
    std::recursive_mutex mutex;
    std::map<std::string, lp_client*> clients;
    std::vector<Subscription*> subscriptions;
    std::string data_dir;
    bool has_context = false;
    bool is_ready = false;

    // Held while the callback runs, so that clearing it waits for that run.
    std::recursive_mutex emit_mutex;
    logos_module_emit_cb emit = nullptr;
    void* emit_data = nullptr;

    // Recursive so that a nested use is refused by Blood instead of hanging here.
    std::recursive_mutex state_mutex;
    uint64_t state = 0;
};

// Leaked on purpose: worker threads may still emit while the process exits.
Runtime& runtime()
{
    static Runtime* instance = new Runtime;
    return *instance;
}

thread_local std::vector<std::string> callers;

// How often this thread holds the module's state.
thread_local int state_holds = 0;

const uint8_t* bytes(const std::string& s) { return reinterpret_cast<const uint8_t*>(s.data()); }
std::string text(const uint8_t* p, size_t n) { return std::string(reinterpret_cast<const char*>(p), n); }

char* copy(const std::string& s)
{
    char* out = static_cast<char*>(std::malloc(s.size() + 1));
    if (out) std::memcpy(out, s.c_str(), s.size() + 1);
    return out;
}

// An error as the Logos protocol spells it.
std::string failure(const std::string& code, const std::string& message, const std::string& origin)
{
    return nlohmann::json{{"code", code}, {"message", message}, {"origin", origin}}.dump(
        -1, ' ', false, nlohmann::json::error_handler_t::replace);
}

uint64_t give(std::string s) { return reinterpret_cast<uint64_t>(new std::string(std::move(s))); }

// The message of the trap that ended the last call into Blood on this thread. A trap doesn't
// unwind, so if it came while the thread held the state, nothing has released it, and it may be
// half changed. It is dropped, as it would be if the module had crashed and been started again.
std::optional<std::string> trap()
{
    if (blood_last_trap_code() == 0) return std::nullopt;
    if (state_holds > 0) {
        runtime().state = 0;
        std::fprintf(stderr, "[%s] the module's state starts over after a trap\n", LOGOS_BLOOD_MODULE_NAME);
        for (; state_holds > 0; state_holds--) runtime().state_mutex.unlock();
    }
    const char* message = blood_last_trap_msg();
    return std::string(message ? message : "trap");
}

void report_trap(const char* where)
{
    if (auto message = trap())
        std::fprintf(stderr, "[%s] %s: %s\n", LOGOS_BLOOD_MODULE_NAME, where, message->c_str());
}

lp_client* client_for(const std::string& module)
{
    Runtime& rt = runtime();
    std::lock_guard<std::recursive_mutex> lock(rt.mutex);
    auto it = rt.clients.find(module);
    if (it != rt.clients.end()) return it->second;
    lp_client* client = lp_client_create(module.c_str(), LOGOS_BLOOD_MODULE_NAME, nullptr, nullptr);
    if (client) rt.clients[module] = client;
    return client;
}

void on_event(const char* event, const char* payload, void* data)
{
    auto* subscription = static_cast<Subscription*>(data);
    const std::string name = event ? event : subscription->event;
    const std::string args = payload ? payload : "[]";
    logos_blood_event(bytes(subscription->module), subscription->module.size(), bytes(name), name.size(),
                      bytes(args), args.size());
    report_trap("event handler");
}

// The hook runs once, when the host has delivered both the context and the emit callback.
void ready_once()
{
    Runtime& rt = runtime();
    {
        std::lock_guard<std::recursive_mutex> lock(rt.mutex);
        std::lock_guard<std::recursive_mutex> emit_lock(rt.emit_mutex);
        if (rt.is_ready || !rt.has_context || !rt.emit) return;
        rt.is_ready = true;
    }
    logos_blood_ready();
    report_trap("ready hook");
}

} // namespace

// ── What Blood calls (`logos.Shim`) ─────────────────────────────────────────

extern "C" {

// Sets `ok` and gives a text: the result as JSON, or an error object.
uint64_t logos_shim_invoke(const uint8_t* module, size_t module_len, const uint8_t* method, size_t method_len,
                           const uint8_t* args, size_t args_len, int32_t* ok)
{
    *ok = 0;
    const std::string target = text(module, module_len);
    lp_client* client = client_for(target);
    if (!client) return give(failure("object_unavailable", "cannot create a client", target));
    char* result = nullptr;
    char* error = nullptr;
    const int code = lp_invoke(client, text(method, method_len).c_str(), text(args, args_len).c_str(), 0, &result,
                               &error);
    std::string out;
    if (code == LP_OK) {
        *ok = 1;
        out = result ? result : "null";
    } else {
        out = error ? error : failure("call_failed", "lp_invoke returned " + std::to_string(code), target);
    }
    lp_string_free(result);
    lp_string_free(error);
    return give(std::move(out));
}

int32_t logos_shim_watch(const uint8_t* module, size_t module_len, const uint8_t* event, size_t event_len)
{
    auto* subscription = new Subscription{text(module, module_len), text(event, event_len)};
    lp_client* client = client_for(subscription->module);
    if (client)
        subscription->handle = lp_subscribe(client, subscription->event.c_str(), &on_event, subscription);
    if (!subscription->handle) {
        delete subscription;
        return -1;
    }
    std::lock_guard<std::recursive_mutex> lock(runtime().mutex);
    runtime().subscriptions.push_back(subscription);
    return 0;
}

void logos_shim_emit(const uint8_t* event, size_t event_len, const uint8_t* payload, size_t payload_len)
{
    Runtime& rt = runtime();
    std::lock_guard<std::recursive_mutex> lock(rt.emit_mutex);
    if (rt.emit) rt.emit(text(event, event_len).c_str(), text(payload, payload_len).c_str(), rt.emit_data);
}

void logos_shim_reply(uint64_t reply, const uint8_t* p, size_t n)
{
    *reinterpret_cast<std::optional<std::string>*>(reply) = text(p, n);
}

uint64_t logos_shim_text_len(uint64_t handle) { return reinterpret_cast<std::string*>(handle)->size(); }

// Copies the text into `out`, which has room for all of it, and frees it.
void logos_shim_text_take(uint64_t handle, uint8_t* out, size_t n)
{
    auto* s = reinterpret_cast<std::string*>(handle);
    if (n > 0) std::memcpy(out, s->data(), n < s->size() ? n : s->size());
    delete s;
}

void logos_shim_log(const uint8_t* p, size_t n)
{
    std::fprintf(stderr, "[%s] %s\n", LOGOS_BLOOD_MODULE_NAME, text(p, n).c_str());
}

uint64_t logos_shim_caller(void) { return give(callers.empty() ? "" : callers.back()); }

uint64_t logos_shim_data_dir(void)
{
    std::lock_guard<std::recursive_mutex> lock(runtime().mutex);
    return give(runtime().data_dir);
}

uint64_t logos_shim_state_hold(void)
{
    runtime().state_mutex.lock();
    state_holds++;
    return runtime().state;
}

void logos_shim_state_install(uint64_t fresh) { runtime().state = fresh; }

void logos_shim_state_release(void)
{
    state_holds--;
    runtime().state_mutex.unlock();
}

// ── The module-impl C ABI ───────────────────────────────────────────────────

char* logos_module_dispatch(const char* method, const char* args_json)
{
    if (!method) return nullptr;
    const std::string name = method;
    const std::string args = args_json ? args_json : "[]";
    std::optional<std::string> reply;
    logos_blood_dispatch(bytes(name), name.size(), bytes(args), args.size(), reinterpret_cast<uint64_t>(&reply));
    if (auto message = trap()) return copy(failure("dispatch_failed", *message, LOGOS_BLOOD_MODULE_NAME));
    if (!reply) return copy(failure("dispatch_failed", "the module gave no answer", LOGOS_BLOOD_MODULE_NAME));
    return copy(*reply);
}

char* logos_module_get_methods(void)
{
    // The generated dispatcher answers this name with the contract's methods and events.
    return logos_module_dispatch("logos:methods", "[]");
}

void logos_module_set_context(const char*, const char*, const char* instance_persistence_path)
{
    {
        std::lock_guard<std::recursive_mutex> lock(runtime().mutex);
        runtime().data_dir = instance_persistence_path ? instance_persistence_path : "";
        runtime().has_context = true;
    }
    ready_once();
}

void logos_module_set_emit_callback(logos_module_emit_cb cb, void* user_data)
{
    {
        std::lock_guard<std::recursive_mutex> lock(runtime().emit_mutex);
        runtime().emit = cb;
        runtime().emit_data = user_data;
    }
    ready_once();
}

int logos_module_accept_token(const char* module_name, const char* token)
{
    return module_name && token ? lp_token_save(module_name, token) : LP_ERR_INVALID_ARG;
}

int logos_module_accept_inbound_token(const char* caller, const char* token)
{
    return caller && token ? lp_token_save_inbound(caller, token) : LP_ERR_INVALID_ARG;
}

int logos_module_grant_host_services(const char* services_json)
{
    return services_json ? lp_grant_host_services(services_json) : LP_ERR_INVALID_ARG;
}

void logos_module_set_call_caller(const char* caller_json)
{
    if (caller_json) callers.emplace_back(caller_json);
    else if (!callers.empty()) callers.pop_back();
}

void logos_module_set_unload_done_callback(logos_module_unload_done_cb, void*) {}

int logos_module_about_to_unload(void)
{
    std::vector<Subscription*> subscriptions;
    std::map<std::string, lp_client*> clients;
    {
        std::lock_guard<std::recursive_mutex> lock(runtime().mutex);
        subscriptions.swap(runtime().subscriptions);
        clients.swap(runtime().clients);
    }
    // No callback fires after these return, so the subscriptions can go too.
    for (Subscription* s : subscriptions) {
        lp_unsubscribe(s->handle);
        delete s;
    }
    for (auto& entry : clients) lp_client_destroy(entry.second);
    return 0;
}

const char* logos_module_get_protocol_version(void) { return LOGOS_PROTOCOL_VERSION_STRING; }

void logos_module_string_free(char* s) { std::free(s); }

} // extern "C"
