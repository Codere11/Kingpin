#pragma once
#include <cmath>
// Half-angle tangent of the camera FOV (normal view = 39 degrees).  The sniper
// scope shrinks the angle while aiming to zoom the whole world in.
extern float g_fov_tan;
inline float fov_tan(){ return g_fov_tan; }
inline void fov_set_half_angle_deg(float deg){ g_fov_tan=std::tan(deg*3.14159265f/180.0f); }
