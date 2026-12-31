#include "terrain.hpp"
#include <cstdio>
int main(){
  for(int i=0;i<8;i++){float y=i*500.0f;printf("y=%.0f coast=%.1f mat=%.1f\n",y,bp_coast_at(y,741852963,0,0,0),bp_coast_at(y,741852963,0,0,0)+5);}
}
