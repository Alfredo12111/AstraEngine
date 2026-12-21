#include "engine/core/path.hpp"
#include "export.hpp"
#include "studio_link.hpp"
#include "engine/platform/ffmpeg.hpp"
#include "engine/platform/win_video.hpp"
#include "engine/platform/output.hpp"
#include <deque>
#include <iostream>
#include <iomanip>
namespace astra {
double phaseFor(const Path& path,double value){
    double u=value-std::floor(value);
    return path.closed?u:.5-.5*std::cos(u*6.283185307179586);
}
namespace {
// Two histories sample the same instants. Keep at most 24 MiB of packed
// ASCII, never framebuffers, even when a huge character grid is requested.
int preRoll(const Options& o,int count,int cols,int rows){
    if(!o.loop||!o.loopHistory||o.settings.temporal<=0||!o.settings.reprojection)return 0;
    int limit=int((24u<<20)/(sizeof(Cell)*Size(std::max(1,cols))*Size(std::max(1,rows))));
    return std::min({o.loopHistory,limit,count/3});
}
void submitSample(const Options& o,Session& session,const Atlas& atlas,const Path& path,
                  int cols,int rows,int expected,int number,int history,bool diagnostic=false){
    double seconds=double(expected)/o.fps;
    double t=double(number)/o.fps+o.time;
    double cycle=o.loop?double(number%expected)/expected+o.time/seconds:t/path.seconds;
    float phase=o.loop?float(cycle-std::floor(cycle)):-1;
    auto camera=path.sample(o.tour?(o.loop?phaseFor(path,cycle):cycle):0);
    if(o.eye)camera.eye=*o.eye;
    if(o.target)camera.target=*o.target;
    if(o.up)camera.up=*o.up;
    if(o.fov)camera.fov=o.fov;
    if(o.ortho)camera.ortho=o.ortho;
    Settings quality=o.settings;
    if(o.loop){
        quality.fixedNoise=true;
        if(!history){
            int distance=std::min(number,expected-number);
            float gain=smooth(0.f,float(std::clamp(expected/10,1,12)),float(distance));
            quality.temporal*=gain;quality.ascii.stability*=gain;
            if(distance==0)session.cut=true;
        }
    }
    session.submit(View(camera,cols,rows,o.aspect),atlas,quality,t,phase,diagnostic,float(seconds));
}
class Encoder {
    const Atlas& atlas;
    Encoding output;
    std::unique_ptr<Movie> movie;
    fs::path destination;
    std::mutex guard;
    std::condition_variable cv;
    std::deque<Grid> queue;
    std::exception_ptr error;
    bool ended=false,stop=false;
    std::jthread thread;
    template<class Writer> void consume(Writer& writer){
        for(;;){
            std::unique_lock lock(guard);
            cv.wait(lock,[&]{return !queue.empty()||stop||ended;});
            if(stop)return;
            if(queue.empty()&&ended)break;
            auto g=std::move(queue.front());queue.pop_front();lock.unlock();cv.notify_all();
            auto rgb=raster(g,atlas,output.width,output.height);writer.write(rgb);++written;
        }
        writer.finish();finished=true;
    }
    void work()noexcept{
        try{
#ifdef _WIN32
            if(!movie){
                WindowsMovie native(destination,output);
                consume(native);
                return;
            }
#endif
            consume(*movie);
        }catch(...){
            std::lock_guard lock(guard);error=std::current_exception();cv.notify_all();
        }
    }
public:
    std::atomic<int> written{0};
    std::atomic<bool> finished{false};
    Encoder(const Atlas& a,const Options& o,const fs::path& file):atlas(a),output{o.width,o.height,o.fps,o.crf,o.codec,o.loop&&o.loopHistory>0},destination(file){
#ifdef _WIN32
        bool windows=o.codec=="win-h264"||(o.codec=="h264"&&!ffmpegAvailable());
        if(windows)std::cerr<<"Encoding H.264 with Windows Media Foundation\n";
        else
#endif
        movie=std::make_unique<Movie>(file,output);
        thread=std::jthread([this]{work();});
    }
    ~Encoder(){
        {std::lock_guard lock(guard);stop=true;}
        cv.notify_all();
        if(!finished&&movie)movie->cancel();
        if(thread.joinable())thread.join();
    }
    bool full(){
        std::unique_lock lock(guard);
        if(queue.size()>=3)cv.wait_for(lock,std::chrono::milliseconds(2));
        if(error)std::rethrow_exception(error);
        return queue.size()>=3;
    }
    void send(const Grid& g,bool last){
        std::lock_guard lock(guard);
        if(error)std::rethrow_exception(error);
        queue.push_back(g);ended=last;cv.notify_one();
    }
};
}
Output loopStill(const Options& o,Session& session,const Atlas& atlas,bool diagnostic){
    int cols=o.cols?o.cols:o.width/o.glyphW,rows=o.rows?o.rows:o.height/o.glyphH;
    int n=o.frames?o.frames:int(std::round(session.loopSeconds*o.fps));
    if(n<1)throw std::runtime_error("Loop requires at least one frame");
    int history=preRoll(o,n,cols,rows);
    auto& path=session.data.path(o.preset);
    session.cut=true;
    for(int i=n-history;i<n;++i){
        if(interrupted)throw std::runtime_error("Loop pre-roll cancelled");
        submitSample(o,session,atlas,path,cols,rows,n,i,history);
        session.renderer->take();
    }
    submitSample(o,session,atlas,path,cols,rows,n,0,history,diagnostic);
    auto frame=session.renderer->take();frame.stats.poseMs=session.poseMs;
    return frame;
}
struct Export::Impl {
    Options o;
    Session& session;
    Atlas atlas;
    Destination dest;
    const Path& path;
    std::unique_ptr<Encoder> encoder;
    int expected=0,delivered=0,sent=0,cols=0,rows=0;
    Grid first,recent;
    std::vector<Grid> head;
    int history=0,recheck=0;
    bool done=false;
    double renderMs=0;
    Clock::time_point start=Clock::now();
    Impl(Options opts,Session& live):o(std::move(opts)),session(live),dest(o.output,o.overwrite),path(live.data.path(o.preset)){
        if(o.output.extension()!=(o.codec=="vp9"?".webm":".mp4"))throw std::runtime_error("Select .mp4 for H.264 or .webm for VP9");
        double duration=o.duration>0?o.duration:(o.loop&&o.loopHistory?double(path.seconds):30.);
        expected=o.frames?o.frames:int(std::round(duration*o.fps));
        if(expected<1||expected>518400)throw std::runtime_error("Video frame count outside 1 to 518400");
        atlas.build(o.font(),o.glyphW,o.glyphH,o.ramp);
        cols=o.cols?o.cols:o.width/o.glyphW;rows=o.rows?o.rows:o.height/o.glyphH;
        if(cols*o.glyphW>o.width||rows*o.glyphH>o.height||!cols||!rows)throw std::runtime_error("Glyph grid does not fit movie");
        if(o.aspect==0)o.aspect=float(o.glyphH)/o.glyphW;
        if(o.colors==Colors::Mono)o.settings.ascii.uniformInk=true;
        history=preRoll(o,expected,cols,rows);
        head.reserve(history);
        if(history)std::cerr<<"Circular pre-roll of "<<history<<" frames\n";
        session.renderer->drain();session.cut=true;
        encoder=std::make_unique<Encoder>(atlas,o,dest.path());
    }
    ~Impl(){
        try{session.renderer->drain();}catch(...){}
        session.cut=true;
    }
    void submit(int number){
        submitSample(o,session,atlas,path,cols,rows,expected,number,history);
    }
    void join(Grid& grid,int i){
        // Select whole cells traced at this exact time from either history.
        // A stable threshold distributes the handoff over the final second.
        // No two times, letters, colors or pixel buffers are interpolated.
        auto& primed=head[Size(i)];
        float weight=history<2?1.f:smooth(0.f,float(history-1),float(i));
        for(U k=0;k<grid.cells.size();++k)
            if(weight>=1||uniform(hash32(k^0x17ab9341u))<weight)grid.cells[k]=primed.cells[k];
    }
    bool tick(){
        if(done)return true;
        if(encoder->full())return false;
        auto& device=*session.renderer;
        if(int(head.size())<history){
            auto t=Clock::now();
            submit(expected-history+int(head.size()));
            head.push_back(device.take().grid);head.back().verify();
            renderMs+=ms(t);return false;
        }
        if(delivered<expected){
            auto t=Clock::now();
            while(sent<expected&&device.pending()<device.slots())submit(sent++);
            auto output=device.take();renderMs+=ms(t);
            recent=std::move(output.grid);recent.verify();
            if(!delivered&&o.loop)first=recent;
            if(history&&delivered>=expected-history)join(recent,delivered-expected+history);
            encoder->send(recent,++delivered==expected);
            if(delivered==expected&&o.loop)return false;
        }else if(o.loop&&recheck<=history){
            // Independently reproduce the history and trace T, a frame
            // used only for verification. The encoded interval is [0,T).
            auto t=Clock::now();
            if(!recheck)session.cut=true;
            if(recheck<history){
                submit(expected-history+recheck);
                auto copy=device.take();
                const auto& anchor=head[Size(recheck)];
                if(copy.grid.cells!=anchor.cells){
                    if(copy.grid.cells.size()!=anchor.cells.size())
                        throw std::runtime_error("Circular history grid dimensions changed");
                    Size count=0,k=0;
                    for(Size i=0;i<anchor.cells.size();++i)if(copy.grid.cells[i]!=anchor.cells[i]){
                        if(!count)k=i;
                        ++count;
                    }
                    throw std::runtime_error("Circular history disagrees at frame "+std::to_string(recheck)+
                        " in "+std::to_string(count)+" cells, first at "+std::to_string(k%cols)+","+
                        std::to_string(k/cols)+" with values "+std::to_string(copy.grid.cells[k])+
                        " / "+std::to_string(anchor.cells[k]));
                }
            }else{
                submit(expected);
                auto endpoint=device.take();
                Size discrepancies=0;
                for(Size i=0;i<first.cells.size();++i)if(first.cells[i]!=endpoint.grid.cells[i])++discrepancies;
                if(discrepancies)throw std::runtime_error("Loop endpoint mismatch in "+std::to_string(discrepancies)+" cells");
                std::cerr<<"Verified periodic endpoint across "<<first.cells.size()<<" cells (glyph and RGB).\n";
            }
            ++recheck;renderMs+=ms(t);return false;
        }
        if(!encoder->finished){
            if(delivered==expected)std::this_thread::sleep_for(std::chrono::milliseconds(2));
            return false;
        }
        if(encoder->written!=expected)throw std::runtime_error("Encoder input frame count mismatch");
        dest.commit();done=true;return true;
    }
};
Export::Export(Options opts,Session& session):data(std::make_unique<Impl>(std::move(opts),session)){}
Export::~Export()=default;
bool Export::tick(){return data->tick();}
const Grid& Export::preview()const{return data->recent;}
const Atlas& Export::font()const{return data->atlas;}
ExportProgress Export::progress()const{
    return {data->expected,data->sent,data->encoder->written.load(),ms(data->start),data->renderMs};
}
int exportVideo(const Options& o,Session& session){
    Export render(o,session);
    auto info=render.progress();
    std::cerr<<"Exporting "<<info.total<<" frames at "<<o.width<<"x"<<o.height<<" and "<<o.fps<<" fps, "<<o.codec
        <<(o.loop?", periodic":", independent time")<<"\n";
    double prior=-1000;
    while(!interrupted){
        if(shellipc::command()=="stop")break;
        bool done=render.tick();info=render.progress();
        if(info.elapsed-prior>1000||done){
            shellipc::progress(info.encoded,info.total);
            std::cerr<<std::fixed<<std::setprecision(1)<<"  "<<100.*info.encoded/info.total<<"%  "<<info.encoded<<"/"<<info.total<<"  "
                <<1000.*info.encoded/std::max(info.elapsed,.1)<<" encoded fps\n";prior=info.elapsed;
        }
        if(done){
            std::cerr<<"Published "<<paths::utf8(o.output)<<" in "<<info.elapsed/1000<<" s. Rendering and readback took "<<info.renderMs/1000<<" s.\n";
            return 0;
        }
    }
    std::cerr<<"Video export cancelled\n";return 130;
}
}
