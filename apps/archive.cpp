#include "library.hpp"
#include "engine/platform/output.hpp"
#include "engine/scene/json_tools.hpp"
#include <iostream>

namespace astra {
using namespace format;
namespace {
std::string encode(const Grid& grid,const Atlas& atlas,const Options& o){
    grid.verify();
    J glyphs=J::array(),inkRows=J::array();
    constexpr char hex[]="0123456789abcdef";
    for(int y=0;y<grid.rows;++y){
        std::string row,inkHex;row.reserve(grid.cols);inkHex.reserve(6*grid.cols);
        for(int x=0;x<grid.cols;++x){
            auto cell=grid.cells[y*grid.cols+x];row+=code(cell);
            for(int i=8;i<=24;i+=8){
                inkHex+=hex[(cell>>(i+4))&15];inkHex+=hex[(cell>>i)&15];
            }
        }
        glyphs.push_back(std::move(row));inkRows.push_back(std::move(inkHex));
    }
    J data={{"format","astra.ascii"},{"version",1},{"columns",grid.cols},{"rows",grid.rows},{"width",o.width},{"height",o.height},
        {"family","JetBrains Mono 2.304"},{"font",o.weight},{"glyphWidth",atlas.width},{"glyphHeight",atlas.height},
        {"atlas",std::to_string(atlas.signature())},{"background","000000"},
        {"text",std::move(glyphs)},{"rgb",std::move(inkRows)}};
    if(atlas.tight)data["tight"]=true;
    return data.dump(1)+"\n";
}
Grid decode(const J& j,Options& o,Atlas& atlas){
    require(string(j,"format","","",true)=="astra.ascii"&&integer(j,"version",0,"",1,1)==1,"/","expected astra.ascii version 1");
    require(string(j,"background","","",true)=="000000","/background","expected true black");
    o.weight=string(j,"font","","",true);
    require(o.weight=="Regular"||o.weight=="Medium"||o.weight=="Bold"||o.weight=="ExtraBold","/font","unknown font");
    auto dim=[&](const char* k,int low,int high){
        require(j.contains(k),std::string("/")+k,"required");return integer(j,k,low,"",low,high);
    };
    int w=dim("columns",1,2048),h=dim("rows",1,1024);
    o.width=dim("width",1,16384);o.height=dim("height",1,16384);o.glyphW=dim("glyphWidth",5,96);o.glyphH=dim("glyphHeight",9,160);
    require(w*o.glyphW<=o.width&&h*o.glyphH<=o.height&&Size(o.width)*o.height<=67108864,"/","invalid raster dimensions");
    o.tight=boolean(j,"tight",false,"");
    atlas.build(o.font(),o.glyphW,o.glyphH,"",o.tight);
    require(string(j,"atlas","","",true)==std::to_string(atlas.signature()),"/atlas","font mask mismatch");
    const auto& rows=array(j,"text",h);const auto& colors=array(j,"rgb",h);
    require(int(rows.size())==h&&int(colors.size())==h,"/text","invalid row count");
    auto digit=[](char c)->U{
        if(c>='0'&&c<='9')return U(c-'0');
        if(c>='a'&&c<='f')return U(c-'a'+10);
        if(c>='A'&&c<='F')return U(c-'A'+10);
        throw std::runtime_error("/rgb: invalid color digit");
    };
    Grid grid;grid.reset(w,h);
    for(int y=0;y<h;++y){
        std::string row=rows[y].get<std::string>(),inkHex=colors[y].get<std::string>();
        require(int(row.size())==w&&int(inkHex.size())==6*w,"/text/"+std::to_string(y),"invalid width");
        for(int x=0;x<w;++x){
            Cell v=static_cast<unsigned char>(row[x]);
            for(int k=0;k<3;++k){
                auto i=x*6+2*k;
                v|=(digit(inkHex[i])*16+digit(inkHex[i+1]))<<(8+8*k);
            }
            grid.cells[y*w+x]=v;
        }
    }
    grid.verify();return grid;
}
}
void save(const Grid& grid,const Atlas& atlas,const Options& o,const fs::path& file){
    Destination mainFile(file,o.overwrite);
    auto ext=file.extension();
    grid.verify();
    if(ext==".txt")textWrite(mainFile.path(),grid.text());
    else if(ext==".ans")textWrite(mainFile.path(),ansi(grid,o.colors==Colors::Auto?Colors::True:o.colors));
    else if(ext==".json")textWrite(mainFile.path(),encode(grid,atlas,o));
    else if(ext==".png")png(mainFile.path(),raster(grid,atlas,o.width,o.height),o.width,o.height);
    else throw std::runtime_error("Expected .txt, .ans, .png or .json output");
    if(o.metadata&&ext==".png"){
        auto base=file;base.replace_extension();
        Destination meta(fs::path(base)+=".grid.json",o.overwrite),txt(fs::path(base)+=".txt",o.overwrite);
        textWrite(meta.path(),encode(grid,atlas,o));textWrite(txt.path(),grid.text());
        meta.commit();txt.commit();
    }
    mainFile.commit();
}
Grid readGrid(const fs::path& file,Options& options,Atlas& atlas){
    return decode(parse(load(file,8<<20),utf8(file)),options,atlas);
}
int replay(Options options){
    if(options.input.empty())throw std::runtime_error("Set --input to a .grid.json file");
    Atlas atlas;Grid g=readGrid(options.input,options,atlas);
    if(options.output.empty())std::cout<<g.text();
    else save(g,atlas,options,options.output);
    return 0;
}
}
