#include "inventory_trade.h"

namespace {
struct TradeOfferView {
    InventoryStack first_input;
    InventoryStack second_input;
    InventoryStack result;
    u8 state[0xC];
};

struct TradeOffersView {
    u32 vtable;
    const TradeOfferView *begin;
    const TradeOfferView *end;
};

struct TradeScreenView {
    u8 reserved[0x188];
    const TradeOffersView *offers;
    s32 selected_offer;
    bool executable;
};

static_assert(sizeof(TradeOfferView) == 0x9C);
static_assert(offsetof(TradeOfferView, result) == 0x60);
static_assert(offsetof(TradeOffersView, begin) == 4);
static_assert(offsetof(TradeOffersView, end) == 8);
static_assert(offsetof(TradeScreenView, offers) == 0x188);
static_assert(offsetof(TradeScreenView, selected_offer) == 0x18C);
static_assert(offsetof(TradeScreenView, executable) == 0x190);
}  // namespace

void inventory_trade_read_result(const void *screen, InventoryStack *result) {
    inventory_stack_init(result);
    const auto &trade = *static_cast<const TradeScreenView *>(screen);
    if (!trade.offers || trade.selected_offer < 0 || !trade.offers->begin ||
        trade.selected_offer >= trade.offers->end - trade.offers->begin) {
        return;
    }
    // the result is an offer preview; the native slot array stores only the two inputs
    inventory_stack_assign(result, &trade.offers->begin[trade.selected_offer].result);
}

bool inventory_trade_can_complete(const void *screen) {
    return static_cast<const TradeScreenView *>(screen)->executable;
}
