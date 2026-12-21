#include <type_traits>
#include "engine/core/path.hpp"
#include "editor.hpp"
#include "engine/platform/output.hpp"
#include "engine/animation/clearance.hpp"
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl2.h>
#include <unordered_set>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <iostream>
#ifdef _WIN32
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#include <commdlg.h>
#endif
namespace astra {
namespace ui=ImGui;
namespace {
using Field=std::array<char,1024>;
void assign(Field& field,const std::string& value){
    auto n=std::min(field.size()-1,value.size());std::copy_n(value.data(),n,field.data());field[n]=0;
}
std::string lower(std::string s){
    for(char& c:s)c=char(std::tolower(static_cast<unsigned char>(c)));return s;
}
ImVec4 paper{.91f,.92f,.95f,1},muted{.61f,.66f,.72f,1},accent{.98f,.75f,.41f,1};
void heading(const char* name){ui::Spacing();ui::TextColored(accent,"%s",name);ui::Separator();ui::Spacing();}
void hint(const char* text){ui::PushStyleColor(ImGuiCol_Text,muted);ui::TextWrapped("%s",text);ui::PopStyleColor();}
bool button(const char* text,float width=0){return ui::Button(text,{width,0});}
void style(float scale){
    ui::StyleColorsDark();auto& s=ui::GetStyle();
    s.WindowPadding={19,18};s.FramePadding={9,6};s.ItemSpacing={9,8};s.ItemInnerSpacing={9,5};
    s.FrameRounding=4;s.ChildRounding=6;s.PopupRounding=6;s.GrabRounding=3;s.ScrollbarSize=11;
    s.WindowBorderSize=0;s.TabRounding=4;s.DisabledAlpha=.48f;
    auto* c=s.Colors;
    c[ImGuiCol_Text]=paper;c[ImGuiCol_TextDisabled]=muted;
    c[ImGuiCol_WindowBg]={.062f,.071f,.086f,1};c[ImGuiCol_ChildBg]={.045f,.051f,.064f,1};
    c[ImGuiCol_FrameBg]={.126f,.145f,.176f,1};c[ImGuiCol_FrameBgHovered]={.20f,.226f,.25f,1};c[ImGuiCol_FrameBgActive]={.24f,.27f,.31f,1};
    c[ImGuiCol_SliderGrab]=accent;c[ImGuiCol_SliderGrabActive]={1,.86f,.66f,1};
    c[ImGuiCol_Button]={.175f,.2f,.235f,1};c[ImGuiCol_ButtonHovered]={.25f,.29f,.34f,1};c[ImGuiCol_ButtonActive]={.37f,.32f,.24f,1};
    c[ImGuiCol_Tab]={.114f,.126f,.145f,1};c[ImGuiCol_TabSelected]={.258f,.226f,.18f,1};c[ImGuiCol_TabHovered]={.31f,.275f,.22f,1};
    c[ImGuiCol_Header]={.22f,.24f,.27f,1};c[ImGuiCol_HeaderHovered]={.247f,.27f,.31f,1};
    c[ImGuiCol_HeaderActive]={.29f,.255f,.21f,1};c[ImGuiCol_CheckMark]=accent;
    c[ImGuiCol_Separator]={.20f,.22f,.251f,1};c[ImGuiCol_PlotHistogram]=accent;
    s.ScaleAllSizes(scale);
}
bool pickFile(GLFWwindow* owner,Field& value,bool save){
#ifdef _WIN32
    auto in=fs::path(std::u8string_view(reinterpret_cast<const char8_t*>(value.data()))).wstring();
    std::vector<wchar_t> path(2048,0);
    std::copy_n(in.begin(),std::min(in.size(),path.size()-1),path.begin());
    OPENFILENAMEW file{};file.lStructSize=sizeof(file);file.hwndOwner=glfwGetWin32Window(owner);
    file.lpstrFile=path.data();file.nMaxFile=DWORD(path.size());file.lpstrDefExt=L"json";
    file.lpstrFilter=save?L"Scene project\0*.json\0\0":L"Astra or model\0*.json;*.gltf;*.glb;*.obj;*.stl\0All files\0*.*\0\0";
    file.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_EXPLORER|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    if(save?GetSaveFileNameW(&file):GetOpenFileNameW(&file)){
        auto result=fs::path(path.data()).u8string();
        if(result.size()>=value.size())throw std::runtime_error("The path is too long");
        assign(value,std::string(reinterpret_cast<const char*>(result.data()),result.size()));return true;
    }
#else
    (void)owner;(void)value;(void)save;
#endif
    return false;
}
fs::path pathOf(const Field& field){
    return fs::path(std::u8string_view(reinterpret_cast<const char8_t*>(field.data())));
}
// These are small copies of actual grid exports. Rebuild the text through
// the calibrated atlas and mipmap it for the inspector's variable DPI. The
// live viewport never samples this texture.
struct Card {
    Listing listing;
    GLuint texture=0;
    float ratio=1.77778f;
    void upload(Options options){
        Atlas atlas;auto grid=readGrid(listing.thumbnail,options,atlas);
        int w=options.width,h=options.height;
        if(w>4096||h>2304)throw std::runtime_error("Library thumbnail exceeds 4K");
        auto data=raster(grid,atlas,w,h);ratio=float(w)/h;
        GLint previous=0,alignment=0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&previous);
        glGetIntegerv(GL_UNPACK_ALIGNMENT,&alignment);
        glGenTextures(1,&texture);glBindTexture(GL_TEXTURE_2D,texture);
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        for(int level=0;;++level){
            glTexImage2D(GL_TEXTURE_2D,level,GL_RGB,w,h,0,GL_RGB,GL_UNSIGNED_BYTE,data.data());
            if(w==1&&h==1)break;
            int halfW=std::max(1,w/2),halfH=std::max(1,h/2);
            for(int j=0;j<halfH;++j)for(int i=0;i<halfW;++i){
                int x=i*2,y=j*2;
                for(int k=0;k<3;++k){
                    auto at=[&](int u,int v){return data[3*(std::min(h-1,v)*w+std::min(w-1,u))+k];};
                    data[3*(j*halfW+i)+k]=static_cast<unsigned char>((2+at(x,y)+at(x+1,y)+at(x,y+1)+at(x+1,y+1))/4);
                }
            }
            w=halfW;h=halfH;
        }
        glBindTexture(GL_TEXTURE_2D,GLuint(previous));glPixelStorei(GL_UNPACK_ALIGNMENT,alignment);
    }
};

struct Snapshot {
    Options opt;Navigation camera;State graph;
    explicit Snapshot(Studio& v):opt(v.options),camera(v.camera),graph(*v.world){}
};
struct Entry {bool group;U index,depth;};
struct ContextScope {
    GLFWwindow* prior=glfwGetCurrentContext();
    explicit ContextScope(GLFWwindow* active){glfwMakeContextCurrent(active);}
    ~ContextScope(){glfwMakeContextCurrent(prior);}
};
}
struct Inspector::Impl {
    GLFWwindow* panel=nullptr;
    bool hidden=false,shown=true,abort=false;
    float scaleUI=1;
    ImFont* title=nullptr;ImFont* mono=nullptr;
    Field filter{},ramp{},loadFile{},project{},still{},video{},mark{};
    int page=0;
    bool closePanel=false;
    std::vector<Card> cards;
    std::string attached;
    std::vector<std::vector<U>> subgroups,children;
    std::vector<Entry> entries;
    std::unordered_set<U> open;
    Entry selected{true,1,0};
    U materialIndex=0,lightIndex=0;
    Generator pending;
    std::deque<Snapshot> undo,redo;
    bool changing=false,refreshTree=true;
    bool overwrite=false,metadata=true;
    int pitch=8,height=14;
    std::vector<Camera> route;
    std::string feedback;
    Resources memory;
    double nextMemory=0;
    explicit Impl(const Options& o,GLFWwindow* preview):hidden(o.hidden){
        int x=0,y=0,w=0,h=0,monCount=0;auto monitors=glfwGetMonitors(&monCount);
        if(o.monitor>=monCount)throw std::runtime_error("Settings monitor disconnected");
        auto* monitor=monitors[o.monitor];page=o.inspectorPage;
        float dx,dy;glfwGetMonitorContentScale(monitor,&dx,&dy);scaleUI=std::clamp(std::max(dx,dy),1.f,2.f);
        glfwGetMonitorWorkarea(monitor,&x,&y,&w,&h);
        int panelWidth=std::min(w-32,int(522*scaleUI)),panelHeight=std::min(h-84,int(870*scaleUI));
        glfwDefaultWindowHints();glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,2);glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,1);
        panel=glfwCreateWindow(panelWidth,panelHeight,"Astra  /  Inspector",nullptr,nullptr);
        if(!panel)throw std::runtime_error("Cannot create settings window");
        glfwSetWindowSizeLimits(panel,int(444*scaleUI),int(480*scaleUI),GLFW_DONT_CARE,GLFW_DONT_CARE);
        glfwSetWindowPos(panel,x+w-panelWidth-20,y+(h-panelHeight)/2);
        if(!hidden&&!o.fullscreen&&w-panelWidth>=576){
            glfwSetWindowPos(preview,x+18,y+(h-panelHeight)/2);
            glfwSetWindowSize(preview,w-panelWidth-62,panelHeight);
        }
        ContextScope scope(panel);glfwSwapInterval(0);
        IMGUI_CHECKVERSION();ui::CreateContext();
        auto& io=ui::GetIO();io.IniFilename=nullptr;io.LogFilename=nullptr;io.ConfigFlags|=ImGuiConfigFlags_NavEnableKeyboard;
        style(scaleUI);
        auto font=o.resources/"assets/fonts/JetBrainsMono-Regular.ttf";auto body=font;
#ifdef _WIN32
        if(auto* win=std::getenv("WINDIR")){
            auto uiFace=fs::path(win)/"Fonts/segoeui.ttf";if(fs::exists(uiFace))body=uiFace;
        }
#endif
        auto add=[&](fs::path file,float size){
            auto bytes=readBytes(file,8<<20);
            void* mem=ui::MemAlloc(bytes.size());std::memcpy(mem,bytes.data(),bytes.size());
            return io.Fonts->AddFontFromMemoryTTF(mem,int(bytes.size()),std::floor(size*scaleUI));
        };
        io.FontDefault=add(body,18);title=add(body,25);mono=add(font,15);
        if(!ImGui_ImplGlfw_InitForOpenGL(panel,true)||!ImGui_ImplOpenGL2_Init())throw std::runtime_error("Settings backend failed");
        if(!hidden)glfwShowWindow(panel);
        assign(still,o.output.extension()==".png"?paths::utf8(o.output):"meridian.png");
        assign(video,o.output.extension()==".mp4"?paths::utf8(o.output):"meridian.mp4");
        assign(project,o.saveScene.empty()?"meridian-scene.json":paths::utf8(o.saveScene));
        assign(mark,"Vantage");overwrite=o.overwrite;
    }
    ~Impl(){
        if(panel){
            {ContextScope scope(panel);
                for(auto& card:cards)if(card.texture)glDeleteTextures(1,&card.texture);
                ImGui_ImplOpenGL2_Shutdown();ImGui_ImplGlfw_Shutdown();ui::DestroyContext();}
            glfwDestroyWindow(panel);
        }
    }
    void attach(Studio& v){
        auto& s=*v.world;auto& o=v.options;
        auto id=libraryKey(o);
        if(id!=attached){
            std::string base=id=="orbital-megastructure"?"meridian":paths::utf8(fs::path(id).stem());
            assign(still,o.output.extension()==".png"?paths::utf8(o.output):base+".png");
            assign(video,o.output.extension()==".mp4"?paths::utf8(o.output):base+".mp4");
            assign(project,o.saveScene.empty()?base+"-scene.json":paths::utf8(o.saveScene));
            attached=id;
        }
        undo.clear();redo.clear();route.clear();open.clear();open.insert(0);
        children.assign(s.groups.size(),{});subgroups.assign(s.groups.size(),{});
        for(U i=1;i<s.groups.size();++i)subgroups[s.groups[i].parent].push_back(i);
        for(U i=0;i<s.objects.size();++i)children[s.objects[i].group].push_back(i);
        if(s.groups.size()>1)open.insert(1);
        selected={true,s.groups.size()>1?1u:0u,0};materialIndex=lightIndex=0;
        fontName=o.weight;seconds=int(o.duration>0?o.duration:(s.hydrology.enabled?180:s.climate.enabled?120:30));pending=o.generator;pitch=o.glyphW;height=o.glyphH;assign(ramp,o.ramp);filter[0]=0;
        assign(loadFile,o.project.origin.empty()?o.scene:paths::utf8(o.project.origin));
        refreshTree=true;
        feedback=page==6?"Select a preview to load it. B returns to the library from the live view.":"Right-click geometry in the preview to inspect it.";
    }
    void remember(Studio& v,bool drag=false){
        if(drag&&changing)return;
        changing=drag;undo.emplace_back(v);redo.clear();
        Size memoryMB=1+(v.world->objects.size()*300+v.world->groups.size()*270+v.options.project.source.size())/(1<<20);
        while(undo.size()>std::clamp(Size(48)/memoryMB,Size(2),Size(20)))undo.pop_front();
    }
    void restore(Studio& v,bool backward){
        auto& src=backward?undo:redo;auto& dest=backward?redo:undo;
        if(src.empty())return;
        dest.emplace_back(v);
        auto& snapshot=src.back();
        snapshot.graph.restore(*v.world);v.camera=snapshot.camera;v.options=snapshot.opt;src.pop_back();
        fontName=v.options.weight;pitch=v.options.glyphW;height=v.options.glyphH;assign(ramp,v.options.ramp);
        v.fontChanged=v.materialChanged=true;v.changed();feedback=backward?"Undo":"Redo";
    }
    void select(const Scene& scene,U index){
        if(index>=scene.objects.size())return;
        selected={false,index,0};filter[0]=0;
        auto& o=scene.objects[index];
        for(U g=o.group;g;g=scene.groups[g].parent)open.insert(g);
        open.insert(0);refreshTree=true;page=0;
        materialIndex=o.material==none?scene.meshes[o.mesh].triangles[0].material:o.material;
        feedback="Selected "+o.name;
    }
    void assemble(const Scene& s){
        entries.clear();auto needle=lower(filter.data());
        auto match=[&](const auto& item){return needle.empty()||lower(item.name+" "+item.id).find(needle)!=std::string::npos;};
        auto visit=[&](auto& self,U g,U level)->void{
            if(match(s.groups[g]))entries.push_back({true,g,level});
            if(!open.contains(g)&&needle.empty())return;
            for(U i:subgroups[g])self(self,i,level+1);
            for(U i:children[g])if(match(s.objects[i]))entries.push_back({false,i,level+1});
        };
        visit(visit,0,0);refreshTree=false;
    }
    void hierarchy(Studio& v){
        auto& s=*v.world;
        ui::SetNextItemWidth(-1);
        if(ui::InputTextWithHint("##search","Filter by object, group or ID",filter.data(),filter.size()))refreshTree=true;
        if(refreshTree)assemble(s);
        float treeHeight=std::clamp(ui::GetContentRegionAvail().y-(selected.group?228:334)*scaleUI,163*scaleUI,332*scaleUI);
        ui::BeginChild("components",{0,treeHeight},ImGuiChildFlags_Borders);
        ImGuiListClipper clip;clip.Begin(int(entries.size()));
        while(clip.Step())for(int i=clip.DisplayStart;i<clip.DisplayEnd;++i){
            Entry row=entries[i];
            ui::PushID(i);
            auto& name=row.group?s.groups[row.index].name:s.objects[row.index].name;
            std::string prefix=row.group?(open.contains(row.index)?"-  ":"+  "):"    ";
            if(!*filter.data())ui::SetCursorPosX(ui::GetCursorPosX()+scaleUI*12*std::min(row.depth,8u));
            if(ui::Selectable((prefix+name+"###entry").c_str(),selected.group==row.group&&selected.index==row.index)){
                if(row.group){
                    selected=row;
                    if(!open.erase(row.index))open.insert(row.index);
                    refreshTree=true;
                }else select(s,row.index);
            }
            if(ui::IsItemHovered())ui::SetTooltip("%s",row.group?s.groups[row.index].id.c_str():s.objects[row.index].id.c_str());
            ui::PopID();
        }
        ui::EndChild();
        U k=selected.index;
        auto& model=selected.group?s.groups[k].local:s.objects[k].local;
        auto& label=selected.group?s.groups[k].name:s.objects[k].name;
        ui::TextColored(accent,"%s",label.c_str());
        if(!selected.group){
            auto& o=s.objects[k];
            auto mode=o.material==none?"Mesh materials":s.materials[o.material].name.c_str();
            if(ui::BeginCombo("Surface",mode)){
                if(ui::Selectable("Mesh materials",o.material==none)){remember(v);o.material=none;v.changed();}
                for(U i=0;i<s.materials.size();++i)if(ui::Selectable(s.materials[i].name.c_str(),i==o.material)){
                    remember(v);o.material=i;materialIndex=i;v.changed();
                }
                ui::EndCombo();
            }
            float amount=o.tint;bool enabled=o.mask!=0;
            if(ui::SliderFloat("Reflectance", &amount,.1f,2,"%.2f")){remember(v,true);o.tint=amount;v.changed();}
            if(ui::Checkbox("Visible",&enabled)){remember(v);o.setVisible(enabled);v.changed();}
        }
        if(selected.group){
            ui::TextColored(muted,"%u child groups    /    %u direct instances",U(subgroups[k].size()),U(children[k].size()));
        }else{
            auto& mesh=s.meshes[s.objects[k].mesh];
            ui::TextColored(muted,"%u vertices    /    %u triangles",U(mesh.vertices.size()),U(mesh.triangles.size()));
        }
        V p=model.o;
        float factor=std::max(.002f,length(v.camera.camera.target-v.camera.camera.eye)*.00055f);
        if(ui::DragFloat3("Position (m)",&p.x,factor,-1.e5f,1.e5f,"%.3f",ImGuiSliderFlags_AlwaysClamp)){
            remember(v,true);model.o=p;v.changed();
        }
        V lens={length(model.x),length(model.y),length(model.z)};
        V euler={std::atan2(model.y.z/lens.y,model.z.z/lens.z),std::asin(std::clamp(-model.x.z/lens.x,-1.f,1.f)),std::atan2(model.x.y,model.x.x)};
        auto d=euler*(180/pi);
        bool edit=ui::DragFloat3("Rotation (deg)",&d.x,.4f,-180,180,"%.1f",ImGuiSliderFlags_AlwaysClamp);
        edit|=ui::DragFloat3("Scale",&lens.x,.005f,.001f,10000,"%.3f",ImGuiSliderFlags_AlwaysClamp);
        if(edit){
            remember(v,true);auto r=d*(pi/180);
            model=move(p)*rz(r.z)*ry(r.y)*rx(r.x)*astra::scale(lens);v.changed();
        }
    }

    void showLibrary(Studio& v){
        if(cards.empty()){
            auto items=catalogue(v.options.resources);
            for(auto& item:items)cards.push_back({std::move(item)});
        }
        auto current=libraryKey(v.options);
        float avail=ui::GetContentRegionAvail().x;
        float edge=ui::GetCursorPosX();
        float unit=std::min((avail-ui::GetStyle().ItemSpacing.x*2)/3,163*scaleUI);
        if(button("Open view",unit))closePanel=true;
        ui::SameLine();
        if(button(v.full?"Windowed":"Fullscreen",unit)){v.full=!v.full;closePanel=true;}
        ui::SameLine();
        auto active=std::find_if(cards.begin(),cards.end(),[&](auto& item){return item.listing.id==current;});
        ui::BeginDisabled(active==cards.end());
        if(button("Quiet view",unit)&&active!=cards.end()){
            v.jump(active->listing.wallpaper);
            v.options.paused=false;v.options.quiet=true;v.options.wallpaperMode=true;
            if(!v.options.explicitFps)v.options.fps=18;
            v.options.loop=false;v.options.adaptive=true;
            v.options.hud=false;v.options.tour=true;v.full=true;closePanel=true;
        }
        ui::EndDisabled();
        for(auto& card:cards){
            auto& item=card.listing;ui::PushID(item.id.c_str());
            bool live=item.id==current;
            ui::Spacing();
            ui::TextColored(live?accent:paper,"%s",item.title.c_str());
            ui::SameLine();ui::TextColored(muted," /  %s",item.subtitle.c_str());
            ui::SameLine();ui::SetCursorPosX(edge+avail-74*scaleUI);
            if(!live){
                if(button("Preview",74*scaleUI))v.visit=item.id;
            }else{
                ui::PushFont(mono);
                ui::TextColored(accent,"   LIVE");ui::PopFont();
            }
            if(!card.texture)card.upload(v.options);
            float width=std::min(avail,423*scaleUI),heightPx=width/card.ratio;
            ui::SetCursorPosX(edge+(avail-width)*.5f);
            ui::Image(ImTextureID(card.texture),{width,heightPx});
            auto tl=ui::GetItemRectMin(),br=ui::GetItemRectMax();
            bool hover=ui::IsItemHovered();
            auto stroke=live||hover?accent:ImVec4(.21f,.22f,.24f,1);
            ui::GetWindowDrawList()->AddRect(tl,br,ui::GetColorU32(stroke),1,0,scaleUI*(hover?2.f:1.f));
            if(hover){
                ui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ui::SetTooltip("%s\n%s",item.description.c_str(),live?"Click to open":"Click to preview");
                if(ui::IsItemClicked()){
                    if(live)closePanel=true;else v.visit=item.id;
                }
            }
            ui::PopID();
        }
        if(!v.returnTo.empty()){
            if(button("Return to previous project"))v.visit=v.returnTo;
        }
    }
    void environment(Studio& v){
        constexpr auto limit=ImGuiSliderFlags_AlwaysClamp;
        constexpr auto range=ImGuiSliderFlags_Logarithmic|limit;
        bool edit=false;
        // Keep each readout out of the thumb's path, including on small
        // monitors. Empty slider formats still allow Ctrl+click entry.
        auto level=[&](const char* label,auto& value,auto lo,auto hi,int places,const char* units,ImGuiSliderFlags flags){
            ui::PushID(label);
            float left=ui::GetCursorPosX(),span=ui::GetContentRegionAvail().x;
            ui::AlignTextToFramePadding();ui::TextUnformatted(label);
            ui::SameLine(left+106*scaleUI);
            ui::SetNextItemWidth(std::max(50.f*scaleUI,span-191*scaleUI));
            if constexpr(std::is_same_v<decltype(value),int&>)
                edit|=ui::SliderInt("##level",&value,lo,hi,"",flags);
            else
                edit|=ui::SliderFloat("##level",&value,lo,hi,"",flags);
            if(ui::IsItemHovered())ui::SetTooltip("Drag to adjust. Ctrl+click to type a value.");
            char number[48];std::snprintf(number,sizeof(number),"%.*f%s",places,double(value),units);
            ui::PushFont(mono);
            ui::SameLine(left+span-ui::CalcTextSize(number).x);
            ui::TextColored(paper,"%s",number);
            ui::PopFont();ui::PopID();
        };
        if(v.world->hydrology.enabled){
            auto h=v.world->hydrology;
            auto gain=[&](const char* name,float& value){level(name,value,0.f,3.f,2,"",limit);};
            heading("CRYSTALS");
            gain("Sparkle",h.sparkle);
            gain("Transmission",h.transparency);
            level("Interfaces",h.interfaces,1,12,0,"",limit);
            edit|=ui::Checkbox("Trace reflections",&h.reflect);
            heading("WATER");
            gain("Flow speed",h.flow);
            gain("Ripples",h.ripples);
            gain("Waterfalls",h.falls);
            gain("Caustics",h.caustics);
            heading("AIR AND LIGHT");
            gain("Mist",h.mist);
            level("Visibility",h.visibility,20.f,20000.f,0," m",range);
            level("Volume steps",h.steps,3,48,0,"",limit);
            gain("Particles",h.particles);
            gain("Foxfire",h.biology);
            if(button("Restore water and light")){h=v.initial.hydrology;edit=true;}
            if(edit){h.validate();remember(v,true);v.world->hydrology=h;v.changed();}
            hint("Use Quality or higher to trace reflected detail. Save these controls in the Files tab.");
            return;
        }
        auto c=v.world->climate;
        heading("WEATHER");
        level("Snowfall",c.snow,0.f,4.f,2,"",limit);
        level("Wind",c.wind,0.f,4.f,2,"",limit);
        level("Fog density",c.fog,0.f,4.f,2,"",limit);
        level("Visibility",c.visibility,60.f,5000.f,0," m",range);
        level("Cloud base",c.cloudBase,60.f,1500.f,0," m",range);
        level("Daylight",c.daylight,.05f,1.5f,2,"",limit);
        level("Volume steps",c.steps,3,48,0,"",limit);
        heading("MOTION");
        float second=ui::GetCursorPosX()+std::max(167*scaleUI,ui::GetContentRegionAvail().x*.5f);
        edit|=ui::Checkbox("Telescope tracking",&c.tracking);
        ui::SameLine(second);edit|=ui::Checkbox("Aviation lamps",&c.beacons);
        edit|=ui::Checkbox("Trees and cables",&c.vegetation);
        ui::SameLine(second);edit|=ui::Checkbox("Aircraft",&c.traffic);
        if(c.traffic){
            level("Pass interval",c.interval,60.f,3600.f,0," s",range);
            if(button("View next flyover")){
                auto& o=v.options;
                if(v.world->speed==0){remember(v);v.world->speed=o.generator.speed=1;}
                if(watchPassage(o,*v.session,v.camera))v.changed();
            }
            ui::SameLine();ui::TextColored(muted,"Live time   %.1f s",v.camera.time);
        }
        if(button("Restore atmosphere")){c=v.initial.climate;edit=true;}
        if(edit){c.validate();remember(v,true);v.world->climate=c;v.changed();}
        hint("Save the project in Files to keep this weather. Adjust contrast and exposure in Render.");
    }
    void scene(Studio& v){
        auto& opt=v.options;
        if(v.world->climate.enabled||v.world->hydrology.enabled)environment(v);
        bool mineral=opt.project.base=="crystal-cavern";
        if((opt.project.base=="orbital-megastructure"||opt.project.base=="rt64"||mineral)&&
           ui::CollapsingHeader(mineral?"Cavern generator":v.world->climate.enabled?"Landscape generator":"Station generator")){
            if(v.world->climate.enabled){
                ui::SliderFloat("Forest density",&pending.forest,.05f,2,"%.2f",ImGuiSliderFlags_AlwaysClamp);
            }else if(!mineral){
                ui::SliderInt("Decks",&pending.rings,2,5);
                ui::SliderInt("Sectors",&pending.sectors,24,96);
                ui::SliderInt("Lattice density",&pending.lattice,2,8);
            }
            ui::SliderInt("Geometry detail",&pending.detail,0,2);
            ui::SliderFloat("Scale factor",&pending.scale,.125f,8,"%.3f",ImGuiSliderFlags_Logarithmic);
            ui::SliderFloat(mineral?"Shaft light":"Lamp power",&pending.lights,0,8,"%.2f");
            int seed=int(pending.seed);if(ui::InputInt("Generator seed",&seed))pending.seed=U(std::max(seed,0));
            if(button("Rebuild geometry")){
                auto copy=opt;copy.generator=pending;copy.generator.speed=v.world->speed;
                copy.preset=v.world->paths.front().id;
                for(auto& p:v.initial.paths)if(p.id==v.options.preset)copy.preset=p.id;
                copy.project.origin=fs::absolute("live.json");
                auto source=opt.project;
                if(!source.origin.empty())copy.project.origin=source.origin;
                copy.project.source=serializeProject(source,copy.generator,*v.world,v.initial,copy.project.origin,renderSettings(copy));
                v.replacement=std::move(copy);
            }
            ui::SameLine();
            if(button("Reset fields"))pending=opt.generator;
            hint("Rebuilding keeps edits by ID and starts a new undo history.");
        }
        heading("HIERARCHY");
        hierarchy(v);
    }
    void lighting(Studio& v){
        Scene& s=*v.world;
        heading("MATERIAL LIBRARY");
        if(ui::BeginCombo("Material",s.materials[materialIndex].name.c_str())){
            for(U i=0;i<s.materials.size();++i)if(ui::Selectable(s.materials[i].name.c_str(),materialIndex==i))materialIndex=i;
            ui::EndCombo();
        }
        Material a=s.materials[materialIndex];
        bool edit=ui::ColorEdit3("Albedo",&a.albedo.x,ImGuiColorEditFlags_Float);
        edit|=ui::SliderFloat("Roughness",&a.roughness,.025f,1,"%.3f",ImGuiSliderFlags_AlwaysClamp);
        edit|=ui::SliderFloat("Metallic",&a.metal,0,1,"%.3f",ImGuiSliderFlags_AlwaysClamp);
        if(s.hydrology.enabled&&(a.finish==Finish::Crystal||a.finish==Finish::Pool||a.finish==Finish::Cascade||a.finish==Finish::Runoff)){
            edit|=ui::SliderFloat("Transmission",&a.transmission,0,1,"%.3f",ImGuiSliderFlags_AlwaysClamp);
            if(a.finish==Finish::Crystal||a.finish==Finish::Pool)
                edit|=ui::SliderFloat("Refractive index",&a.ior,1,3,"%.3f",ImGuiSliderFlags_AlwaysClamp);
        }
        edit|=ui::SliderFloat("Variation",&a.variation,0,1,"%.2f",ImGuiSliderFlags_AlwaysClamp);
        edit|=ui::DragFloat3("Emission",&a.emission.x,.02f,0,1.e4f,"%.2f",ImGuiSliderFlags_AlwaysClamp);
        if(edit){
            remember(v,true);s.materials[materialIndex]=a;
            for(auto& item:s.lights)if(item.emitter!=none&&s.meshes[s.objects[item.emitter].mesh].triangles.front().material==materialIndex)item.power=a.emission;
            v.materialChanged=true;v.changed();
        }
        if(!selected.group&&button("Apply to selected instance")){
            remember(v);s.objects[selected.index].material=materialIndex;v.changed();
        }
        heading("ILLUMINATION");
        if(!s.lights.empty()){
            if(ui::BeginCombo("Light",s.lights[lightIndex].name.c_str())){
                for(U i=0;i<s.lights.size();++i)if(ui::Selectable(s.lights[i].name.c_str(),lightIndex==i))lightIndex=i;
                ui::EndCombo();
            }
            Light l=s.lights[lightIndex];
            bool update=ui::DragFloat3("Radiance",&l.power.x,.032f,0,1.e6f,"%.3f",ImGuiSliderFlags_AlwaysClamp);
            if(l.kind!=LightKind::Point)update|=ui::DragFloat3("Direction",&l.direction.x,.002f,-1,1,"%.3f",ImGuiSliderFlags_AlwaysClamp);
            if(l.kind!=LightKind::Sun)update|=ui::DragFloat3("Position",&l.position.x,.07f,-1.e5f,1.e5f,"%.2f",ImGuiSliderFlags_AlwaysClamp);
            if(l.kind==LightKind::Sun)update|=ui::SliderFloat("Sun radius",&l.radius,0,.12f,"%.4f rad",ImGuiSliderFlags_AlwaysClamp);
            if(l.kind==LightKind::Disk)update|=ui::DragFloat("Disk radius",&l.radius,.01f,.001f,1000,"%.3f",ImGuiSliderFlags_AlwaysClamp);
            if(update&&len2(l.direction)>1.e-6f){remember(v,true);s.lights[lightIndex]=l;v.changed();}
        }
        V sky=s.sky;float density=s.stars;
        bool env=ui::DragFloat3("Sky radiance",&sky.x,.001f,0,3,"%.3f",ImGuiSliderFlags_AlwaysClamp);
        if(!s.hydrology.enabled)env|=ui::SliderFloat("Stars",&density,0,2,"%.2f",ImGuiSliderFlags_AlwaysClamp);
        if(env){remember(v,true);s.sky=sky;s.stars=density;v.changed();}
        hint("Values use linear light. Emissive panels can illuminate neighbouring surfaces through reflections and path tracing.");
    }
    void camera(Studio& v){
        auto& nav=v.camera;auto& opt=v.options;auto& s=*v.world;
        auto& path=s.path(opt.preset);
        heading("PLAYBACK");
        if(ui::BeginCombo("Path",path.title.c_str())){
            for(auto& p:s.paths)if(ui::Selectable(p.title.c_str(),path.id==p.id)){v.jump(p.id);opt.tour=true;}
            ui::EndCombo();
        }
        if(button(opt.paused?"Resume":"Pause")){opt.paused=!opt.paused;v.changed(false);}
        ui::SameLine();if(button("Reset view"))v.jump(opt.preset);
        ui::SameLine();if(button(v.full?"Windowed":"Fullscreen"))v.full=!v.full;
        bool linked=opt.tour&&!nav.manual;
        if(ui::Checkbox("Follow path",&linked)){opt.tour=linked;nav.manual=!linked;v.changed();}
        ui::SameLine();if(ui::Checkbox("Periodic motion",&opt.loop))v.changed();
        auto& current=s.path(opt.preset);
        float f=nav.phase(s,opt);
        double period=f>=0&&opt.duration>0?opt.duration:current.seconds;
        if(f<0)f=float(current.closed?std::fmod(nav.travel/period,1.):std::min(1.,nav.travel/period));
        if(ui::SliderFloat("Position",&f,0,1,"%.3f",ImGuiSliderFlags_AlwaysClamp)){
            nav.time=nav.travel=f*period;nav.manual=false;opt.tour=true;
            nav.camera=current.sample(nav.phase(s,opt)>=0?phaseFor(current,f):f);
            opt.paused=true;v.changed();
        }
        float rate=s.speed;
        if(ui::SliderFloat("Time scale",&rate,0,4,"%.2fx",ImGuiSliderFlags_AlwaysClamp)){remember(v,true);s.speed=rate;opt.generator.speed=rate;v.changed();}
        if(button("Physical speed")){remember(v);s.speed=opt.generator.speed=1;v.changed();}
        ui::SameLine();
        if(button("Cinematic drift")){remember(v);s.speed=opt.generator.speed=.18f;v.changed();}
        heading("CAMERA");
        Camera c=nav.camera;
        ui::SliderFloat("Move speed",&nav.speed,.25f,1500,"%.2f m/s",ImGuiSliderFlags_Logarithmic);
        bool edit=ui::DragFloat3("Eye",&c.eye.x,nav.speed*.008f,-1.e5f,1.e5f,"%.2f",ImGuiSliderFlags_AlwaysClamp);
        edit|=ui::DragFloat3("Look at",&c.target.x,nav.speed*.008f,-1.e5f,1.e5f,"%.2f",ImGuiSliderFlags_AlwaysClamp);
        edit|=ui::SliderFloat("Field of view",&c.fov,12,130,"%.1f degrees",ImGuiSliderFlags_AlwaysClamp);
        bool ortho=c.ortho>0;
        if(ui::Checkbox("Orthographic",&ortho)){c.ortho=ortho?std::max(.1f,length(c.target-c.eye)):0;edit=true;}
        if(ortho)edit|=ui::SliderFloat("View height",&c.ortho,.1f,50000,"%.1f m",ImGuiSliderFlags_Logarithmic);
        if(edit&&len2(c.target-c.eye)>1.e-8f){remember(v,true);nav.camera=c;nav.manual=true;v.changed();}
        ui::InputText("Name",mark.data(),mark.size());
        if(button("Add bookmark")&&s.paths.size()<250){
            remember(v);
            auto id="view-"+std::to_string(s.paths.size()+1);
            while(std::any_of(s.paths.begin(),s.paths.end(),[&](auto& t){return t.id==id;}))id+='a';
            Path p{id,*mark.data()?mark.data():id,{nav.camera},60,true,{}};p.prepare();s.paths.push_back(p);
            opt.preset=p.id;feedback="Bookmark stored. Save the scene to keep it.";
        }
        ui::SameLine();
        if(button("Append to spline")&&route.size()<512){
            if(!route.empty()&&route.front().inspection!=nav.camera.inspection)
                feedback="Start a separate spline for a moving reference frame.";
            else{route.push_back(nav.camera);feedback=std::to_string(route.size())+" path keys";}
        }
        if(!route.empty()){
            if(route.size()>=3&&button("Create 60 s loop")){
                remember(v);auto id="flight-"+std::to_string(s.paths.size()+1);
                while(std::any_of(s.paths.begin(),s.paths.end(),[&](auto& t){return t.id==id;}))id+='a';
                Path p{id,*mark.data()?mark.data():id,route,60,true,{}};p.prepare();s.paths.push_back(std::move(p));
                route.clear();v.jump(id);opt.tour=true;
            }
            ui::SameLine();if(button("Clear keys"))route.clear();
        }
        if(button("Check path clearances")){
            auto clearance=clearances(s,96,opt.project.base=="orbital-megastructure"?.6f*opt.generator.scale:.01f);
            feedback=std::to_string(clearance.size())+" trajectories passed the sampled clearance check.";
        }
    }

    std::string fontName;
    int seconds=30;
    bool loopMovie=true;
    static bool choose(const char* label,std::string& value,std::initializer_list<const char*> names){
        bool changed=false;
        if(ui::BeginCombo(label,value.c_str())){
            for(auto name:names)if(ui::Selectable(name,value==name)){value=name;changed=true;}
            ui::EndCombo();
        }
        return changed;
    }
    static bool sampleCount(const char* label,int& n){
        bool changed=false;
        if(ui::BeginCombo(label,std::to_string(n).c_str())){
            for(int v:{1,2,4,6,12})if(ui::Selectable(std::to_string(v).c_str(),n==v)){n=v;changed=true;}
            ui::EndCombo();
        }
        return changed;
    }
    void rendering(Studio& v){
        auto& opt=v.options;
        auto name=opt.quality;
        heading("SAMPLING");
        if(choose("Quality",name,{"compact","performance","quality","wallpaper","fine","ultra"})){
            remember(v);quality(opt,name);v.changed();
        }
        auto s=opt.settings;
        auto& m=s.ascii;
        int integrator=int(s.integrator),palette=int(m.palette),mapping=int(m.mapping);
        bool edited=ui::Combo("Lighting",&integrator,"Direct\0Reflection\0Path tracing\0");
        edited|=sampleCount("Rays per cell",s.samples);
        constexpr auto clip=ImGuiSliderFlags_AlwaysClamp;
        constexpr auto log=ImGuiSliderFlags_AlwaysClamp|ImGuiSliderFlags_Logarithmic;
        edited|=ui::SliderInt("Paths per ray",&s.spp,1,64,"%d",log);
        if(!v.world->usesOptics())edited|=ui::SliderInt("Max bounces",&s.bounces,1,12,"%d",clip);
        else if(v.world->hydrology.enabled)hint("Set the refraction budget under Scene > Crystals > Interfaces.");
        if(!v.world->hydrology.enabled||std::any_of(v.world->lights.begin(),v.world->lights.end(),
                [](const Light& l){return l.kind!=LightKind::Sun;}))
            edited|=ui::SliderInt("Local lights",&s.localLights,0,8,"%d",clip);
        edited|=ui::SliderFloat("Ambient radius",&s.ao,0,400,"%.2f m",log);
        edited|=ui::SliderFloat("Sun gain",&s.sunScale,0,10,"%.2f",clip);
        edited|=ui::SliderFloat("Sky gain",&s.skyScale,0,10,"%.2f",clip);
        edited|=ui::SliderFloat("History",&s.temporal,0,.96f,"%.2f",clip);
        edited|=ui::SliderFloat("Detail scale",&s.lod,.1f,5,"%.2f",clip);
        edited|=ui::Checkbox("Shadows",&s.shadows);ui::SameLine();
        edited|=ui::Checkbox("Full geometry",&s.fullLod);
        if(ui::CollapsingHeader("Advanced sampling")){
            edited|=ui::Checkbox("Reproject history",&s.reprojection);
            edited|=ui::Checkbox("Lock sample pattern",&s.fixedNoise);
            edited|=ui::SliderFloat("Error cutoff",&s.stopError,0,.5f,"%.3f",clip);
            int seed=int(s.seed);
            if(ui::InputInt("Ray seed",&seed)){s.seed=U(std::max(0,seed));edited=true;}
            hint("Use a small error cutoff for adaptive offline paths. Zero uses the full sample count.");
        }
        heading("CHARACTER MAPPING");
        edited|=ui::Combo("Match",&mapping,"Ink density\0Oriented edges\0Subcell shapes\0");
        if(v.world->climate.enabled)hint("Silver ink with red obstruction lamps. Use Scene to switch the lamps off.");
        else edited|=ui::Combo("Palette",&palette,"Silver\0Amber\0Cold steel\0Physical\0");
        edited|=ui::Checkbox("White ink only",&m.uniformInk);
        edited|=ui::SliderFloat("Exposure",&m.exposure,.04f,20,"%.2f",log);
        edited|=ui::SliderFloat("Contrast",&m.contrast,.25f,3,"%.2f",clip);
        edited|=ui::SliderFloat("Edges",&m.edges,0,2,"%.2f",clip);
        edited|=ui::SliderFloat("Light spread",&m.bloom,0,1,"%.2f",clip);
        edited|=ui::SliderFloat("Stability",&m.stability,0,1,"%.2f",clip);
        bool automatic=opt.aspect==0;
        float aspect=automatic?std::clamp(float(opt.glyphH)/opt.glyphW,.5f,4.f):opt.aspect;
        edited|=ui::Checkbox("Use glyph proportions",&automatic);
        if(!automatic)edited|=ui::SliderFloat("Cell H / W",&aspect,.5f,4,"%.3f",clip);
        s.integrator=Integrator(integrator);m.palette=Palette(palette);m.mapping=Mapping(mapping);
        if(edited){remember(v,true);opt.aspect=automatic?0:aspect;opt.settings=s;v.changed();}
        heading("TYPE");
        choose("Weight",fontName,{"Regular","Medium","Bold","ExtraBold"});
        bool tight=opt.tight;
        if(ui::Checkbox("Fit tall glyphs to cell",&tight)){
            remember(v);opt.tight=tight;v.fontChanged=true;v.changed();
        }
        ui::SliderInt("Cell width",&pitch,5,40,"%d px",clip);
        ui::SliderInt("Cell height",&height,9,68,"%d px",clip);
        ui::PushFont(mono);ui::SetNextItemWidth(-1);
        ui::InputTextWithHint("##ramp","All printable ASCII",ramp.data(),ramp.size());ui::PopFont();
        if(button("Default ramp"))assign(ramp,Options{}.ramp);
        ui::SameLine();if(button("All 95"))assign(ramp,"");
        ui::SameLine();
        if(button("Apply type")){
            Options next=opt;
            next.weight=fontName;next.ramp=ramp.data();next.glyphW=pitch;next.glyphH=height;next.customPitch=true;
            Atlas test;next.makeAtlas(test);
            remember(v);opt=std::move(next);v.fontChanged=true;v.changed();feedback="Recalibrated the glyph atlas.";
        }
        heading("PREVIEW BUDGET");
        if(ui::SliderInt("Frame cap",&opt.fps,1,144,"%d fps",clip))opt.explicitFps=true;
        if(ui::Checkbox("Conserve power when covered",&opt.quiet))v.changed();
        if(ui::Checkbox("Adapt preview cost",&opt.adaptive))v.changed();
        if(opt.adaptive){
            ui::SliderFloat("Time budget",&opt.targetMs,0,100,"%.1f ms",clip);
            sampleCount("Sample floor",opt.minSamples);
            hint("A zero budget follows the frame cap. Exports always use the selected quality.");
        }
    }
    void files(Studio& v){
        auto& o=v.options;
        heading("SCENE");
        ui::SetNextItemWidth(-1);ui::InputTextWithHint("##load","Path or scene name",loadFile.data(),loadFile.size());
#ifdef _WIN32
        if(button("Browse"))pickFile(panel,loadFile,false);ui::SameLine();
#endif
        if(button("Open scene or model")){
            Options next=openScene(o,loadFile.data());next.duration=0;
            v.replacement=std::move(next);
        }
        hint("Open an Astra JSON scene, glTF, GLB, OBJ or STL. Opening a scene replaces the current undo history.");
        ui::SetNextItemWidth(-1);ui::InputText("##project",project.data(),project.size());
#ifdef _WIN32
        if(button("Save as..."))pickFile(panel,project,true);ui::SameLine();
#endif
        if(button("Save project")){
            auto file=pathOf(project);
            if(file.extension()!=".json")throw std::runtime_error("Choose a .json scene file.");
            auto saved=serializeProject(o.project,o.generator,*v.world,v.initial,file,renderSettings(o));
            publishText(file,saved,overwrite);feedback="Scene saved to "+std::string(project.data());
        }
        ui::Checkbox("Allow replacing existing files",&overwrite);
        heading("OUTPUT");
        if(button("1080p")){o.width=1920;o.height=1080;}ui::SameLine();
        if(button("1440p")){o.width=2560;o.height=1440;}ui::SameLine();
        if(button("4K UHD")){o.width=3840;o.height=2160;}ui::SameLine();
        if(button("Ultrawide")){o.width=3440;o.height=1440;}
        ui::InputInt("Width",&o.width,8,128);ui::InputInt("Height",&o.height,8,128);
        o.width=std::clamp(o.width,64,8192);o.height=std::clamp(o.height,64,8192);
        Options output;output.dense=o.dense;output.customPitch=o.customPitch;
        output.width=o.width;output.height=o.height;output.glyphW=o.glyphW;output.glyphH=o.glyphH;
        targetPitch(output);
        ui::TextColored(muted,"%d x %d glyphs    %d x %d pixels per glyph",o.width/output.glyphW,o.height/output.glyphH,output.glyphW,output.glyphH);
        ui::SetNextItemWidth(-1);ui::InputText("##still",still.data(),still.size());
        ui::Checkbox("Include grid JSON and TXT with PNG",&metadata);
        if(button("Render current view")){
            v.stillPath=pathOf(still);o.overwrite=overwrite;o.metadata=metadata;v.still=true;
        }
        hint("Use a .png, .txt, .ans or .json file name.");
        heading("MOVIE");
        if(auto i=std::find_if(v.world->paths.begin(),v.world->paths.end(),[](auto& p){return p.id=="wallpaper";});
           i!=v.world->paths.end()&&button("Use wallpaper settings")){
            v.jump(i->id);o.tour=true;seconds=int(i->seconds);o.fps=30;
            loopMovie=true;o.codec="h264";auto name=pathOf(video);name.replace_extension(".mp4");
            assign(video,paths::utf8(name));quality(o,"wallpaper");
            if(v.world->climate.enabled||v.world->hydrology.enabled){
                o.fps=24;o.loopHistory=24;o.crf=14;o.settings.spp=3;
            }
        }
        if(choose("Codec",o.codec,{"h264","h264-444","rgb","lossless","vp9"})){
            auto file=pathOf(video);file.replace_extension(o.codec=="vp9"?".webm":".mp4");
            auto bytes=file.u8string();assign(video,{reinterpret_cast<const char*>(bytes.data()),bytes.size()});
        }
        constexpr auto clip=ImGuiSliderFlags_AlwaysClamp;
        if(o.codec!="lossless")ui::SliderInt("CRF",&o.crf,0,51,"%d",clip);
        ui::SliderInt("Frame rate",&o.fps,1,120,"%d fps",clip);
        ui::InputInt("Duration (s)",&seconds,1,10);seconds=std::clamp(seconds,1,3600);
        ui::Checkbox("Periodic loop",&loopMovie);
        if(loopMovie)ui::SliderInt("Loop history",&o.loopHistory,0,64,"%d frames",clip);
        ui::SetNextItemWidth(-1);ui::InputText("##movie",video.data(),video.size());
        auto& path=v.world->path(o.preset);
        ui::TextWrapped("Camera   %s   /   %d frames",o.tour?path.title.c_str():"Current view",seconds*o.fps);
        if(button("Export movie")){
            v.moviePath=pathOf(video);o.overwrite=overwrite;v.video=true;v.movieSeconds=seconds;v.movieLoop=loopMovie;
        }
        hint("Movies use the selected path from its first key. Disable Tour for a fixed camera. FFmpeg must be on PATH.");
    }
    void stats(Studio& v){
        auto& t=v.timing;auto& s=t.frame;
        if(ui::GetTime()>=nextMemory){memory=resources();nextMemory=ui::GetTime()+.75;}
        heading("FRAME TIMING");
        ui::TextWrapped("%s",t.device.c_str());
        ui::PushFont(mono);
        auto timings=[&](const char* label,const Meter& m){
            const auto data=m.snapshot();
            ui::Text("%-8s %7.2f %7.2f %7.2f ms",label,data.average,data.median,data.p95);
        };
        ui::TextColored(muted,"            mean  median     p95");
        timings("Render",t.render);timings("Present",t.presentation);timings("Interval",t.interval);
        ui::Text("Present rate   %6.1f fps",t.interval.samples.empty()?0.:t.interval.fps());
        ui::Text("Queue          %6u   tier %d",s.queued,t.tier);
        ui::Text("Pose / stage   %6.2f / %6.2f ms",s.poseMs,s.prepareMs);
        ui::Text("AS / trace     %6.2f / %6.2f ms",s.asMs,s.lightingMs);
        ui::Text("Temporal       %6.2f ms",s.historyMs);
        ui::Text("Map / transfer %6.2f / %6.2f ms",s.mappingMs,s.readbackMs);
        ui::PopFont();heading("GEOMETRY AND RAYS");ui::PushFont(mono);
        auto count=[](const char* label,std::uint64_t n){ui::Text("%-17s %12llu",label,static_cast<unsigned long long>(n));};
        count("Unique triangles",v.world->triangleCount());count("Drawn triangles",s.triangles);
        count("Instances",s.instances);count("In top level",s.resident);
        ui::Text("Stream       %6u in    %u out",s.entered,s.evicted);
        count("Primary rays",s.primary);count("Secondary rays",s.secondary);
        count("Total rays",s.rays);count("Surface hits",s.hits);
        ui::Text("LOD   %u  /  %u  /  %u  /  %u",s.levels[0],s.levels[1],s.levels[2],s.levels[3]);
        ui::PopFont();heading("MEMORY");ui::PushFont(mono);
        auto mem=[](const char* label,std::uint64_t n){ui::Text("%-17s %9.2f MiB",label,n/1048576.);};
        mem("Working set",memory.working);mem("Available RAM",memory.available);
        mem("Host geometry",v.world->bytes());mem("GPU resident",s.gpuBytes);mem("Device budget",s.gpuBudget);
        mem("Acceleration",s.accelBytes);mem("Pipeline cache",s.cachedBytes);
        ui::PopFont();ui::TextWrapped("%s",memory.cpu.c_str());
    }

    void content(Studio& v){
        if(!v.note.empty()){feedback=std::move(v.note);v.note.clear();}
        auto& o=v.options;
        ui::PushFont(title);ui::TextUnformatted("Astra");ui::PopFont();
        ui::SameLine();
        if(page==6)ui::PushStyleColor(ImGuiCol_Text,accent);
        bool libraryPressed=button("Library");
        if(page==6)ui::PopStyleColor();
        if(libraryPressed){page=6;feedback="Click a thumbnail to preview the scene. Open view hides the inspector.";}
        ui::SameLine();
        ui::SetCursorPosX(std::max(ui::GetCursorPosX(),ui::GetWindowWidth()-241*scaleUI));
        ui::BeginDisabled(undo.empty());if(button("Undo"))restore(v,true);ui::EndDisabled();ui::SameLine();
        ui::BeginDisabled(redo.empty());if(button("Redo"))restore(v,false);ui::EndDisabled();ui::SameLine();
        if(button(o.paused?"Resume":"Pause",75*scaleUI)){o.paused=!o.paused;v.changed(false);}
        ui::TextColored(muted,"%s",v.world->name.c_str());
        auto& stat=v.timing;
        ui::PushFont(mono);
        ui::TextColored(accent,"%d x %d   /   %.1f ms   /   %s",stat.columns,stat.rows,stat.render.avg(),o.quality.c_str());ui::PopFont();
        ui::Spacing();
        const char* pages[]={"Scene","Camera","Light","Render","Files","Stats"};
        float width=(ui::GetContentRegionAvail().x-ui::GetStyle().ItemSpacing.x*5)/6;
        for(int j=0;j<6;++j){
            if(j)ui::SameLine();
            if(j==page){ui::PushStyleColor(ImGuiCol_Button,accent);ui::PushStyleColor(ImGuiCol_Text,ImVec4(.07f,.074f,.082f,1));}
            bool clicked=button(pages[j],width);
            if(j==page)ui::PopStyleColor(2);
            if(clicked)page=j;
        }
        ui::PushID(page);
        ui::BeginChild("page",{0,-70*scaleUI});
        ui::PushItemWidth(-158*scaleUI);
        try{
            switch(page){
            case 0:scene(v);break;
            case 1:camera(v);break;
            case 2:lighting(v);break;
            case 3:rendering(v);break;
            case 4:files(v);break;
            case 5:stats(v);break;
            case 6:showLibrary(v);break;
            }
        }catch(const std::exception& e){feedback=e.what();}
        ui::PopItemWidth();ui::EndChild();ui::PopID();
        ui::Separator();
        ui::PushStyleColor(ImGuiCol_Text,muted);ui::TextWrapped("%s",feedback.c_str());ui::PopStyleColor();
        if(ui::IsItemHovered())ui::SetTooltip("%s",feedback.c_str());
        if(!ui::IsAnyItemActive())changing=false;
    }
    void draw(Studio* v,const std::string& task,const fs::path& snapshot){
        if(!shown)return;
        if(glfwWindowShouldClose(panel)||glfwGetKey(panel,GLFW_KEY_ESCAPE)==GLFW_PRESS){
            glfwSetWindowShouldClose(panel,GLFW_FALSE);glfwHideWindow(panel);shown=false;return;
        }
        ContextScope scope(panel);
        int w,h;glfwGetFramebufferSize(panel,&w,&h);if(!w||!h)return;
        ImGui_ImplOpenGL2_NewFrame();ImGui_ImplGlfw_NewFrame();ui::NewFrame();
        ui::SetNextWindowPos({0,0});ui::SetNextWindowSize(ui::GetIO().DisplaySize);
        ui::Begin("##inspector",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings);
        if(!task.empty()||!v){
            ui::PushFont(title);ui::TextUnformatted("Astra");ui::PopFont();
            heading("LOADING");ui::TextWrapped("%s",task.c_str());
            if(button("Cancel build"))abort=true;
        }else if(v->movie){
            auto p=v->movie->progress();
            ui::PushFont(title);ui::TextUnformatted("Movie export");ui::PopFont();
            heading("ENCODING");
            ui::ProgressBar(float(p.encoded)/std::max(1,p.total),{-1,20*scaleUI});
            ui::Text("Frame %d of %d    /    %.1f s",p.encoded,p.total,p.elapsed*.001);
            if(p.encoded>0)ui::Text("Throughput    %.2f fps",p.encoded*1000./std::max(1.,p.elapsed));
            if(button("Cancel export"))abort=true;
            hint("The destination is published only when encoding succeeds.");
        }else content(*v);
        ui::End();ui::Render();
        glViewport(0,0,w,h);glClearColor(.058f,.064f,.075f,1);glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL2_RenderDrawData(ui::GetDrawData());
        if(!snapshot.empty()){
            std::vector<unsigned char> rgb(Size(w)*h*3);
            glPixelStorei(GL_PACK_ALIGNMENT,1);
            glReadPixels(0,0,w,h,GL_RGB,GL_UNSIGNED_BYTE,rgb.data());
            for(int j=0;j<h/2;++j)std::swap_ranges(rgb.data()+3*w*j,rgb.data()+3*w*(j+1),rgb.data()+3*w*(h-1-j));
            Destination dest(snapshot,v&&v->options.overwrite);png(dest.path(),rgb,w,h);dest.commit();
        }
        glfwSwapBuffers(panel);
        if(closePanel){closePanel=false;shown=false;glfwHideWindow(panel);}
    }
};
Inspector::Inspector(const Options& o,GLFWwindow* view):data(std::make_unique<Impl>(o,view)){}
Inspector::~Inspector()=default;
bool Inspector::visible()const{return data->shown;}
bool Inspector::cancelled(){return std::exchange(data->abort,false);}
void Inspector::attach(Studio& v){data->attach(v);}
// Hidden finite-run regression hook. Exercise the same checkpoint, tab,
// selection and upload code used by the widgets without injecting OS input.
void Inspector::exercise(Studio& v,int step){
    auto& s=*v.world;
    auto ensure=[](bool value,const char* reason){if(!value)throw std::runtime_error(reason);};
    if(step==0){
        data->select(s,U(s.objects.size()/2));
        auto index=data->selected.index;
        float old=s.objects[index].tint;
        data->remember(v);s.objects[index].tint=.265f;
        data->restore(v,true);ensure(s.objects[index].tint==old,"Inspector undo");
        data->restore(v,false);ensure(s.objects[index].tint==.265f,"Inspector redo");
        data->restore(v,true);
    }
    if(step==1){
        data->remember(v);s.materials[0].roughness=.926f;
        v.materialChanged=true;v.changed();
    }
    if(step==2)data->restore(v,true);
    if(step==3){
        data->remember(v);v.options.glyphW=9;v.options.glyphH=16;v.fontChanged=true;v.changed();
    }
    if(step==4)data->restore(v,true);
    if(step==5){
        auto copy=v.options;
        copy.generator.sectors=36;
        v.replacement=std::move(copy);
    }
    if(step==6){
        ensure(v.options.generator.sectors==36,"Asynchronous scene rebuild");
        auto invalid=v.options;invalid.project.base="invalid-restore-probe";v.replacement=std::move(invalid);
    }
    if(step==7){
        ensure(v.session&&v.options.generator.sectors==36&&v.note.find("invalid-restore-probe")!=std::string::npos,
               "Failed scene recovery");
        v.note="Recovery test passed";std::cerr<<"Inspector restore and rebuild checks passed\n";
    }
    if(step==8){
        v.jump(s.paths.back().id);
        if(s.hydrology.enabled){
            for(auto& obj:s.objects)if(obj.mask&&obj.mask!=255){
                U mask=obj.mask;
                obj.setVisible(false);ensure(!obj.mask,"Hide optical surface");
                obj.setVisible(true);ensure(obj.mask==mask,"Restore optical surface");
            }
            auto before=s.hydrology;
            data->remember(v);s.hydrology.falls=.381f;s.hydrology.reflect=!before.reflect;
            data->restore(v,true);
            ensure(s.hydrology.falls==before.falls&&s.hydrology.reflect==before.reflect,"Water undo");
            data->restore(v,false);
            ensure(s.hydrology.falls==.381f&&s.hydrology.reflect!=before.reflect,"Water redo");
            data->restore(v,true);
        }
        if(s.climate.enabled){
            auto before=s.climate;
            data->remember(v);s.climate.snow=.223f;s.climate.beacons=!before.beacons;
            data->restore(v,true);
            ensure(s.climate.snow==before.snow&&s.climate.beacons==before.beacons,"Weather undo");
            data->restore(v,false);
            ensure(s.climate.snow==.223f&&s.climate.beacons!=before.beacons,"Weather redo");
            data->restore(v,true);
        }
    }
    auto& o=v.options;
    if(!o.testExportDir.empty()){
        // Use the editor's normal file requests, including its preview and
        // return to live presentation. Never replace files in the test folder.
        if(step==9){
            o.customPitch=false;o.dense=true;o.metadata=true;o.overwrite=false;
            quality(o,"performance");o.width=3840;o.height=2160;
            v.stillPath=o.testExportDir/"inspector.png";v.still=true;
        }
        if(step==10){
            ensure(v.note.find("Saved ")==0&&fs::exists(v.stillPath),"Inspector still export");
            o.width=480;o.height=270;o.fps=12;o.codec="h264";o.loopHistory=4;
            v.jump("wallpaper");v.movieSeconds=1;v.movieLoop=true;
            v.moviePath=o.testExportDir/"loop.mp4";v.video=true;
        }
        if(step==11){
            ensure(v.note.find("Saved ")==0&&fs::exists(v.moviePath),"Inspector movie export");
            std::cerr<<"Inspector still, circular export and return to live view passed\n";
        }
    }
    data->page=step%6;
    if(step==11)std::cerr<<"Inspector pages, material upload, atlas and camera checks passed\n";
}
void Inspector::select(const Scene& s,U i){data->select(s,i);}
void Inspector::library(){data->page=6;data->feedback="Choose a thumbnail for a live preview. B returns here.";}
void Inspector::toggle(){
    data->shown=!data->shown;
    if(!data->shown)glfwHideWindow(data->panel);
    else if(!data->hidden)glfwShowWindow(data->panel);
}
void Inspector::draw(Studio* v,const std::string& task,const fs::path& snap){data->draw(v,task,snap);}
}
