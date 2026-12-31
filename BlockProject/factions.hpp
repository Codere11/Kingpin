#pragma once
// The four European powers.  For now a faction is only a diplomatic label on
// a settlement (who owns it); later the AI uses it for diplomacy, alliances
// and strategic decisions.
enum Faction {
    FACTION_NONE = 0,
    FACTION_MINGLAND = 1,   // England
    FACTION_CANCE = 2,      // France
    FACTION_KRAIN = 3,      // Spain
    FACTION_TORTUGAL = 4,   // Portugal
    FACTION_KINDS = 4
};
inline const char* faction_name(int f) {
    switch (f) {
        case FACTION_MINGLAND: return "MINGLAND";
        case FACTION_CANCE: return "CANCE";
        case FACTION_KRAIN: return "KRAIN";
        case FACTION_TORTUGAL: return "TORTUGAL";
        default: return "";
    }
}
inline void faction_rgb(int f, unsigned char &r, unsigned char &g, unsigned char &b) {
    switch (f) {
        case FACTION_MINGLAND: r = 226; g = 74; b = 64; break;
        case FACTION_CANCE: r = 78; g = 118; b = 228; break;
        case FACTION_KRAIN: r = 240; g = 198; b = 66; break;
        case FACTION_TORTUGAL: r = 76; g = 190; b = 100; break;
        default: r = 210; g = 210; b = 210; break;
    }
}

// War, alliances and opinion between every pair of European powers.  Opinion
// starts at 0, war makes it -100, sharing a border costs -10 every in-game
// day (-3 instead while allied).
struct PlayerDiplomacy {
    int pf=0;                                  // the player's power
    bool war[FACTION_KINDS+1][FACTION_KINDS+1]{};
    bool alliance[FACTION_KINDS+1][FACTION_KINDS+1]{};
    int opinion[FACTION_KINDS+1][FACTION_KINDS+1]{};
    void setPlayer(int f){ pf=f; }
    static bool ok(int a,int b){ return a>=1&&a<=FACTION_KINDS&&b>=1&&b<=FACTION_KINDS; }
    bool atWarBetween(int a,int b) const { return ok(a,b)&&war[a][b]; }
    bool allyBetween(int a,int b) const { return ok(a,b)&&alliance[a][b]; }
    int opinionBetween(int a,int b) const { return ok(a,b)?opinion[a][b]:0; }
    void declareWarBetween(int a,int b){ if(ok(a,b)&&a!=b){ if(alliance[a][b])alliance[a][b]=alliance[b][a]=false; war[a][b]=war[b][a]=true; opinion[a][b]=opinion[b][a]=-100; } }
    void makePeaceBetween(int a,int b){ if(ok(a,b)&&a!=b) war[a][b]=war[b][a]=false; }
    void makeAllianceBetween(int a,int b){ if(ok(a,b)&&a!=b&&!war[a][b]){ alliance[a][b]=alliance[b][a]=true; } }
    void breakAllianceBetween(int a,int b){ if(ok(a,b)&&a!=b){ alliance[a][b]=alliance[b][a]=false; } }
    void addOpinionBetween(int a,int b,int d){ if(ok(a,b)&&a!=b){ opinion[a][b]+=d; opinion[b][a]+=d; } }
    void setOpinionBetween(int a,int b,int v){ if(ok(a,b)&&a!=b){ opinion[a][b]=v; opinion[b][a]=v; } }
    // player-centric helpers (player vs f)
    bool atWar(int f) const { return atWarBetween(pf,f); }
    bool allied(int f) const { return allyBetween(pf,f); }
    int opinionOf(int f) const { return opinionBetween(pf,f); }
    void declareWar(int f){ declareWarBetween(pf,f); }
    void makePeace(int f){ makePeaceBetween(pf,f); }
    void makeAlliance(int f){ makeAllianceBetween(pf,f); }
    void breakAlliance(int f){ breakAllianceBetween(pf,f); }
    void addOpinion(int f,int d){ addOpinionBetween(pf,f,d); }
    void setOpinion(int f,int v){ setOpinionBetween(pf,f,v); }
};
