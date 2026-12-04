#ifndef NUMC3DS_ATOMIC_TRANSITION_H
#define NUMC3DS_ATOMIC_TRANSITION_H

#include <atomic>
#include <type_traits>

namespace numc3ds {

// attempts a state transition and discards the observed value on failure
template <typename T>
[[nodiscard]] bool try_transition(std::atomic<T> &state, std::type_identity_t<T> expected,
                                  std::type_identity_t<T> desired,
                                  std::memory_order success = std::memory_order_seq_cst,
                                  std::memory_order failure = std::memory_order_seq_cst) noexcept {
    return state.compare_exchange_strong(expected, desired, success, failure);
}

}  // namespace numc3ds

#endif
