#ifndef NUMC3DS_COMMAND_METADATA_H
#define NUMC3DS_COMMAND_METADATA_H

#include "overload_format.h"
#include "../native_types.h"

namespace command_parser {

class CommandReference {
   public:
    CommandReference(void *parser, const char *name, unsigned version = 0);
    ~CommandReference();
    CommandReference(const CommandReference &) = delete;
    CommandReference &operator=(const CommandReference &) = delete;
    const NativeCommand *get() const {
        return reinterpret_cast<const NativeCommand *>(value_.object);
    }

   private:
    NativeSharedCommand value_{};
};

std::vector<IntellisenseOverload> get_overloads(void *parser, const char *name, unsigned version = 0);

}  // namespace command_parser

#endif
