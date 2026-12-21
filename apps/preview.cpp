#include "app.hpp"
#include "engine/core/path.hpp"
#include "engine/platform/output.hpp"
#include <bit>
#include <fstream>
#include <iostream>
#include "engine/scene/hydrology_format.hpp"

namespace astra {
// This path is shared by the release tooling and the package installer. Never
// load a user-supplied DLL, font or poster. Ask the real scene for its cameras.
int describeScene(const Options& o) {
    using J=nlohmann::json;
    auto scene=buildScene(o);
    const auto& s=o.settings;
    J document={{"format","astra.descriptor"},{"version",1},{"base",o.project.base},
        {"name",scene.name},{"entry",scene.path(o.preset).id},
        {"cameras",J::array()},{"motion",scene.speed},{"stars",scene.stars},
        {"detail",o.generator.detail},{"forest",o.generator.forest},
        {"exposure",s.ascii.exposure},{"contrast",s.ascii.contrast},{"sun",s.sunScale},
        {"sky",s.skyScale},{"dense",o.dense},{"font",o.weight},
        {"triangles",scene.triangleCount()},{"instances",scene.objects.size()}};
    for(const auto& camera:scene.paths)
        document["cameras"].push_back({{"id",camera.id},{"name",camera.title},
            {"seconds",camera.seconds},{"moving",camera.keys.size()>1}});
    if(scene.hydrology.enabled)document["hydrology"]=format::hydrologyFields(scene.hydrology);
    const auto& c=scene.climate;
    if(c.enabled)document["weather"]={{"fog",c.fog},{"snow",c.snow},{"wind",c.wind},
        {"visibility",c.visibility},{"daylight",c.daylight},{"interval",c.interval},
        {"steps",c.steps},{"beacons",c.beacons},{"tracking",c.tracking},
        {"traffic",c.traffic},{"vegetation",c.vegetation},{"cloudBase",c.cloudBase}};
    auto data=document.dump(2)+"\n";
    if(o.output.empty())std::cout<<data;
    else publishText(o.output,data,o.overwrite);
    return 0;
}

// A thumbnail and its motion are the same data. One copy of the 95 glyph
// masks followed by native printable cells. Offline compression is optional.
// The wire format is little endian even on a big endian host.
int preview(Options o) {
    if(o.output.extension()!=".acells")throw std::runtime_error("Preview needs --output NAME.acells");
    Atlas font;
    o.makeAtlas(font);
    int w=o.width/font.width,h=o.height/font.height,n=std::max(o.frames,1);
    if(!w||!h||w>1024||h>512||o.width>4096||o.height>2304||n>360||
       std::uint64_t(w)*h*n*4>(64ull<<20))
        throw std::runtime_error("Preview exceeds the 4K, 360-frame or 64 MiB cell limit");
    Destination target(o.output,o.overwrite);
    std::ofstream stream(target.path(),std::ios::binary);
    stream.exceptions(std::ios::badbit|std::ios::failbit);
    stream.write("ASTRAPV1",8);
    auto word=[&](U value){
        for(int i=0;i<4;++i)stream.put(char(value>>(i*8)));
    };
    for(int value:{o.width,o.height,font.width,font.height,w,h,n,o.fps})word(U(value));
    stream.write(reinterpret_cast<const char*>(font.alpha.data()),std::streamsize(font.alpha.size()));
    Scene scene=buildScene(o);
    Session session(scene,o);
    Navigation nav(scene,o);
    float aspect=o.aspect?o.aspect:float(font.height)/font.width;
    for(int frame=0;frame<n;++frame){
        if(interrupted)return 130;
        if(frame)nav.update(scene,o,1./o.fps);
        auto out=session.frame(View(nav.camera,w,h,aspect),font,o.settings,nav.time,nav.phase(scene,o));
        out.grid.verify();
        if(!frame&&o.metadata){
            auto still=o.output;
            save(out.grid,font,o,still.replace_extension(".png"));
        }
        if constexpr(std::endian::native==std::endian::little)
            stream.write(reinterpret_cast<const char*>(out.grid.cells.data()),std::streamsize(w)*h*4);
        else for(Cell cell:out.grid.cells)word(cell);
    }
    stream.close();
    target.commit();
    std::cerr<<scene.name<<" | "<<n<<" ASCII preview frames at "<<w<<"x"<<h<<" cells\n";
    return 0;
}
}
