#pragma once
#include "engine/math/math.hpp"
#include <filesystem>
#include <span>
#include <vector>
#include <string>
namespace astra {
// Bits 0..7 hold printable ASCII. Bits 8..31 hold the foreground, in R,G,B order.
using Cell=U;
constexpr Cell space=32;
constexpr char code(Cell a){return char(a&255);}
inline V rgb(Cell a){return V{float((a>>8)&255),float((a>>16)&255),float(a>>24)}/255;}
inline U byteChannel(float f){return U(sat(f)*255+.5f);}
inline Cell pack(char ch,V c){return U(ch)|(byteChannel(c.x)<<8)|(byteChannel(c.y)<<16)|(byteChannel(c.z)<<24);}
struct Grid {
    int cols=0,rows=0;
    std::vector<Cell> cells;
    void reset(int width,int height);
    void verify()const;
    std::string text(bool crlf=false)const;
};
struct Glyph {
    F4 base; // code, normalized ink, center x/y
    F4 direction; // second moments, actual coverage
    std::array<float,12> mask{};
};
static_assert(sizeof(Glyph)==80);
struct Atlas {
    int width=0,height=0;
    float coverage=0;
    bool tight=false;
    std::vector<unsigned char> alpha;
    std::vector<Glyph> glyphs; // sorted by measured ink
    std::array<U,256> ramp{};
    std::string alphabet;
    void build(const std::filesystem::path& font,int w,int h,std::string chars="",bool tightFit=false);
    const unsigned char* glyph(char c)const{return alpha.data()+Size(c-32)*width*height;}
    std::uint64_t signature()const;
};
enum class Palette:U {Silver,Amber,Steel,Physical};
enum class Mapping:U {Density,Edges,Shape};
struct MappingOptions {
    Palette palette=Palette::Silver;
    Mapping mapping=Mapping::Shape;
    float exposure=1.35f,contrast=1.53f,edges=.34f,bloom=.078f,stability=.78f;
    bool uniformInk=false;
};
std::vector<unsigned char> raster(const Grid&,const Atlas&,int width,int height);
// Top-down Windows DIB pixels for the wallpaper surface. Reuse storage across paints.
void rasterBgrx(const Grid&,const Atlas&,int,int,std::vector<U>&);
void png(const std::filesystem::path&,std::span<const unsigned char>,int width,int height);
void binaryWrite(const std::filesystem::path&,std::span<const unsigned char>);
void textWrite(const std::filesystem::path&,const std::string&);
std::vector<unsigned char> readBytes(const std::filesystem::path&,Size maxBytes);
}
