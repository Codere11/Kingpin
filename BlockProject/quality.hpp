#pragma once
#include <string>
#include <algorithm>
static const char* QUALITY_GRADES[9]={"F","E","D","C","B","A","S","SS","SSS"};
inline int quality_clamp(int g){return std::max(0,std::min(8,g));}
inline const char* quality_letter(int g){return QUALITY_GRADES[quality_clamp(g)];}
inline int quality_merge(int q1,int c1,int q2,int c2){
    if(c1+c2<=0)return quality_clamp(q1);
    return quality_clamp((q1*c1+q2*c2 + (c1+c2)/2)/(c1+c2));
}
inline bool is_leaf_item(int id){
    return id==7||id==31||id==32||id==16||id==20||id==6||id==25||id==85||id==90||id==94||id==95||id==96;
}
inline int leaf_grade(float farming_skill){
    int base=std::min(8,(int)farming_skill);
    int roll=std::rand()%5;int delta=(roll==0?-1:(roll==4?1:0));
    return std::min(5,quality_clamp(base+delta)); // economy.py caps raw leaf at A
}
