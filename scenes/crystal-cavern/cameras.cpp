#include "basin.hpp"

namespace astra::karst {
void Basin::cameras(){
    auto shot=[&](V eye,V target,float fov){return Camera{eye*g.scale,target*g.scale,up,fov};};
    auto path=[&](std::string id,std::string title,std::vector<Camera> route,float seconds=150,bool closed=true){
        Path p{std::move(id),std::move(title),std::move(route),seconds,closed,{}};
        p.prepare();s.paths.push_back(std::move(p));
    };
    auto lake=shot({-14,89,820},{55,130,-470},52);
    path("confluence","The Confluence",{lake});
    path("forest","Selenite Forest",{shot({1283,149,-231},{1053,162,42},73)});
    path("veil","Cathedral Falls",{shot({-46,59,-513},{237,212,-999},61)});
    path("rift","The Great Rift",{shot({-1985,182,341},{-2021,-188,-341},71)});
    path("cathedral","The High Vault",{shot({-351,96,104},{-515,499,-697},73)});
    path("submerged","Under the Mirror",{shot({57,-99,205},{-10,-31,-33},70)});
    path("cleavage","Crystal Interior",{shot({-171,111,557},{-197,125,481},41)});
    path("narrows","Between the Islands",{shot({-23,6,511},{48,73,-463},56)});
    path("vault","Hanging Gardens",{shot({68,364,213},{-188,834,-607},68)});
    path("outfall","The Last Descent",{shot({-1726,-66,-854},{-1741,-264,-322},78)});
    path("spar","Chlorite Crown",{shot({70,97,277},{409,152,133},61)});
    path("tributary","The Eastern Weir",{shot({1000,142,698},{1310,167,412},57)});
    path("soundings","Flooded Arch",{shot({-73,-116,17},{-32,-90,-162},69)});
    path("spring","First Drops",{shot({-295,1.53f,318},{-301,1.01f,311},46)});
    path("grotto","Rimstone Pool",{shot({-297,1.27f,322},{-297,1.78f,308},58)});
    path("foxfire","By the Spring",{shot({-299.18f,1.51f,313.91f},{-299.85f,1.37f,312.52f},39)});
    path("plunge","Under the Cataract",{shot({122,35,-623},{239,308,-894},72)});
    path("headwaters","The Headwaters",{shot({174,576,-872},{244,547,-1115},53)});
    path("overlook","Rim of the Caldera",{shot({83,465,804},{-67,156,-296},58)});
    path("passage","From Shore to Falls",{
        lake,shot({12,72,730},{21,118,-292},52),
        shot({39,32,482},{44,132,-233},55),shot({118,23,195},{323,179,61},61),
        shot({187,67,-67},{301,123,-493},61),shot({155,103,-362},{174,203,-931},58),
        shot({127,156,-593},{193,274,-989},64),shot({183,257,-716},{224,285,-995},62)},240,false);
    path("drift","Below the Waterline",{
        shot({62,-18,285},{-48,-64,52},67),shot({31,-51,204},{-72,-41,-19},65),
        shot({8,-74,84},{-85,-7,12},66),shot({-12,-97,-38},{-27,-87,-145},61),
        shot({-29,-106,-154},{-12,-37,-228},69)},149,false);
    path("race","Above the Rapids",{
        shot({147,578,-906},{234,544,-1137},58),shot({181,562,-962},{223,547,-1115},59),
        shot({213,546,-1012},{221,546,-1168},63),shot({244,539,-1061},{215,539,-1164},65),
        shot({231,537,-1111},{199,542,-1195},67)},95,false);
    path("tide","A Slow Crossing",{
        lake,shot({19,79,791},{72,129,-399},51),
        shot({36,62,741},{50,135,-384},51),shot({15,51,685},{24,126,-385},52),
        shot({-14,53,657},{5,121,-375},55),shot({-47,75,693},{6,119,-403},54),
        shot({-63,99,750},{15,124,-436},53),shot({-49,101,798},{34,130,-469},52)},190);
    path("wallpaper","Still Waters",{lake},180);
}
}
