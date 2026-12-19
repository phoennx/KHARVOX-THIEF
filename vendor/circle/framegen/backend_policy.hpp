#pragma once
#include <string_view>
#include <cstdint>
namespace circle::fg {
enum class Backend { Unsupported, Native, Community2030, Community40 };
inline Backend backendFor(uint32_t vendor,std::wstring_view name,bool allowCommunity=true){
 if(vendor!=0x10de)return Backend::Unsupported;
 if(allowCommunity){
  if(name.find(L"RTX 20")!=name.npos||name.find(L"RTX 30")!=name.npos)return Backend::Community2030;
  if(name.find(L"RTX 40")!=name.npos)return Backend::Community40;
 }
 return Backend::Native; // RTX50/unknown NVIDIA: original DLL, NGX capability decides.
}
inline const wchar_t* communityProfile(Backend backend){
 return backend==Backend::Community2030?L"rtx20-30":backend==Backend::Community40?L"rtx40":nullptr;
}
// Unknown/new architectures stay on the official capability-checked path.
inline bool automaticCommunity(uint32_t vendor,std::wstring_view name,unsigned multiplier){
 return communityProfile(backendFor(vendor,name))!=nullptr;
}
}

