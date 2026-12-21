#include "clearance.hpp"
#include "engine/render/cpu/bvh.hpp"
namespace astra {
std::vector<Clearance> clearances(const Scene& s,int steps,float radius,std::stop_token stop){
    if(steps<1||steps>4096||radius<.001f||radius>100)throw std::runtime_error("Invalid path validation bounds");
    Jobs jobs(4);CpuAccel bvh(s,jobs);
    std::vector<Clearance> result;Pose pose;
    for(auto& path:s.paths){
        Clearance record{path.id,steps,farClip};
        for(int i=0;i<=steps;++i){
            if(stop.stop_requested())throw std::runtime_error("Camera validation cancelled");
            double u=double(i)/steps;
            Camera c=path.sample(u);View view(c,240,77,1.75f);
            if(!valid(view.right)||!valid(view.up)||len2(c.eye-c.target)<1e-9f||
               std::abs(dot(unit(c.up),view.forward))>.999f)throw std::runtime_error("Degenerate orientation in "+path.id);
            pose.evaluate(s,view,u*path.seconds,path.id=="wallpaper"?float(u):-1.f,i==0,1,true,path.seconds,true);
            bvh.update(pose);
            // Include a segment neighbourhood, not just the spline knots.
            // At each motion sample cover the path to either side with
            // bounding spheres, including the camera body and chord error.
            auto test=[&](V p,float pad){
                auto hit=bvh.proximity(p,radius*16+pad);
                float dist=hit.t-pad;
                if(dist<record.distance){record.distance=dist;record.phase=float(u);record.object=hit.id;}
                if(dist<=radius)throw std::runtime_error("Camera collision on "+path.id+" at "+
                    std::to_string(u)+" with "+s.objects.at(hit.id).name);
            };
            auto segment=[&](auto& self,double a,double b,int level)->void{
                double mid=(a+b)*.5;
                V p=path.sample(mid).eye;
                float pad=std::max(length(p-path.sample(a).eye),length(p-path.sample(b).eye))*1.05f;
                if(pad>radius&&level<9&&bvh.proximity(p,radius*8+pad)){
                    self(self,a,mid,level+1);self(self,mid,b,level+1);
                }else test(p,pad);
            };
            segment(segment,std::max(0.,u-.5/steps),std::min(1.,u+.5/steps),0);
        }
        result.push_back(record);
    }
    return result;
}
}
