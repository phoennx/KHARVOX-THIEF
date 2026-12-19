#pragma once
// THIEF adapter: only Off / 2x, no MFG or adaptive multiplier.
#include <windows.h>
namespace circle::fg {
inline bool communityRequested(){char v[8]{};return GetEnvironmentVariableA("THIEF_FG_COMMUNITY",v,8)==1&&v[0]=='1';}
}
