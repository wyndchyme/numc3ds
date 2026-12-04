#include "fixed_slot_value.h"
#include "../../hook_manager.h"
#include "../../seams.h"

namespace {

constinit NuMC3DS_Hook record_hook{};

// r4 holds the slot metadata and r9 points to the name length, four bytes past the record start
[[gnu::naked]] void validate_record() {
    asm volatile("ldrh ip, [r4, #6]\n"
                 "lsl ip, ip, #10\n"
                 "subs ip, ip, #20\n"
                 "ldrlo pc, =%c[fail]\n"
                 "ldr r1, [r9]\n"
                 "cmp r1, ip\n"
                 "ldrhi pc, =%c[fail]\n"
                 "add r0, r9, #12\n"
                 "ldr r2, [r0, r1]\n"
                 "sub ip, ip, r1\n"
                 "cmp r2, ip\n"
                 "ldrhi pc, =%c[fail]\n"
                 "ldr pc, =%c[read]\n"
                 :
                 : [fail] "i"(SEAM_FixedSlotValueDatabase_readFailed), [read] "i"(SEAM_FixedSlotValueDatabase_readValue));
}

}  // namespace

int fixed_slot_value_install() {
    return hook_install_pair(&record_hook, SEAM_FixedSlotValueDatabase_validateRecord, validate_record,
                             0xE5991000u, 0xE289000Cu);
}
