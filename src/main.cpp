#include "risk_gateway.hpp"
#include <chrono>
#include <iostream>

using namespace infra::risk;

int main() {
  RiskLimits lim{};
  lim.max_gross_notional = 500'000'000.0;
  lim.max_orders_per_sec = 1'000'000;
  PreTradeRiskEngine engine(lim);

  constexpr std::string_view kFixMsg = "8=FIX.4.2|35=D|11=900012|55=NVDA|54=1|38=200|44=135.40|";
  constexpr int kIters = 100'000;

  int passed = 0;
  const auto t0 = std::chrono::steady_clock::now();
  for (int i = 0; i < kIters; ++i) {
    OrderRequest req{};
    if (PreTradeRiskEngine::parse_fix42_new_order(kFixMsg, req)) {
      req.ref_mid_price = 135.35;
      req.best_own_opposite_price = 135.60;
      req.now_ns = static_cast<std::uint64_t>(i) * 1000;
      if (engine.validate(req) == RejectReason::None) ++passed;
    }
  }
  const auto t1 = std::chrono::steady_clock::now();
  const auto total_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();

  std::cout << "Pre-Trade Risk Gateway + FIX 4.2 Parser Benchmark\n"
            << "Validated: " << passed << "/" << kIters
            << " | Avg Latency: " << (static_cast<double>(total_ns) / kIters) << " ns/order\n";
  return 0;
}
