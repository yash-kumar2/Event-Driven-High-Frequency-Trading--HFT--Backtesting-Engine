#include "backtester.hpp"
#include <iostream>

int main() {
    // 1. Configuration
    double initialCapital = 10000.0;
    
    // Strategy: 5-period Bollinger Bands with 2 Standard Deviations
    // We use a short period (5) because our dummy CSV data is small.
    auto strat = std::make_unique<BollingerBandStrategy>(5, 2.0);

    // 2. Initialize Engine
    BacktestEngine engine(std::move(strat), initialCapital);

    // 3. Load Data
    // Ensure market_data.csv is in the same directory
    engine.loadCSV("market_data.csv");

    // 4. Run Backtest
    std::cout << "Running backtest..." << std::endl;
    engine.run();

    // 5. Output Results
    engine.report();

    return 0;
}