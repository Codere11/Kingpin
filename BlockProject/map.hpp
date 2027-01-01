#pragma once
#include <SDL2/SDL.h>
#include <cstdio>
#include <string>
#include <vector>
#include <iosfwd>
#include "settlements.hpp"
#include "factions.hpp"
struct MapFlight { float x=0,y=0,tx=0,ty=0; bool returning=false; };
class DeliverySystem;
class ChestSystem;
class NpcSystem;
class MapSystem {
public:
    explicit MapSystem(uint32_t seed=741852963u):seed_(seed){}
    void toggle(float px,float py);
    bool is_open() const { return open_; }
    void close(){open_=false;dragging_=false;drag_from_=-1;}
    void update(float px,float py,float dt);
    void zoom(float factor);
    void mouse_move(int x,int y){mouse_x_=x;mouse_y_=y;}
    void click(int x,int y,int W,int H);
    void set_delivery(DeliverySystem* d){delivery_=d;}
    void set_chests(const ChestSystem* c){chests_=c;}
    void set_npcs(NpcSystem* n){npcs_=n;}
    void deploy_saved_templates();
    void set_settlements(SettlementSystem* s){settlements_=s;settlements_mut_=s;}
    void discover_territory(int si);
    void discover_home(int si,int faction);
    bool territory_visited(int si) const;
    bool faction_known(int f) const {return f>0&&f<5&&known_fac_[f]!=0;}
    int territory_biome(int si) const;
    int territory_at(float wx,float wy,const SettlementSystem& settlements) const;
    void save(std::ostream&o) const;
    void load(std::istream&i);
    // Diplomacy popup (map click on a foreign European settlement).
    void set_player_faction(int f){player_faction_=f;}
    void set_diplomacy(const PlayerDiplomacy* d){diplomacy_=d;}
    void set_pigeons(int n){pigeon_count_=n;}
    void set_flights(const MapFlight* f,int n){flight_n_=n>8?8:(n<0?0:n);for(int i=0;i<flight_n_;i++)flights_[i]=f[i];}
    void set_faction_sheets(SDL_Texture*m,SDL_Texture*c,SDL_Texture*k,SDL_Texture*t){fsheet_[1]=m;fsheet_[2]=c;fsheet_[3]=k;fsheet_[4]=t;}
    bool take_diplo_action(int&faction,int&action){ if(diplo_action_<=0)return false; faction=diplo_faction_;action=diplo_action_;diplo_action_=0;return true; }
    bool close_diplomacy(){ if(diplo_si_<0)return false; diplo_si_=-1; return true; }
    bool diplomacy_open() const { return diplo_si_>=0; }
    void debug_open_diplomacy(int si){ diplo_si_=si; diplo_open_t_=SDL_GetTicks()/1000.0f; }
    void mouse_down(int x,int y,int W,int H,const SettlementSystem&settlements,float ship_x,float ship_y);
    void mouse_right_down(int x,int y,int W,int H);
    void mouse_up(int x,int y,int W,int H,const SettlementSystem&settlements,float ship_x,float ship_y);
    bool logistics() const {return logistics_;}
    bool logistics_visible(const Settlement&s) const;
    bool settlement_selected(int si) const;
    void toggle_settlement_selected(int si,bool shift);
    std::vector<int> settlement_resources(const Settlement&s) const;
    void draw(SDL_Renderer*r,int W,int H,float px,float py,float yaw,const SettlementSystem&settlements,float ship_x,float ship_y);
    void draw_minimap(SDL_Renderer*r,int W,int H,float px,float py,float yaw,const SettlementSystem&settlements);
    // Debug/screenshot support (BP_SHOT): force the view, and dump the marker
    // pixel positions plus the chart colour under each marker.
    void debug_open(float px,float py);
    void debug_view(float cx,float cy,float half);
    void debug_report(FILE*f,int W,int H,const SettlementSystem&settlements) const;
private:
    std::vector<Uint8> dbg_px_;
    struct MapIconSpot { float x,y; int kind; int si=-1; };
    std::vector<MapIconSpot> icon_spots_;
    float dbg_x0_=0,dbg_y0_=0,dbg_step_=1;
    uint32_t seed_=741852963u;
    bool open_=false;
    bool logistics_=false;
    int mouse_x_=0,mouse_y_=0;
    DeliverySystem* delivery_=nullptr;
    const ChestSystem* chests_=nullptr;
    NpcSystem* npcs_=nullptr;
    int drag_from_=-1;
    bool dragging_=false;
    int selected_order_=-1;
    int export_si_=-1;
    int hit_settlement(int x,int y,int W,int H,const SettlementSystem&settlements) const;
    bool hit_ship(int x,int y,int W,int H,float ship_x,float ship_y) const;
    float cx_=0,cy_=0,half_=30000.0f;
    SDL_Texture*tex_=nullptr;
    SDL_Texture*mini_tex_=nullptr;
    // The chart covers 1.5x the view; markers are mapped through the same
    // chart rectangle, so panning inside it keeps them exactly aligned.
    float chart_cx_=0,chart_cy_=0,chart_half_=30000.0f,view_half_=-1;
    float mini_px_=1e30f,mini_py_=1e30f;
    float vx0_=0,vy0_=0,vw_=1,vh_=1;
    int player_faction_=0;
    const PlayerDiplomacy* diplomacy_=nullptr;
    int diplo_si_=-1;                 // settlement whose diplomacy panel is open
    int diplo_action_=0,diplo_faction_=0;
    int pigeon_count_=0;
    SDL_Texture* fsheet_[5]={nullptr,nullptr,nullptr,nullptr,nullptr};
    float diplo_open_t_=0.0f;
    MapFlight flights_[8];int flight_n_=0;
    SDL_Texture* ptex_[2]={nullptr,nullptr};bool ptex_init_=false;
    bool territory_=false;            // political map view
    std::vector<int> selected_si_;    // selected settlements on the main map
    bool teams_=false;                // empty Teams tab
    int team_mode_=0;                 // 0=Offensive, 1=Defensive
    bool team_tpl_loaded_=false;
    struct TeamSavedTemplate {
        int x=0,y=0;
        int off[15]{};int def[10]{};
        int off_armor[15]{},off_weapon[15]{};
        int def_armor[10]{},def_weapon[10]{};
    };
    std::vector<TeamSavedTemplate> team_saved_;
    struct TeamPanelTemplate {
        int settlement_index=-1;
        int sx=0,sy=0;
        std::vector<int> settlement_indices;
        std::string name;
        int off[15]{};int def[10]{};
        int off_armor[15]{},off_weapon[15]{};
        int def_armor[10]{},def_weapon[10]{};
        int sel=-1;
    };
    std::vector<TeamPanelTemplate> team_panels_;
    int team_active_panel_=0;
    int team_off_[15]{};
    int team_def_[10]{};
    int team_off_armor_[15]{}, team_def_armor_[10]{};
    int team_off_weapon_[15]{}, team_def_weapon_[10]{};
    int team_sel_=-1;
    int team_paint_=0;                 // selected soldier brush type (1..6)
    float team_anchor_x_=0.0f, team_anchor_y_=0.0f;
    std::string team_toast_;
    uint32_t team_toast_until_=0;
    void ensure_team_templates();
    bool save_team_templates();
    void sync_team_template_from_selection();
    void team_click(int x,int y,int W,int H);
    SDL_Texture* terr_tex_=nullptr;
    uint32_t terr_sig_=0;
    const SettlementSystem* settlements_=nullptr;
    // Raw mutable pointer for Logistics export toggles (set alongside settlements_).
    SettlementSystem* settlements_mut_=nullptr;
    std::vector<uint8_t> visited_;
    std::vector<int> visited_biome_;
    uint8_t known_fac_[5]{};
    bool discovery_changed_=true;
    uint32_t chart_disc_sig_=0;
    uint32_t mini_disc_sig_=0;
    void ensure_discovery_size(int n);
    uint32_t discovery_sig() const;
};
