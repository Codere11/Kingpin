#pragma once
#include <fstream>
#include <string>
#include <cstdint>
inline void swrite(std::ostream&o,const void*p,size_t n){o.write((const char*)p,(std::streamsize)n);}
inline void sread(std::istream&i,void*p,size_t n){i.read((char*)p,(std::streamsize)n);}
template<class T> inline void wpod(std::ostream&o,const T&v){swrite(o,&v,sizeof(T));}
template<class T> inline void rpod(std::istream&i,T&v){sread(i,&v,sizeof(T));}
inline void wstr(std::ostream&o,const std::string&s){uint32_t n=(uint32_t)s.size();wpod(o,n);swrite(o,s.data(),s.size());}
inline std::string rstr(std::istream&i){uint32_t n=0;rpod(i,n);std::string s(n,' ');if(n)sread(i,&s[0],n);return s;}
