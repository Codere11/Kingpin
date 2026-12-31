#pragma once
#include <cstdint>
#include <iosfwd>
// The research tree (one tree, 27 cards).  Roots/known items: GUNSMITHING,
// ANIMALS, IRONWORKING, DIPLOMACY are known from the start and are NOT cards.
struct ResearchCard { const char* id; const char* name; const char* desc; int cost; float points; int parent; int tier; };
class ResearchSystem {
public:
    static const int N=27;
    static const int KNOWN=4;
    ResearchSystem();
    const ResearchCard& card(int i) const { return cards_[i]; }
    static const char* knownName(int i);
    int state(int i) const;      // 0 shadow (parent missing), 1 locked, 2 researching, 3 done
    bool start(int i);
    void update(float dt,int researchers,float skillSum);
    int active=-1;
    float pts=0.0f;
    float wallet=0.0f;
    int justCompleted=-1;        // index of a card finished this tick (-1 none)
    int doneCount() const;
    int indexOf(const char* id) const;
    void debugComplete(const char* id);   // test hook: mark card + ancestors done
    void save(std::ostream&o) const;
    void load(std::istream&i);
private:
    static const ResearchCard cards_[N];
    int st_[N]{};
};
