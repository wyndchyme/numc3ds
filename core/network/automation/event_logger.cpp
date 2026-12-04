#include "event_logger.h"
#include "response.h"
#include "../../hook_manager.h"
#include "../../runtime/system_tick.h"
#include "../../state.h"
#include "../../util/native_json.h"
#include <3ds.h>
#include <atomic>
#include <memory>
#include <mutex>
#include <new>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace automation {
namespace {

class EventOwner {
   public:
    explicit EventOwner(const NativeEvent &source) {
        event_ = static_cast<NativeEvent *>(s->host.heap_alloc(sizeof(NativeEvent)));
        if (!event_) {
            throw std::bad_alloc{};
        }
        reinterpret_cast<void (*)(NativeEvent *, const NativeEvent *)>(
            SEAM_MinecraftEvent_copyConstruct)(event_, &source);
    }
    ~EventOwner() {
        if (event_) {
            reinterpret_cast<void (*)(NativeEvent *)>(SEAM_MinecraftEvent_destroy)(event_);
            s->host.heap_free(event_);
        }
    }
    EventOwner(EventOwner &&other) noexcept : event_(std::exchange(other.event_, nullptr)) {}
    EventOwner(const EventOwner &) = delete;
    const NativeEvent &get() const { return *event_; }

   private:
    NativeEvent *event_;
};

struct EventMutex {
    void lock() { LightLock_Lock(&native); }
    void unlock() { LightLock_Unlock(&native); }
    LightLock native{};
};

using EventGroups = std::unordered_map<std::string, std::vector<EventOwner>>;

struct EventLogger {
    EventMutex mutex;
    std::set<std::string, std::less<>> subscriptions;
    EventGroups events;
    std::atomic<bool> connected{};
    bool failed{};
    u64 last_send = system_tick();
};

constinit std::unique_ptr<EventLogger> logger;
constinit NuMC3DS_Hook event_hook{};
constinit EventResponseSink response_sink{};
constexpr u64 event_send_interval = SYSCLOCK_ARM11 / 2;

std::string_view event_name(const NativeGstdString &value) {
    const char *bytes;
    u32 length;
    return native_string_view(&value, &bytes, &length) ? std::string_view(bytes, length) : std::string_view{};
}

void record(const NativeEvent &event) {
    if (!logger->connected.load(std::memory_order_acquire)) {
        return;
    }
    std::lock_guard lock(logger->mutex);
    const auto name = event_name(event.name);
    if (logger->failed || logger->subscriptions.find(name) == logger->subscriptions.end()) {
        return;
    }
    try {
        logger->events[std::string(name)].emplace_back(event);
    } catch (const std::bad_alloc &) {
        logger->failed = true;
    }
}

void record_event(void *manager, NativeEvent *event) {
    record(*event);
    reinterpret_cast<decltype(&record_event)>(event_hook.trampoline)(manager, event);
}

void send_event(const NativeEvent &event) {
    alignas(8) NativeJsonValue properties;
    alignas(8) NativeJsonValue measurements;
    native_event_properties_json(properties, event);
    native_event_measurements_json(measurements, event);
    NativeGstdString response;
    Response::create_event(response, event.name, properties, measurements);
    native_json_release(&measurements);
    native_json_release(&properties);
    response_sink(response);
    native_string_release(&response);
}

}

int install_event_logger(EventResponseSink sink) {
    logger.reset(new (std::nothrow) EventLogger);
    if (!logger) {
        return -1;
    }
    response_sink = sink;
    const int result = hook_install_layer_pair(&event_hook, SEAM_MinecraftEvent_record, record_event,
                                               0xE92D4FF3u, 0xE24DD0A4u);
    if (result) {
        logger.reset();
    }
    return result;
}

void event_logger_set_connected(bool connected) {
    logger->connected.store(connected, std::memory_order_release);
}

void event_logger_subscribe(void *body) {
    NativeOwnedString name;
    if (!native_json_value_as_string(name.out(), native_json_member(body, "eventName"))) {
        return;
    }
    const auto key = event_name(*name.get());
    if (key.empty()) {
        return;
    }
    std::lock_guard lock(logger->mutex);
    try {
        logger->subscriptions.emplace(key);
    } catch (const std::bad_alloc &) {
        logger->failed = true;
    }
}

void event_logger_unsubscribe(void *body) {
    NativeOwnedString name;
    if (!native_json_value_as_string(name.out(), native_json_member(body, "eventName"))) {
        return;
    }
    const auto key = event_name(*name.get());
    if (key.empty()) {
        return;
    }
    std::lock_guard lock(logger->mutex);
    const auto found = logger->subscriptions.find(key);
    if (found != logger->subscriptions.end()) {
        logger->subscriptions.erase(found);
    }
}

bool event_logger_tick() {
    const u64 now = system_tick();
    EventGroups pending;
    {
        std::lock_guard lock(logger->mutex);
        if (logger->failed) {
            logger->events.clear();
            logger->failed = false;
            return false;
        }
        if (now - logger->last_send < event_send_interval) {
            return true;
        }
        pending.swap(logger->events);
        logger->last_send = now;
    }
    for (const auto &[name, events] : pending) {
        for (const auto &event : events) {
            send_event(event.get());
        }
    }
    return true;
}

}
