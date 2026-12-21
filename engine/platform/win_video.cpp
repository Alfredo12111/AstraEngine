#include "win_video.hpp"
#ifdef _WIN32
#include <algorithm>
#include <cmath>
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#include <bit>
#include <stdexcept>
#include <sstream>

namespace astra {
namespace {
using Microsoft::WRL::ComPtr;
void check(HRESULT result,const char* operation) {
    if(SUCCEEDED(result))return;
    std::ostringstream text;
    text<<"Windows video export could not "<<operation<<" (0x"<<std::hex<<unsigned(result)
        <<"). Try a smaller MP4 or install FFmpeg on PATH.";
    throw std::runtime_error(text.str());
}
struct Module {
    HMODULE handle;
    explicit Module(LPCWSTR name):handle(LoadLibraryExW(name,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32)){
        if(!handle)throw std::runtime_error(
            "MP4 needs the Windows Media Feature Pack or FFmpeg on PATH. Still exports are available.");
    }
    ~Module(){FreeLibrary(handle);}
    Module(const Module&)=delete;
    template<class Fn> Fn get(const char* name)const{
        auto address=GetProcAddress(handle,name);
        if(!address)throw std::runtime_error("This Windows media component is unavailable. Use FFmpeg on PATH.");
        return std::bit_cast<Fn>(address);
    }
};
// All COM objects live exclusively on the export thread, including when
// a job is cancelled or the writer fails while draining the last frames.
struct Platform {
    Module base{L"mfplat.dll"}, sinks{L"mfreadwrite.dll"};
    decltype(&MFStartup) start=base.get<decltype(start)>("MFStartup");
    decltype(&MFShutdown) shutdown=base.get<decltype(shutdown)>("MFShutdown");
    decltype(&MFCreateAttributes) attributes=base.get<decltype(attributes)>("MFCreateAttributes");
    decltype(&MFCreateMediaType) type=base.get<decltype(type)>("MFCreateMediaType");
    decltype(&MFCreateMemoryBuffer) buffer=base.get<decltype(buffer)>("MFCreateMemoryBuffer");
    decltype(&MFCreateSample) sample=base.get<decltype(sample)>("MFCreateSample");
    decltype(&MFCreateSinkWriterFromURL) open=sinks.get<decltype(open)>("MFCreateSinkWriterFromURL");
    Platform(){
        check(CoInitializeEx(nullptr,COINIT_MULTITHREADED),"initialize the encoding thread");
        HRESULT result=start(MF_VERSION,MFSTARTUP_NOSOCKET);
        if(FAILED(result))CoUninitialize();
        check(result,"initialize Media Foundation");
    }
    ~Platform(){shutdown();CoUninitialize();}
};

// Convert the actual glyph raster directly to top-down limited-range
// BT.709 NV12. Averaging each 2x2 quad avoids tinting fine character edges.
void convert(std::span<const unsigned char> rgb,BYTE* dest,int width,int height){
    BYTE* uv=dest+width*height;
    for(int y=0;y<height;y+=2){
        for(int x=0;x<width;x+=2){
            int red=0,green=0,blue=0;
            for(int j=0;j<2;++j){
                int row=(y+j)*width+x;
                for(int i=0;i<2;++i){
                    int index=3*(row+i);
                    int r=rgb[index],g=rgb[index+1],b=rgb[index+2];
                    red+=r;green+=g;blue+=b;
                    dest[row+i]=BYTE(((47*r+157*g+16*b+128)>>8)+16);
                }
            }
            *uv++=BYTE((128*1024-26*red-86*green+112*blue+512)>>10);
            *uv++=BYTE((128*1024+112*red-102*green-10*blue+512)>>10);
        }
    }
}
}

struct WindowsMovie::Impl {
    Platform mf;
    ComPtr<IMFSinkWriter> writer;
    int width,height,fps;
    DWORD track=0;
    LONGLONG frame=0;

    ComPtr<IMFMediaType> format(REFGUID codec){
        ComPtr<IMFMediaType> result;
        check(mf.type(&result),"create a media format");
        check(result->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video),"choose video");
        check(result->SetGUID(MF_MT_SUBTYPE,codec),"choose a codec");
        check(result->SetUINT32(MF_MT_INTERLACE_MODE,MFVideoInterlace_Progressive),"set scan mode");
        check(MFSetAttributeSize(result.Get(),MF_MT_FRAME_SIZE,width,height),"set dimensions");
        check(MFSetAttributeRatio(result.Get(),MF_MT_FRAME_RATE,fps,1),"set frame rate");
        check(MFSetAttributeRatio(result.Get(),MF_MT_PIXEL_ASPECT_RATIO,1,1),"set aspect ratio");
        check(result->SetUINT32(MF_MT_VIDEO_PRIMARIES,MFVideoPrimaries_BT709),"set color primaries");
        check(result->SetUINT32(MF_MT_YUV_MATRIX,MFVideoTransferMatrix_BT709),"set YUV matrix");
        check(result->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE,MFNominalRange_16_235),"set video range");
        check(result->SetUINT32(MF_MT_TRANSFER_FUNCTION,MFVideoTransFunc_709),"set transfer function");
        return result;
    }
    Impl(const std::filesystem::path& file,const Encoding& p):width(p.width),height(p.height),fps(p.fps){
        if((width|height)&1 || width<64 || height<64 || width>4096 || height>2304 || fps<1 || fps>144 || p.crf<0 || p.crf>51)
            throw std::runtime_error("Windows H.264 needs even dimensions up to 4096 x 2304. Use FFmpeg for larger files.");
        ComPtr<IMFAttributes> attrs;
        check(mf.attributes(&attrs,2),"set up writing");
        check(attrs->SetUINT32(MF_SINK_WRITER_DISABLE_THROTTLING,TRUE),"enable offline encoding");
        check(attrs->SetGUID(MF_TRANSCODE_CONTAINERTYPE,MFTranscodeContainerType_MPEG4),"choose MP4");
        check(mf.open(std::filesystem::absolute(file).c_str(),nullptr,attrs.Get(),&writer),"create the output file");
        auto encoded=format(MFVideoFormat_H264);
        double density=.68*std::exp2((13-p.crf)/8.);
        UINT32 bits=UINT32(std::clamp(density*width*height*fps,1000000.,160000000.));
        check(encoded->SetUINT32(MF_MT_AVG_BITRATE,bits),"set bit rate");
        check(encoded->SetUINT32(MF_MT_MPEG2_PROFILE,100),"choose H.264 high profile");
        check(writer->AddStream(encoded.Get(),&track),"create the H.264 stream");
        auto input=format(MFVideoFormat_NV12);
        check(input->SetUINT32(MF_MT_DEFAULT_STRIDE,width),"set row stride");
        check(writer->SetInputMediaType(track,input.Get(),nullptr),"select an H.264 encoder");
        check(writer->BeginWriting(),"begin encoding");
    }

    void push(std::span<const unsigned char> pixels){
        if(pixels.size()!=std::size_t(width)*height*3)throw std::runtime_error("Incorrect video frame size.");
        ComPtr<IMFMediaBuffer> buffer;
        ComPtr<IMFSample> sample;
        DWORD size=DWORD(width*height*3/2);
        check(mf.buffer(size,&buffer),"allocate frame data");
        BYTE* dest=nullptr;
        check(buffer->Lock(&dest,nullptr,nullptr),"map video memory");
        convert(pixels,dest,width,height);
        check(buffer->Unlock(),"release video memory");
        check(buffer->SetCurrentLength(size),"set sample length");
        check(mf.sample(&sample),"allocate frame");
        check(sample->AddBuffer(buffer.Get()),"attach frame data");
        // Use rational time boundaries so rounding cannot accumulate on
        // e.g. a 30 fps loop lasting several minutes.
        LONGLONG start=frame*10000000/fps,end=(frame+1)*10000000/fps;
        check(sample->SetSampleTime(start),"set sample timestamp");
        check(sample->SetSampleDuration(end-start),"set frame duration");
        check(writer->WriteSample(track,sample.Get()),"write video frame");
        ++frame;
    }
};

WindowsMovie::WindowsMovie(const std::filesystem::path& file,const Encoding& p):impl(std::make_unique<Impl>(file,p)){}
WindowsMovie::~WindowsMovie()=default;
void WindowsMovie::write(std::span<const unsigned char> frame){impl->push(frame);}
void WindowsMovie::finish(){
    check(impl->writer->Finalize(),"finalize MP4");
    impl->writer.Reset();
}
}
#endif
