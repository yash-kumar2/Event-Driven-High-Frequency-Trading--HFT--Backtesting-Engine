#pragma once

#include <iostream>
#include <vector>
#include <string>
#include <deque>
#include <cmath>
#include <numeric>
#include <memory>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <limits>

// =========================================================
// MODULE 1: OPTIMIZED MATH (The "Quant" Skill)
// =========================================================

// A circular buffer for O(1) rolling mean and variance calculation.
// Standard deviation calculation on a window of size N usually takes O(N).
// By maintaining a running sum and running sum of squares, we reduce this to O(1).
class RollingStats {
private:
    std::deque<double> window;
    size_t maxSize;
    double sum;
    double sumSq;

public:
    RollingStats(size_t size) : maxSize(size), sum(0.0), sumSq(0.0) {}

    void add(double value) {
        window.push_back(value);
        sum += value;
        sumSq += value * value;

        if (window.size() > maxSize) {
            double removed = window.front();
            window.pop_front();
            sum -= removed;
            sumSq -= removed * removed;
        }
    }

    double getMean() const {
        if (window.empty()) return 0.0;
        return sum / window.size();
    }

    double getStdDev() const {
        if (window.size() < 2) return 0.0;
        double mean = getMean();
        double variance = (sumSq / window.size()) - (mean * mean);
        return (variance > 0) ? std::sqrt(variance) : 0.0;
    }

    bool isReady() const {
        return window.size() == maxSize;
    }
};

// =========================================================
// MODULE 2: DATA & ORDER TYPES
// =========================================================

struct MarketData {
    long timestamp;
    double price;
};

enum class Signal {
    BUY,
    SELL,
    HOLD
};

// =========================================================
// MODULE 3: STRATEGY INTERFACE
// =========================================================

class Strategy {
public:
    virtual ~Strategy() = default;
    virtual void onData(const MarketData& data) = 0;
    virtual Signal getSignal() const = 0;
    virtual std::string getName() const = 0;
};

// Implementation: Mean Reversion using Bollinger Bands
// Logic: Buy if Price < Lower Band, Sell if Price > Upper Band
class BollingerBandStrategy : public Strategy {
private:
    RollingStats stats;
    double k; // Number of StdDevs (usually 2)
    Signal currentSignal;
    double lastPrice;

public:
    BollingerBandStrategy(int period, double multiplier) 
        : stats(period), k(multiplier), currentSignal(Signal::HOLD), lastPrice(0.0) {}

    void onData(const MarketData& data) override {
        stats.add(data.price);
        lastPrice = data.price;
        
        if (!stats.isReady()) {
            currentSignal = Signal::HOLD;
            return;
        }

        double mean = stats.getMean();
        double stdDev = stats.getStdDev();
        double upper = mean + (k * stdDev);
        double lower = mean - (k * stdDev);

        if (data.price < lower) {
            currentSignal = Signal::BUY;
        } else if (data.price > upper) {
            currentSignal = Signal::SELL;
        } else {
            currentSignal = Signal::HOLD;
        }
    }

    Signal getSignal() const override {
        return currentSignal;
    }

    std::string getName() const override {
        return "Bollinger Bands Mean Reversion";
    }
};

// =========================================================
// MODULE 4: PORTFOLIO & RISK MANAGEMENT
// =========================================================

struct TradeRecord {
    long timestamp;
    std::string type;
    double price;
    double size;
    double commission;
};

class Portfolio {
private:
    double cash;
    double equity;
    double holdings;
    double initialCapital;
    double commissionRate; // e.g., 0.001 (0.1%)
    
    std::vector<TradeRecord> tradeLog;
    std::vector<double> equityCurve;
    
    // Risk Metrics
    double peakEquity;
    double maxDrawdown;

public:
    Portfolio(double capital, double feeRate) 
        : cash(capital), equity(capital), holdings(0), 
          initialCapital(capital), commissionRate(feeRate), 
          peakEquity(capital), maxDrawdown(0.0) {}

    void updateMarkToMarket(double currentPrice) {
        equity = cash + (holdings * currentPrice);
        equityCurve.push_back(equity);

        // Update Drawdown
        if (equity > peakEquity) {
            peakEquity = equity;
        }
        double drawdown = (peakEquity - equity) / peakEquity;
        if (drawdown > maxDrawdown) {
            maxDrawdown = drawdown;
        }
    }

    void execute(Signal signal, const MarketData& data) {
        double price = data.price;
        
        // Simple position sizing: 100% of equity (Aggressive)
        // In a real system, we would use Kelly Criterion or Volatility Sizing
        
        if (signal == Signal::BUY && holdings == 0) {
            // Buy as much as possible
            double quantity = (cash * 0.99) / price; // Leave buffer for fees
            if (quantity < 1.0) return; // Cannot afford

            double cost = quantity * price;
            double commission = cost * commissionRate;
            
            cash -= (cost + commission);
            holdings += quantity;
            
            tradeLog.push_back({data.timestamp, "BUY", price, quantity, commission});
        }
        else if (signal == Signal::SELL && holdings > 0) {
            // Sell everything
            double revenue = holdings * price;
            double commission = revenue * commissionRate;
            
            cash += (revenue - commission);
            holdings = 0;

            tradeLog.push_back({data.timestamp, "SELL", price, 0.0, commission});
        }
    }

    void printSummary() const {
        double totalReturn = ((equity - initialCapital) / initialCapital) * 100.0;
        
        std::cout << "\n=== PERFORMANCE REPORT ===\n";
        std::cout << "Initial Capital: $" << initialCapital << "\n";
        std::cout << "Final Equity:    $" << equity << "\n";
        std::cout << "Total Return:    " << totalReturn << "%\n";
        std::cout << "Max Drawdown:    " << maxDrawdown * 100.0 << "%\n";
        std::cout << "Total Trades:    " << tradeLog.size() << "\n";
        std::cout << "==========================\n";
    }

    const std::vector<double>& getEquityCurve() const { return equityCurve; }
};

// =========================================================
// MODULE 5: THE ENGINE
// =========================================================

class BacktestEngine {
private:
    std::unique_ptr<Strategy> strategy;
    Portfolio portfolio;
    std::vector<MarketData> dataFeed;

public:
    BacktestEngine(std::unique_ptr<Strategy> strat, double capital)
        : strategy(std::move(strat)), portfolio(capital, 0.001) {} // 0.1% fee

    void loadCSV(const std::string& filename) {
        std::ifstream file(filename);
        if (!file.is_open()) {
            std::cerr << "Error opening file: " << filename << std::endl;
            return;
        }

        std::string line, temp;
        // Skip header
        std::getline(file, line); 

        while (std::getline(file, line)) {
            std::stringstream ss(line);
            std::string timeStr, priceStr;
            
            std::getline(ss, timeStr, ',');
            std::getline(ss, priceStr, ',');

            MarketData md;
            md.timestamp = std::stol(timeStr);
            md.price = std::stod(priceStr);
            dataFeed.push_back(md);
        }
        std::cout << "Loaded " << dataFeed.size() << " data points.\n";
    }

    void run() {
        for (const auto& tick : dataFeed) {
            // 1. Update Strategy State
            strategy->onData(tick);
            
            // 2. Get Signal
            Signal sig = strategy->getSignal();
            
            // 3. Execute Signal
            portfolio.execute(sig, tick);
            
            // 4. Update Portfolio Stats
            portfolio.updateMarkToMarket(tick.price);
        }
    }

    void report() {
        portfolio.printSummary();
    }
};