#include "engine/core/path.hpp"
#include "grid.hpp"
#include <cstring>
#include <fstream>
#include <numeric>
#include <stb_truetype.h>
#include <stb_image_write.h>
namespace astra {
void Grid::reset(int w,int h){
    if(w<=0||h<=0||w>2048||h>1024||w*h>524288)throw std::runtime_error("Invalid grid dimensions");
    cols=w;rows=h;cells.assign(Size(w)*h,space);
}
void Grid::verify()const{
    if(cols<1||rows<1||cells.size()!=Size(cols)*rows)throw std::runtime_error("Malformed grid");
    for(Cell v:cells)if((v&255)<32||(v&255)>126)throw std::runtime_error("Non-ASCII scene cell");
}
std::string Grid::text(bool crlf)const{
    verify();std::string s;s.reserve(cells.size()+2*rows);
    for(int y=0;y<rows;++y){for(int x=0;x<cols;++x)s+=code(cells[y*cols+x]);if(crlf)s+='\r';s+='\n';}
    return s;
}
std::vector<unsigned char> readBytes(const std::filesystem::path& file,Size limit){
    std::ifstream in(file,std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("Cannot open "+paths::utf8(file));
    auto n=in.tellg();if(n<0||Size(n)>limit)throw std::runtime_error("Invalid size for "+paths::utf8(file));
    std::vector<unsigned char> b(static_cast<Size>(n));in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(b.data()),std::streamsize(n)))throw std::runtime_error("Cannot read "+paths::utf8(file));
    return b;
}
void binaryWrite(const std::filesystem::path& path,std::span<const unsigned char> data){
    std::ofstream out(path,std::ios::binary);
    out.write(reinterpret_cast<const char*>(data.data()),std::streamsize(data.size()));out.close();
    if(!out)throw std::runtime_error("Write failed for "+paths::utf8(path));
}
void textWrite(const std::filesystem::path& path,const std::string& text){
    binaryWrite(path,{reinterpret_cast<const unsigned char*>(text.data()),text.size()});
}
void Atlas::build(const std::filesystem::path& font,int w,int h,std::string chars,bool tightFit){
    tight=tightFit;
    if(w<5||h<9||w>96||h>160)throw std::runtime_error("Unsupported glyph dimensions (use 5x9 to 96x160)");
    if(chars.empty())for(int i=32;i<=126;++i)chars+=char(i);
    for(unsigned char v:chars)if(v<32||v>126)throw std::runtime_error("Glyph ramp must be printable ASCII");
    auto bytes=readBytes(font,8*1024*1024);
    stbtt_fontinfo info{};
    if(bytes.size()<1024||!stbtt_InitFont(&info,bytes.data(),0))throw std::runtime_error("Missing or invalid bundled font");
    int advance=0,bearing=0;stbtt_GetCodepointHMetrics(&info,'M',&advance,&bearing);
    // Center the printable subset optically. Fit capitals, descenders and punctuation
    // without borrowing pixels from either neighboring cell.
    int top=0,bottom=0,left=0,right=advance;
    for(int i=33;i<=126;++i){
        int x0,y0,x1,y1;stbtt_GetCodepointBox(&info,i,&x0,&y0,&x1,&y1);
        top=std::max(top,y1);bottom=std::min(bottom,y0);
        left=std::min(left,x0);right=std::max(right,x1);
    }
    float sy=(h-.6f)/float(top-bottom),sx=std::min((w-.15f)/float(right-left),sy*1.16f);
    float ox=(w-(right+left)*sx)*.5f,baseline=(h+(top+bottom)*sy)*.5f;
    // stbtt returns linear coverage. Compensate for the non-linear
    // foreground blend on a black 8-bit display, especially in small cells.
    std::array<unsigned char,256> inkCurve{};
    for(int i=0;i<256;++i)inkCurve[i]=static_cast<unsigned char>(.5f+255*std::pow(i/255.f,tight?(h<=18?.644f:.815f):(h<=18?.72f:.86f)));
    width=w;height=h;alpha.assign(95*w*h,0);
    glyphs.clear();alphabet=std::move(chars);coverage=0;
    for(int ch=33;ch<=126;++ch){
        int bx,by,bw,bh;
        float scaleY=sy,line=baseline;
        // In a dense optical print the empty descender rows of capitals
        // can band a smooth volume. Centre tall glyphs on their own ink
        // bounds, leaving punctuation and its baseline cues intact.
        if(tight){
            int x0,y0,x1,y1;
            stbtt_GetCodepointBox(&info,ch,&x0,&y0,&x1,&y1);
            if(y1-y0>.41f*(top-bottom)){
                scaleY=std::min(sy*1.416f,(h-.45f)/float(y1-y0));
                line=(h+(y1+y0)*scaleY)*.5f;
            }
        }
        stbtt_GetCodepointBitmapBoxSubpixel(&info,ch,sx,scaleY,ox,line,&bx,&by,&bw,&bh);
        int rw=bw-bx,rh=bh-by;if(rw<=0||rh<=0)throw std::runtime_error("Missing glyph");
        std::vector<unsigned char> tmp(rw*rh);
        stbtt_MakeCodepointBitmapSubpixel(&info,tmp.data(),rw,rh,rw,sx,scaleY,ox,line,ch);
        auto* image=alpha.data()+(ch-32)*w*h;
        for(int j=0;j<rh;++j)for(int i=0;i<rw;++i){
            int x=i+bx,y=j+by;
            if(x>=0&&y>=0&&x<w&&y<h)image[y*w+x]=inkCurve[tmp[j*rw+i]];
        }
        if(alphabet.find(char(ch))==std::string::npos)continue;
        Glyph g{};float cx=0,cy=0,xx=0,yy=0,xy=0,sum=0;
        std::array<int,12> count{};
        for(int y=0;y<h;++y)for(int x=0;x<w;++x){
            float fx=(x+.5f)/w,fy=(y+.5f)/h;
            int bin=std::min(3,int(fy*4))*3+std::min(2,int(fx*3));
            float ink=image[y*w+x]*(1.f/255);
            g.mask[bin]+=ink;++count[bin];
            fx=fx*2-1;fy=fy*2-1;sum+=ink;cx+=fx*ink;cy+=fy*ink;
            xx+=fx*fx*ink;yy+=fy*fy*ink;xy+=fx*fy*ink;
        }
        if(sum<.001f)continue;
        cx/=sum;cy/=sum;
        float a=sum/(w*h);coverage=std::max(coverage,a);
        g.base=F4(float(ch),a,cx,cy);
        g.direction=F4(xx/sum-cx*cx,yy/sum-cy*cy,xy/sum-cx*cy,a);
        float norm=0;
        for(int j=0;j<12;++j){g.mask[j]=g.mask[j]/std::max(count[j],1)-a;norm+=sq(g.mask[j]);}
        for(float& f:g.mask)f/=std::sqrt(norm+.00001f);
        glyphs.push_back(g);
    }
    if(glyphs.empty())throw std::runtime_error("Empty glyph dictionary");
    for(auto& g:glyphs)g.base.xyz.y/=coverage;
    std::sort(glyphs.begin(),glyphs.end(),[](const Glyph& a,const Glyph& b){
        return a.base.xyz.y!=b.base.xyz.y?a.base.xyz.y<b.base.xyz.y:a.base.xyz.x<b.base.xyz.x;
    });
    for(U i=0;i<256;++i){
        U best=0;
        for(U j=1;j<glyphs.size();++j)if(std::abs(glyphs[j].base.xyz.y-i/255.f)<std::abs(glyphs[best].base.xyz.y-i/255.f))best=j;
        ramp[i]=best;
    }
}
std::uint64_t Atlas::signature()const{
    std::uint64_t h=14695981039346656037ull;for(auto a:alpha)h=(h^a)*1099511628211ull;return h;
}
std::vector<unsigned char> raster(const Grid& grid,const Atlas& atlas,int w,int h){
    grid.verify();
    if(w<grid.cols*atlas.width||h<grid.rows*atlas.height||w>16384||h>16384||Size(w)*h>67108864)throw std::runtime_error("Canvas does not fit grid");
    std::vector<unsigned char> pixels(Size(w)*h*3);
    int dx=(w-grid.cols*atlas.width)/2,dy=(h-grid.rows*atlas.height)/2;
    for(int y=0;y<grid.rows;++y)for(int x=0;x<grid.cols;++x){
        Cell value=grid.cells[y*grid.cols+x];if(code(value)==' ')continue;
        const auto* alpha=atlas.glyph(code(value));
        for(int j=0;j<atlas.height;++j){
            auto* dst=pixels.data()+(Size(dy+y*atlas.height+j)*w+dx+x*atlas.width)*3;
            for(int i=0;i<atlas.width;++i){
                U t=*alpha++;
                *dst++=static_cast<unsigned char>((t*((value>>8)&255)+127)/255);
                *dst++=static_cast<unsigned char>((t*((value>>16)&255)+127)/255);
                *dst++=static_cast<unsigned char>((t*(value>>24)+127)/255);
            }
        }
    }
    return pixels;
}
void rasterBgrx(const Grid& grid,const Atlas& atlas,int w,int h,std::vector<U>& pixels){
    grid.verify();
    if(w<grid.cols*atlas.width||h<grid.rows*atlas.height||w>16384||h>16384||Size(w)*h>67108864)
        throw std::runtime_error("Wallpaper canvas does not fit grid");
    pixels.assign(Size(w)*h,0);
    const int dx=(w-grid.cols*atlas.width)/2,dy=(h-grid.rows*atlas.height)/2;
    for(int y=0;y<grid.rows;++y)for(int x=0;x<grid.cols;++x){
        Cell value=grid.cells[y*grid.cols+x];if(code(value)==' ')continue;
        const auto* alpha=atlas.glyph(code(value));
        U r=(value>>8)&255,g=(value>>16)&255,b=value>>24;
        for(int j=0;j<atlas.height;++j){
            auto* dst=pixels.data()+Size(dy+y*atlas.height+j)*w+dx+x*atlas.width;
            if(r==g&&g==b){
                for(int i=0;i<atlas.width;++i)*dst++=((r*(*alpha++)+127)/255)*0x10101;
            }else{
                for(int i=0;i<atlas.width;++i){
                    U t=*alpha++;
                    *dst++=((r*t+127)/255<<16)|((g*t+127)/255<<8)|((b*t+127)/255);
                }
            }
        }
    }
}
void png(const std::filesystem::path& path,std::span<const unsigned char> data,int w,int h){
    if(w<=0||h<=0||data.size()!=Size(w)*h*3)throw std::runtime_error("PNG dimensions mismatch");
    std::ofstream out(path,std::ios::binary);
    auto write=[](void* ptr,void* buf,int size){static_cast<std::ostream*>(ptr)->write(static_cast<const char*>(buf),size);};
    if(!out||!stbi_write_png_to_func(write,static_cast<std::ostream*>(&out),w,h,3,data.data(),w*3))throw std::runtime_error("PNG encoding failed: "+paths::utf8(path));
    out.close();if(!out)throw std::runtime_error("PNG write failed: "+paths::utf8(path));
}
}
