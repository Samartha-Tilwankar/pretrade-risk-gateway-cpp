#pragma once
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace infra::risk {

enum class RejectReason : std::uint8_t {
  None = 0,
  KillSwitchEngaged = 1,
  FatFingerPriceCollar = 2,
  MaxOrderQtyExceeded = 3,
  MaxNotionalExceeded = 4,
  RateLimitExceeded = 5,
  SelfTradePrevented = 6,
};

struct OrderRequest {
  std::uint64_t cl_ord_id{0};
  std::uint32_t instrument_id{0};
  char side{'B'};  // 'B' or 'S'
  std::uint32_t qty{0};
  double limit_price{0.0};
  double ref_mid_price{0.0};
  double best_own_opposite_price{0.0};  // for self-trade prevention
  std::uint64_t now_ns{0};
};

struct RiskLimits {
  std::uint32_t max_order_qty{5000};
  double max_order_notional{2'500'000.0};
  double max_gross_notional{25'000'000.0};
  double price_collar_bps{150.0};  // 1.50% fat-finger guard
  std::uint32_t max_orders_per_sec{2000};
};

/// Inline sub-microsecond Pre-Trade Risk Firewall with atomic kill switch,
/// fat-finger price collar, self-trade prevention, and token-bucket rate limiter.
class PreTradeRiskEngine {
 public:
  explicit PreTradeRiskEngine(RiskLimits limits) : limits_(limits), tokens_(limits.max_orders_per_sec) {}

  void engage_kill_switch() noexcept { kill_switch_.store(true, std::memory_order_release); }
  void reset_kill_switch() noexcept { kill_switch_.store(false, std::memory_order_release); }

  RejectReason validate(const OrderRequest& req) noexcept {
    if (kill_switch_.load(std::memory_order_acquire)) {
      return RejectReason::KillSwitchEngaged;
    }
    if (req.qty == 0 || req.qty > limits_.max_order_qty) {
      return RejectReason::MaxOrderQtyExceeded;
    }
    const double notional = static_cast<double>(req.qty) * req.limit_price;
    if (notional > limits_.max_order_notional ||
        (gross_notional_ + notional) > limits_.max_gross_notional) {
      return RejectReason::MaxNotionalExceeded;
    }
    if (req.ref_mid_price > 0.0) {
      const double dev_bps = std::abs(req.limit_price - req.ref_mid_price) / req.ref_mid_price * 10000.0;
      if (dev_bps > limits_.price_collar_bps) {
        return RejectReason::FatFingerPriceCollar;
      }
    }
    if (req.best_own_opposite_price > 0.0) {
      const bool crosses = (req.side == 'B') ? (req.limit_price >= req.best_own_opposite_price)
                                             : (req.limit_price <= req.best_own_opposite_price);
      if (crosses) return RejectReason::SelfTradePrevented;
    }
    if (!consume_token(req.now_ns)) {
      return RejectReason::RateLimitExceeded;
    }
    gross_notional_ += notional;
    return RejectReason::None;
  }

  /// Zero-allocation FIX 4.2 tag-value extractor for tags 11 (ClOrdID), 54 (Side), 38 (Qty), 44 (Price).
  static bool parse_fix42_new_order(std::string_view msg, OrderRequest& out) noexcept {
    std::size_t pos = 0;
    while (pos < msg.size()) {
      const std::size_t eq = msg.find('=', pos);
      if (eq == std::string_view::npos) break;
      const std::size_t sep = msg.find('|', eq + 1);
      const std::size_t end = (sep == std::string_view::npos) ? msg.size() : sep;
      const auto tag = msg.substr(pos, eq - pos);
      const auto val = msg.substr(eq + 1, end - (eq + 1));

      if (tag == "11") out.cl_ord_id = parse_u64(val);
      else if (tag == "54" && !val.empty()) out.side = (val[0] == '1') ? 'B' : 'S';
      else if (tag == "38") out.qty = static_cast<std::uint32_t>(parse_u64(val));
      else if (tag == "44") out.limit_price = parse_double_simple(val);

      if (sep == std::string_view::npos) break;
      pos = sep + 1;
    }
    return out.qty > 0 && out.limit_price > 0.0;
  }

 private:
  bool consume_token(std::uint64_t now_ns) noexcept {
    if (last_refill_ns_ == 0) last_refill_ns_ = now_ns;
    if (now_ns > last_refill_ns_) {
      const double elapsed_s = static_cast<double>(now_ns - last_refill_ns_) * 1e-9;
      const double add = elapsed_s * static_cast<double>(limits_.max_orders_per_sec);
      if (add >= 1.0) {
        tokens_ = std::min(static_cast<double>(limits_.max_orders_per_sec), tokens_ + add);
        last_refill_ns_ = now_ns;
      }
    }
    if (tokens_ < 1.0) return false;
    tokens_ -= 1.0;
    return true;
  }

  static std::uint64_t parse_u64(std::string_view sv) noexcept {
    std::uint64_t v = 0;
    for (char c : sv) {
      if (c < '0' || c > '9') break;
      v = v * 10 + static_cast<std::uint64_t>(c - '0');
    }
    return v;
  }

  static double parse_double_simple(std::string_view sv) noexcept {
    double int_part = 0.0;
    double frac_part = 0.0;
    double div = 1.0;
    bool in_frac = false;
    for (char c : sv) {
      if (c == '.') {
        in_frac = true;
        continue;
      }
      if (c < '0' || c > '9') break;
      if (!in_frac) int_part = int_part * 10.0 + (c - '0');
      else {
        div *= 10.0;
        frac_part += (c - '0') / div;
      }
    }
    return int_part + frac_part;
  }

  RiskLimits limits_;
  alignas(64) std::atomic<bool> kill_switch_{false};
  double gross_notional_{0.0};
  double tokens_{0.0};
  std::uint64_t last_refill_ns_{0};
};

}  // namespace infra::risk
