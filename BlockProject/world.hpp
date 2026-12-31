#pragma once
// TerrainWorld is deliberately only a seed holder.  All climate, coastline,
// biome and material decisions belong to biomes.cpp.
class TerrainWorld {
public:
    explicit TerrainWorld(int seed = 741852963);
    int seed() const { return seed_; }
private:
    int seed_;
};
