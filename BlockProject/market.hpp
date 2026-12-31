#pragma once
#include <iosfwd>
// Per-empire trade market: each European empire (faction 1..4) has its own
// ship market with classic supply and demand per item: scarce goods pay a
// premium, dumped gluts crash to almost nothing, and supply slowly recovers.
class MarketSystem {
public:
    static const int MAX_ID=170;
    MarketSystem();
    // dt: game seconds; nsett[1..4]: settlement count per empire
    void update(float dt,const int nsett[5]);
    int nsett(int f) const { return (f>=1&&f<=4)?nsett_[f]:0; }
    float capacity(int f) const {
        int n=(f>=1&&f<=4)?nsett_[f]:0;
        // Large per-empire absorption capacity: meaningful price pressure
        // needs thousands of units, so trade income can fund research/armies.
        return 1200.0f + 450.0f * (float)n;
    }
    float supply(int f,int id) const;
    // supply & demand multiplier: scarce -> up to 1.8x, glutted -> down to 0.12x
    float sd_mult(int f,int id) const;
    // price of one unit (quality grade 0..8, -1 = 4)
    float unit_price(int f,int id,int grade=-1) const;
    // sell count units into empire f's market; returns coins and records supply
    int sell(int f,int id,int count,int grade=-1);
    // preview: coin for 10 units at standard quality
    int per_ten(int f,int id) const;
    void save(std::ostream&o) const;
    void load(std::istream&i);
private:
    float supply_[5][MAX_ID]{};
    int nsett_[5]{};
    static const float DECAY_TAU;
};
// Base unit price of an item (the classic ship market table).
float market_base_price(int id);
bool market_item_known(int id);
int market_count();
int market_id_at(int i);
