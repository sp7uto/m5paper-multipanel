#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <vector>

namespace aprskiss {
using Bytes=std::vector<uint8_t>;
class Decoder {
  Bytes b; bool active=false,escaped=false,bad=false;
public:
  void reset(){b.clear();active=escaped=bad=false;}
  template<class F> void feed(const uint8_t* p,size_t n,F emit){
    for(size_t i=0;i<n;i++){
      uint8_t c=p[i];
      if(c==0xc0){
        if(active&&!bad&&!escaped&&b.size()>1&&b[0]==0)emit(b.data()+1,b.size()-1);
        b.clear();active=true;escaped=bad=false;continue;
      }
      if(!active||bad)continue;
      if(escaped){escaped=false;if(c==0xdc)c=0xc0;else if(c==0xdd)c=0xdb;else{bad=true;continue;}}
      else if(c==0xdb){escaped=true;continue;}
      if(b.size()>=512){bad=true;continue;}b.push_back(c);
    }
  }
};
inline Bytes encode(const Bytes& ax){
  Bytes out={0xc0,0};
  for(auto c:ax){if(c==0xc0){out.push_back(0xdb);out.push_back(0xdc);}else if(c==0xdb){out.push_back(0xdb);out.push_back(0xdd);}else out.push_back(c);}
  out.push_back(0xc0);return out;
}
inline bool address(const uint8_t* p,std::string& out){
  out.clear();bool pad=false;
  for(int i=0;i<6;i++){
    if(p[i]&1)return false;
    char c=p[i]>>1;
    if(c==' '){pad=true;continue;}
    if(pad||!((c>='A'&&c<='Z')||(c>='0'&&c<='9')))return false;
    out+=c;
  }
  if(out.empty())return false;
  unsigned s=(p[6]>>1)&15;if(s)out+="-"+std::to_string(s);
  return true;
}
inline bool decodeUi(const uint8_t* p,size_t n,std::string& text){
  if(n<16||(p[6]&1))return false;
  std::string dst,src,a;if(!address(p,dst)||!address(p+7,src))return false;
  text=src+">"+dst;size_t off=14;bool last=p[13]&1;
  for(int i=0;!last&&i<8;i++){
    if(off+7>n||!address(p+off,a))return false;
    text+=","+a;if(p[off+6]&128)text+="*";last=p[off+6]&1;off+=7;
  }
  if(!last||off+2>n||p[off]!=0x03||p[off+1]!=0xf0)return false;
  text+=":";text.append(reinterpret_cast<const char*>(p+off+2),n-off-2);return true;
}
inline bool putAddress(Bytes& out,const std::string& call,bool last){
  size_t split=call.find('-');std::string base=call.substr(0,split);unsigned ssid=0;
  if(base.empty()||base.size()>6)return false;
  if(split!=std::string::npos){
    auto s=call.substr(split+1);if(s.empty()||s.size()>2)return false;
    for(char c:s){if(c<'0'||c>'9')return false;ssid=ssid*10+c-'0';}if(ssid>15)return false;
  }
  for(char c:base)if(!((c>='A'&&c<='Z')||(c>='0'&&c<='9')))return false;
  for(size_t i=0;i<6;i++)out.push_back((i<base.size()?base[i]:' ')<<1);
  out.push_back(0x60|(ssid<<1)|(last?1:0));return true;
}
inline bool message(const std::string& src,const std::string& to,const std::string& body,Bytes& out){
  out.clear();Bytes tmp,check;
  if(!putAddress(check,to,true)||to.size()>9||body.empty()||body.size()>67)return false;
  for(unsigned char c:body)if(c<32||c>126)return false;
  if(!putAddress(tmp,"APRS",false)||!putAddress(tmp,src,true))return false;
  tmp.push_back(3);tmp.push_back(0xf0);
  std::string info=":"+to+std::string(9-to.size(),' ')+":"+body;
  tmp.insert(tmp.end(),info.begin(),info.end());out=encode(tmp);return true;
}
}
