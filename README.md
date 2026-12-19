# Sub-Microsecond Pre-Trade Risk Engine & FIX 4.2 Gateway (C++20)

Inline deterministic pre-trade risk firewall and zero-allocation FIX 4.2 order-entry parser built for electronic trading infrastructure.

## Controls Implemented
- **Atomic Kill Switch (`alignas(64) std::atomic<bool>`)**: Instant cross-thread halt with zero lock contention.
- **Fat-Finger Price Collar**: Configurable basis-point deviation guard against live reference mid-price.
- **Self-Trade Prevention (STP)**: Blocks orders crossing resting opposite-side internal quotes.
- **Gross & Single-Order Notional Caps** + **Token-Bucket Order Rate Limiter**.
- **Zero-Allocation FIX 4.2 Parser**: Parses `NewOrderSingle (35=D)` tag-value buffers using `std::string_view` without heap allocations.

Author: **Samartha Tilwankar** ([samartha.online](https://samartha.online))
