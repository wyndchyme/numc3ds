#ifndef NUMC3DS_AUTOMATION_PENDING_COMMANDS_H
#define NUMC3DS_AUTOMATION_PENDING_COMMANDS_H

#include "command_execution.h"
#include <array>

namespace automation {

class PendingCommands {
   public:
    PendingCommands() = default;
    ~PendingCommands();
    PendingCommands(const PendingCommands &) = delete;
    PendingCommands &operator=(const PendingCommands &) = delete;

    bool enqueue(NativeOwnedCommandOrigin origin, const NativeJsonValue &body);
    void tick(void *commands, bool require_encryption, CommandResponseSink send_error);
    void clear();

   private:
    struct Request {
        NativeOwnedCommandOrigin origin;
        alignas(8) NativeJsonValue body;
    };
    static constexpr unsigned capacity = 100;
    std::array<Request, capacity> queue_{};
    unsigned head_{};
    unsigned count_{};
};

}

#endif
