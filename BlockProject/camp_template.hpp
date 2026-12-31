#pragma once
#include <string>
#include <vector>
struct CampTemplate {
    struct Wb { int dx=0,dy=0,bz=0,rot=0,kind=0; };
    struct Ch { int dx=0,dy=0,bz=0,filter=0; };
    struct Fl { int dx=0,dy=0,type=0,target=-1,group=0,span=0; };
    struct Bl { int dx=0,dy=0,bz=0,type=0; };
    std::vector<Wb> wbs;
    std::vector<Ch> chests;
    std::vector<Fl> fields;
    std::vector<Bl> blocks;
    bool valid=false;
    bool save(const std::string& path) const;
    bool load(const std::string& path);
};
std::string camp_template_path();
void camp_rotate_cell(int x,int y,int k,int&rx,int&ry);
void camp_wb_cells(int bx,int by,int rot,int kind,int cells[2][2],int&n);
