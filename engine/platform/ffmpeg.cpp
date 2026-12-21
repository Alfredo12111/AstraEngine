#include "ffmpeg.hpp"
#include <algorithm>
#include <mutex>
#include <vector>
#include <thread>
#include <atomic>
#include <system_error>
#include <cerrno>
#include <chrono>
#include <utility>
#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <spawn.h>
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif
namespace astra {
namespace {
namespace fs=std::filesystem;
std::vector<std::string> arguments(const Encoding& p){
    if(p.width<64||p.width>8192||p.height<64||p.height>8192||p.fps<1||p.fps>144||p.crf<0||p.crf>51)
        throw std::runtime_error("Invalid video settings");
    std::vector<std::string> a{"ffmpeg","-hide_banner","-loglevel","error","-nostdin","-nostats","-n",
        "-f","rawvideo","-pixel_format","rgb24","-video_size",std::to_string(p.width)+"x"+std::to_string(p.height),
        "-framerate",std::to_string(p.fps),"-i","pipe:0","-map","0:v:0","-an","-threads","4"};
    auto add=[&](std::initializer_list<std::string> options){a.insert(a.end(),options);};
    if(p.codec=="h264"||p.codec=="libx264"){
        if((p.width|p.height)&1)throw std::runtime_error("H.264 4:2:0 requires even output dimensions");
        add({"-c:v","libx264","-pix_fmt","yuv420p","-preset",p.steady?"fast":"veryfast","-crf",std::to_string(p.crf),
             "-colorspace","bt709","-color_primaries","bt709","-color_trc","bt709","-vf","scale=out_color_matrix=bt709"});
        if(p.steady)add({"-tune","film"});
    }else if(p.codec=="rgb"||p.codec=="libx264rgb"||p.codec=="lossless"){
        add({"-c:v","libx264rgb","-pix_fmt","rgb24","-preset","veryfast","-crf",p.codec=="lossless"?"0":std::to_string(p.crf)});
    }else if(p.codec=="h264-444"){
        add({"-c:v","libx264","-pix_fmt","yuv444p","-preset","veryfast","-crf",std::to_string(p.crf)});
    }else if(p.codec=="vp9"){
        add({"-c:v","libvpx-vp9","-pix_fmt","yuv444p","-b:v","0","-crf",std::to_string(p.crf),
            "-row-mt","1","-deadline","good","-cpu-used","4","-f","webm"});
    }else throw std::runtime_error("Unknown codec. Use h264, h264-444, rgb, lossless or vp9.");
    // Local wallpaper playback can seek to the final moov box. Avoid a
    // second full-file rewrite at close, especially for very large loops.
    if(p.codec!="vp9")add({"-f","mp4"});
    return a;
}
#ifdef _WIN32
struct Handle {
    HANDLE h=nullptr;
    ~Handle(){reset();}
    Handle()=default;
    Handle(const Handle&)=delete;
    void reset(HANDLE handle=nullptr){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);h=handle;}
};
void must(BOOL ok,const char* op){if(!ok)throw std::system_error(int(GetLastError()),std::system_category(),op);}
std::wstring quote(const std::wstring& arg){
    std::wstring line=L"\"";unsigned count=0;
    for(auto c:arg){
        if(c=='\\'){++count;continue;}
        if(c=='"')line.append(count+1,L'\\');
        line.append(count,L'\\');count=0;line+=c;
    }
    line.append(2*count,L'\\');line+=L'"';return line;
}
std::wstring encoder(){
    std::wstring paths(32768,L'\0');
    auto count=GetEnvironmentVariableW(L"PATH",paths.data(),DWORD(paths.size()));
    if(!count||count>=paths.size())throw std::runtime_error("Cannot read PATH to locate FFmpeg");
    paths.resize(count);std::wstring filename(32768,L'\0');
    DWORD n=SearchPathW(paths.c_str(),L"ffmpeg.exe",nullptr,DWORD(filename.size()),filename.data(),nullptr);
    if(!n||n>=filename.size())throw std::runtime_error("FFmpeg is required for video export. Put ffmpeg.exe on PATH.");
    filename.resize(n);return filename;
}
#else
struct Handle {
    int fd=-1;
    ~Handle(){reset();}
    Handle()=default;
    Handle(const Handle&)=delete;
    void reset(int handle=-1){if(fd>=0)::close(fd);fd=handle;}
};
#endif
}
#ifdef _WIN32
bool ffmpegAvailable(){
    try{(void)encoder();return true;}
    catch(const std::runtime_error&){return false;}
}
#endif
struct Movie::Impl {
    Handle input,errors;
    std::jthread reader;
    std::string log;
    std::atomic_bool cancelled=false;
    std::mutex childGuard;
    bool timedOut=false;
    std::size_t frameSize=0;
#ifdef _WIN32
    Handle child;
#else
    pid_t child=-1;
#endif
    void open(const fs::path& file,const Encoding& p){
        frameSize=std::size_t(p.width)*p.height*3;
        auto args=arguments(p);
        auto path=fs::absolute(file);
#ifdef _WIN32
        auto exe=encoder();
        std::wstring line=quote(exe);
        for(std::size_t i=1;i<args.size();++i)line+=L" "+quote(std::wstring(args[i].begin(),args[i].end()));
        line+=L" "+quote(path.wstring());
        Handle inChild,outChild;
        SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
        must(CreatePipe(&inChild.h,&input.h,&sa,1024*1024),"FFmpeg input pipe");
        must(CreatePipe(&errors.h,&outChild.h,&sa,4096),"FFmpeg log pipe");
        must(SetHandleInformation(input.h,HANDLE_FLAG_INHERIT,0),"input inheritance");
        must(SetHandleInformation(errors.h,HANDLE_FLAG_INHERIT,0),"log inheritance");
        SIZE_T bytes=0;
        InitializeProcThreadAttributeList(nullptr,1,0,&bytes);
        std::vector<unsigned char> block(bytes);
        auto list=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(block.data());
        must(InitializeProcThreadAttributeList(list,1,0,&bytes),"child attributes");
        struct Guard {LPPROC_THREAD_ATTRIBUTE_LIST ptr;~Guard(){DeleteProcThreadAttributeList(ptr);}} guard{list};
        HANDLE inherit[]{inChild.h,outChild.h};
        must(UpdateProcThreadAttribute(list,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,inherit,sizeof(inherit),nullptr,nullptr),"child handles");
        STARTUPINFOEXW info{};info.StartupInfo.cb=sizeof(info);
        info.StartupInfo.dwFlags=STARTF_USESTDHANDLES;info.lpAttributeList=list;
        info.StartupInfo.hStdInput=inChild.h;info.StartupInfo.hStdOutput=outChild.h;info.StartupInfo.hStdError=outChild.h;
        PROCESS_INFORMATION result{};
        must(CreateProcessW(exe.c_str(),line.data(),nullptr,nullptr,TRUE,EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW,
            nullptr,nullptr,&info.StartupInfo,&result),"FFmpeg process");
        child.reset(result.hProcess);CloseHandle(result.hThread);inChild.reset();outChild.reset();
#else
        args.push_back(path.string());std::vector<char*> argv;for(auto& a:args)argv.push_back(a.data());argv.push_back(nullptr);
        Handle inChild,outChild;
        auto pipeFor=[](Handle& r,Handle& w){
            int fds[2]{};
            if(pipe(fds)!=0)throw std::system_error(errno,std::generic_category(),"pipe");
            r.reset(fds[0]);w.reset(fds[1]);
            fcntl(r.fd,F_SETFD,FD_CLOEXEC);fcntl(w.fd,F_SETFD,FD_CLOEXEC);
        };
        pipeFor(inChild,input);pipeFor(errors,outChild);
        posix_spawn_file_actions_t actions;posix_spawn_file_actions_init(&actions);
        posix_spawn_file_actions_adddup2(&actions,inChild.fd,STDIN_FILENO);
        posix_spawn_file_actions_adddup2(&actions,outChild.fd,STDERR_FILENO);
        posix_spawn_file_actions_adddup2(&actions,outChild.fd,STDOUT_FILENO);
        std::signal(SIGPIPE,SIG_IGN);
        pid_t pid=-1;int result=posix_spawnp(&pid,argv.front(),&actions,nullptr,argv.data(),environ);
        posix_spawn_file_actions_destroy(&actions);
        if(result!=0)throw std::system_error(result,std::generic_category(),"Put ffmpeg on PATH");
        child=pid;inChild.reset();outChild.reset();
#endif
        reader=std::jthread([this](){
            char data[2048];
            for(;;){
#ifdef _WIN32
                DWORD n=0;if(!ReadFile(errors.h,data,sizeof(data),&n,nullptr)||n==0)break;
#else
                auto n=::read(errors.fd,data,sizeof(data));
                if(n<0&&errno==EINTR)continue;
                if(n<=0)break;
#endif
                if(log.size()<8192)log.append(data,std::size_t(n));
            }
        });
    }
    void abort()noexcept{
        if(cancelled.exchange(true))return;
        std::lock_guard lock(childGuard);
#ifdef _WIN32
        if(child.h)TerminateProcess(child.h,130);
#else
        // The file is still a private partial. Never signal a reaped PID.
        if(child>0)kill(child,SIGKILL);
#endif
    }
    int close(){
        input.reset();int rc=0;
#ifdef _WIN32
        if(child.h){
            auto wait=WaitForSingleObject(child.h,120000);
            if(wait!=WAIT_OBJECT_0){
                timedOut=wait==WAIT_TIMEOUT;
                abort();WaitForSingleObject(child.h,5000);
            }
            std::lock_guard lock(childGuard);
            DWORD value=1;GetExitCodeProcess(child.h,&value);rc=int(value);child.reset();
        }
#else
        auto limit=std::chrono::steady_clock::now()+std::chrono::seconds(120);
        for(;;){
            {
                std::lock_guard lock(childGuard);
                if(child<=0)break;
                int status=0;
                auto result=waitpid(child,&status,WNOHANG);
                if(result==child){
                    child=-1;
                    rc=WIFEXITED(status)?WEXITSTATUS(status):(WIFSIGNALED(status)?128+WTERMSIG(status):1);
                    break;
                }
                if(result<0&&errno!=EINTR){child=-1;rc=1;break;}
            }
            if(std::chrono::steady_clock::now()>limit){timedOut=true;abort();}
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
#endif
        if(reader.joinable())reader.join();
        errors.reset();return rc;
    }
    void push(std::span<const unsigned char> frame){
        if(frame.size()!=frameSize)throw std::runtime_error("Incorrect input frame size");
        while(!frame.empty()){
            if(cancelled)throw std::runtime_error("Encoding cancelled");
            std::size_t count=std::min(frame.size(),std::size_t(1<<20));
#ifdef _WIN32
            DWORD wrote=0;
            if(!WriteFile(input.h,frame.data(),DWORD(count),&wrote,nullptr)||!wrote){
#else
            auto wrote=::write(input.fd,frame.data(),count);
            if(wrote<0&&errno==EINTR)continue;
            if(wrote<=0){
#endif
                close();throw std::runtime_error("FFmpeg pipe closed. "+log);
            }
            frame=frame.subspan(std::size_t(wrote));
        }
    }
    ~Impl(){abort();close();}
};
Movie::Movie(const std::filesystem::path& file,const Encoding& options):process(std::make_unique<Impl>()){
    process->open(file,options);
}
Movie::~Movie()=default;
void Movie::write(std::span<const unsigned char> rgb){process->push(rgb);}
void Movie::finish(){
    int rc=process->close();
    if(process->timedOut)throw std::runtime_error("FFmpeg timed out while closing the video. "+process->log);
    if(process->cancelled)throw std::runtime_error("Video export cancelled");
    if(rc!=0)throw std::runtime_error("FFmpeg exited with code "+std::to_string(rc)+". "+process->log);
}
void Movie::cancel()noexcept{process->abort();}
}
