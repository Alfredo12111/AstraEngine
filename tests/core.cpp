#include "apps/capture.hpp"
#include "engine/geometry/builder.hpp"
#include "engine/core/jobs.hpp"
#include "engine/core/performance.hpp"
#include <iostream>
#include "engine/render/cpu/bvh.hpp"
#include "engine/render/render.hpp"
using namespace astra;
static int checks=0;
#define CHECK(x) do{++checks;if(!(x))throw std::runtime_error(std::string(__FILE__)+":"+std::to_string(__LINE__)+" " #x);}while(false)
int main()try{
    {
        Meter meter;
        CHECK(meter.snapshot().maximum==0);
        meter.push(340);meter.push(2);meter.push(3);meter.push(1);
        auto small=meter.snapshot();
        CHECK(small.average==meter.avg()&&small.median==2.5&&small.p95<340&&small.p95>285);
        for(int k=0;k<180;++k)meter.push(10);
        auto steady=meter.snapshot();
        CHECK(meter.samples.size()==180&&steady.average==10&&steady.p95==10&&meter.fps()==100);
    }
    M t=move({4,3,-12})*rz(.91f)*ry(1.5f)*scale({1,5,1.4f});
    V p{3,1,5};CHECK(length(t.inverse().point(t.point(p))-p)<.0001f);
    for(float ortho:{0.f,12.f}){
        Camera cam{{7,12,22},{1,1,1},{0,1,0},57,ortho};
        View v(cam,180,50,1.8f);auto ray=v.ray(76.3f,7.1f);
        V q=v.project(ray.o+ray.d*5);
        CHECK(std::abs(q.x-76.3f)<.0001f&&std::abs(q.y-7.1f)<.0001f);
        CHECK(std::abs(v.halfX/v.halfY-2)<.0001f);
    }
    Jobs jobs(4);std::atomic<int> done{0};
    jobs.parallel(50,[&](int){++done;});CHECK(done==50);
    bool caught=false;try{jobs.parallel(20,[](int i){if(i==1)throw std::runtime_error("sample failure");});}catch(...){caught=true;}
    CHECK(caught);
    Scene s=studio();Pose pose;View view(s.path("").keys.front(),130,52,1.8f);
    pose.evaluate(s,view,0);CHECK(pose.draws.size()==2&&pose.represented>1000);
    Atlas font;font.build("assets/fonts/JetBrainsMono-Regular.ttf",10,18);CHECK(font.glyphs.size()==94);
    Grid grid;grid.reset(95,1);
    for(int i=0;i<95;++i)grid.cells[i]=pack(char(i+32),V(1));
    auto pixels=raster(grid,font,950,18);CHECK(grid.text().size()==96);
    {
        auto tinted=grid;std::vector<U> dib;
        for(int pass=0;pass<2;++pass){
            rasterBgrx(tinted,font,958,25,dib);
            auto reference=raster(tinted,font,958,25);
            CHECK(dib.size()*3==reference.size());
            for(Size i=0;i<dib.size();++i)
                CHECK(dib[i]==(U(reference[i*3])<<16|U(reference[i*3+1])<<8|U(reference[i*3+2])));
            for(int i=0;i<95;++i)tinted.cells[i]=pack(char(i+32),{.62f,.28f,.13f});
        }
    }
    for(int y=0;y<18;y++)for(int x=0;x<950;x++)CHECK(pixels[(y*950+x)*3]==font.glyph(char(x/10+32))[y*10+x%10]);
    {
        // Exercise ordering under rapid captures and mutate the source after
        // submission. Queued images must use the submitted atlas and cells.
        const auto dir=fs::temp_directory_path()/("Astra-captures-"+std::to_string(Clock::now().time_since_epoch().count()));
        CHECK(fs::create_directory(dir));
        struct Scratch {
            fs::path path;
            ~Scratch(){
                std::error_code ec;
                for(auto f:{"original.png","original.txt","original.grid.json","sequence.txt",
                           "close.png","close.txt","close.grid.json","ref.png"})
                    fs::remove(path/f,ec);
                fs::remove(path,ec);
            }
        } clean{dir};
        LiveCaptures shots;
        Options shot;shot.weight="Regular";shot.metadata=true;
        auto a=font;
        auto g=grid;
        const auto image=dir/"original.png",ordered=dir/"sequence.txt";
        shots.submit(g,a,shot,950,18,image);
        a.alpha.assign(a.alpha.size(),0);
        shot.overwrite=true;
        for(int i=0;i<10;++i){
            g.cells[0]=pack(char('0'+i),V(1));
            shots.submit(g,a,shot,950,18,ordered);
        }
        std::string note="Saving "+paths::utf8(ordered);
        shots.finish();
        CHECK(shots.poll(note)&&note=="Saved "+paths::utf8(ordered));
        CHECK(!shots.poll(note));
        CHECK(fs::exists(dir/"original.grid.json")&&fs::exists(dir/"original.txt"));
        png(dir/"ref.png",pixels,950,18);
        CHECK(readBytes(image,1<<20)==readBytes(dir/"ref.png",1<<20));
        auto data=readBytes(ordered,1<<20);
        CHECK(std::string(data.begin(),data.end())==g.text());
        shot.overwrite=false;
        LiveCaptures invalid;
        invalid.submit(g,font,shot,950,18,image);
        invalid.finish();
        CHECK(invalid.poll(note)&&note.starts_with("Capture failed"));
        LiveCaptures required;
        required.submit(g,font,shot,950,18,ordered,true);
        required.finish();
        bool reported=false;
        try{required.poll(note);}catch(const std::runtime_error&){reported=true;}
        CHECK(reported);
        CHECK(readBytes(ordered,1<<20)==data);
        {
            LiveCaptures drain;
            drain.submit(grid,font,shot,950,18,dir/"close.png");
        }
        CHECK(readBytes(dir/"close.png",1<<20)==readBytes(image,1<<20));
        for(const auto& file:fs::directory_iterator(dir))
            CHECK(paths::utf8(file.path().filename()).find(".partial-")==std::string::npos);
    }
    CpuAccel rays(s,jobs);rays.update(pose);
    Ray center{{0,0,1},{0,0,-1}};auto hit=rays.closest(center);CHECK(hit&&hit.t>4.5f&&hit.t<5);
    CHECK(!rays.occluded(center,4.5f)&&rays.occluded(center,5.f));
    CHECK(dot(rays.surface(center,hit).n,center.d)<0);
    std::cout<<"Passed "<<checks<<" checks\n";return 0;
}catch(std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
