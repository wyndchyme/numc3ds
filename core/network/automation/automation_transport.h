#ifndef NUMC3DS_AUTOMATION_TRANSPORT_H
#define NUMC3DS_AUTOMATION_TRANSPORT_H

#include "websocket_client.h"
#include "../../runtime/sdk_thread.h"
#include "../../runtime/worker_signal.h"
#include <optional>

namespace automation {

enum class TransportState : u8 { Disconnected, Connecting, Connected };
enum class ConnectResult : u8 { Started, AlreadyConnecting, AlreadyConnected, InvalidUri, Unavailable };
enum class SendResult : u8 { Queued, WouldBlock, Disconnected, Unavailable };

// only the game thread calls these methods, it keeps the transport alive until collect succeeds
class AutomationTransport {
   public:
    ConnectResult connect(std::string_view uri, const NuMC3DS_HostAbi &host);
    TransportState state() const;
    bool retryable_close() const;
    std::optional<WebSocketOpenResult> take_open_result();
    void close();
    void disconnect();
    bool collect();

    SendResult send(WebSocketMessage message);
    // the message borrows the receive slot until consume is called
    bool receive(WebSocketMessage &message, std::span<u8> *mutable_payload = nullptr);
    void consume();

   private:
    struct MessageSlot {
        u8 *data{};
        u32 size{};
        WebSocketOpcode opcode{};
        std::atomic<bool> ready{};

        bool publish(WebSocketMessage message, const NuMC3DS_HostAbi &host);
        WebSocketMessage view() const;
        void consume(const NuMC3DS_HostAbi &host);
    };

    static void thread_entry(void *context);
    void run();
    bool exchange(WebSocketClient &client);
    void release();

    const NuMC3DS_HostAbi *host_{};
    SdkThread worker_{};
    WorkerSignal wake_{};
    char *uri_{};
    u8 *receive_buffer_{};
    MessageSlot incoming_{};
    MessageSlot outgoing_{};
    std::atomic<u32> cancel_{};
    std::atomic<bool> close_requested_{};
    std::atomic<bool> retryable_close_{};
    std::atomic<TransportState> state_{TransportState::Disconnected};
    static constexpr u32 NoOpenResult = UINT32_MAX;
    std::atomic<u32> open_result_{NoOpenResult};
};

}

#endif
