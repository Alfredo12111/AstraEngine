#include "site.hpp"
#include "engine/environment/botany.hpp"
#include "engine/environment/atmosphere.hpp"

namespace astra::north {
void Site::forest(){
    using namespace botany;
    using exterior::field2;
    U forest=s.group("Taiga",root),garden=s.group("Roadside thickets",root);
    Bark bark{f.twig,f.birch,f.earth,f.pine,f.bough,f.drift,f.snow};
    std::vector<Crown> stock;
    for(U i=0;i<13;++i){
        check();
        auto type=i<5?Species::Spruce:i<9?Species::Pine:i<11?Species::Birch:Species::Willow;
        stock.push_back(grow(s,type,bark,hash32(g.seed+i*7741),g.detail));
    }
    auto tree=[&](float u,float v,float size,U family,U seed,bool alive){
        float k=.76f+uniform(seed+741)*.46f;
        V point{u,survey(u,v)-.078f,v};
        M tr=move(point)*ry(tau*uniform(seed+92))*scale(V{k,1,k}*size);
        U parent=family>=11?garden:forest;
        if(alive){
            Motion sway;sway.driver=Driver::Gust;sway.axis=unit(V{.31f,0,1.f});
            sway.sway=(.0033f+.0062f*uniform(seed))*(family>=9?1.68f:1.f);
            sway.cycles=3.7f+uniform(seed+1)*3.4f;sway.offset=uniform(seed+2)*.36f+u*.018f;
            parent=s.group("Windward",parent,move(point),sway);tr.o={};
        }
        U index=stock.at(family).plant(s,parent,tr,.66f+.43f*uniform(seed+3));
        if(!alive)s.objects[index].minFootprint=family>=11?1.19f:.48f;
    };
    // Staggered strata plus a continuous density field break up stand edges.
    // No uniform grid survives into the positions. Silence the flight line
    // through the gate and leave a belt of birch around the concrete pads.
    auto seedStand=[&](float radius,float spacing,float from,U salt){
        int n=int(radius/spacing);
        for(int i=-n;i<=n;++i){
            if(i%16==0)check();
            for(int j=-n;j<=n;++j){
                U h=hash32(g.seed+U(i)*732199u+U(j)*78371u+salt);
                float u=(i+uniform(h)-.5f)*spacing,v=(j+uniform(h+1)-.5f)*spacing;
                float r=std::sqrt(u*u+v*v);
                if(r<from||r>radius||r<46)continue;
                if(std::abs(u)<65&&v>-49&&v<18)continue;
                if(v>10&&v<191&&std::abs(u-road(v))<10.5f)continue;
                if(v>-8&&v<161){
                    float corridor=std::max(0.f,139-v);
                    if(std::abs(u)<corridor*.53f+6.4f||std::abs(u)<29)continue;
                }
                if(v<0&&std::abs(u-66)<42&&std::abs(v+86)<43)continue;
                if(sq(u-hill.x)+sq(v-hill.z)<44*44)continue;
                // A cleared service lane for the lattice structures.
                if(v<-210&&v>-471&&std::abs(v-field.z-.199f*(u-field.x))<23)continue;
                float dense=field2(u*.023f,v*.025f)*.35f+field2(u*.006f,v*.013f)*.65f;
                float chance=smooth(.208f,.663f,dense)*.78f+.076f;
                float timber=field2(u*.008f+19.4f,v*.0067f+9);
                if(v>104&&v<440)chance*=.55f;
                if(r>335)chance*=.39f+1.135f*smooth(.22f,.61f,timber);
                if(sq(u-hill.x)+sq(v-hill.z)<sq(102.f)&&v>hill.z)chance*=.79f;
                if(v>11&&v<40&&u<-60&&std::abs(u+2*v+29)<6.3f)continue;
                if(uniform(h+2)>chance*g.forest)continue;
                float age=uniform(h+3),type=uniform(h+4);
                U species=type<.064f?9+h%2:type<.38f?5+h%4:h%5;
                float heightK=(.38f+age*.81f)*(.6f+dense*.64f);
                if(v>-140&&u>0&&std::abs((u-1)/(139-v)-.3f)<.128f)heightK*=.61f;
                tree(u,v,heightK,species,h,r<130);
            }
        }
    };
    seedStand(335,5.57f,0,91);
    seedStand(811,9.12f,335,586);
    seedStand(1440,19.37f,811,91);
    const V margins[]={{-18,.83f,104},{-25,1.18f,95},{-28,.64f,83},{-32,.72f,78},
        {-39,.43f,60},{-46,.63f,48},{-48,.77f,50},{-56,1.18f,37},{-61,.94f,26},
        {23,1.04f,103},{26,.84f,96},{33,.76f,87},{35,.55f,74},{38,.66f,71},
        {47,.87f,55},{51,.94f,50},{31,.52f,35},{19,.41f,33},{17,.53f,7},
        {-42,.56f,-8},{-32,.72f,-15},{-21,.63f,-25},{-17,.39f,-29},{-9,.66f,-29}};
    U id=0;
    for(V v:margins){
        U kind=(id==1||id==13||id==16||id==6)?9+id%2:id%9;
        tree(v.x,v.z,v.y,kind,g.seed+id*4231,true);++id;
    }
    Rng r{g.seed+5534};
    U grasses[4];
    for(auto& m:grasses)m=meadow(s,bark,++id+g.seed);
    for(int i=0;i<2310;++i){
        float v=15+124*r.value(),sign=(i%2?1.f:-1.f);
        float u=road(v)+sign*(5.41f+sq(r.value())*22.7f);
        if(i<1344){
            u=66+(r.value()-.5f)*72;v=-86+(r.value()-.5f)*80;
            auto slab=[&](float px,float pz,float w,float h){return std::abs(u-px)<w&&std::abs(v-pz)<h;};
            if(slab(62,-83,9.9f,8.71f)||slab(86,-95,10.37f,9.16f)||slab(51,-104,10.89f,9.94f)||
               slab(42,-67,8.4f,4.42f)||slab(81,-60,2.8f,2.9f)||slab(75,-65,2.9f,12.1f))continue;
        }
        if(i>=1344&&v<37&&std::abs(u)<(v<27?36:17))continue;
        float d=.36f+1.27f*r.value();
        if(i%11==0||(i<1344&&i%7==0)){
            tree(u,v,d*.64f,11+i%2,hash32(i+g.seed),i%3!=0);
        }else if(i%29==3&&i>=1344&&std::abs(u-road(v))>10){
            tree(u,v,.091f+.139f*d,i%5,hash32(i+g.seed),true);
        }else{
            auto& o=s.objects[s.place(grasses[i%4],move({u,survey(u,v),v})*ry(tau*r.value())*scale(V(d)),garden)];
            o.minFootprint=1.14f;
        }
    }
}
}
