#pragma once
// What the camera can reach, kept for each part of a character.
// seen() gives the last answer for a part and asks again once that is old. A part's first
// question is always asked; later ones draw on a per-frame allowance, so a crowd costs a bounded
// number of probes. A hidden part is asked again sooner, since it may come back into view, and
// everything is while the camera moves. A full table gives up the part asked longest ago.
template<class Key,class Spot,int Slots>
struct Sights {
 struct Answer {Key key{};bool open[2]{true,true},known[2]{};ULONGLONG now[2]{};};
 static constexpr ULONGLONG openMs=150,shutMs=60,moveMs=60;
 static constexpr int allowance=12;
 Answer table[Slots]{};
 unsigned shut=0;
 int openLeft=allowance,shutLeft=allowance;
 void newFrame(){openLeft=shutLeft=allowance;}
 // ask(key, part, spot) says whether the camera has a line to the part.
 template<class Ask> bool seen(Key key,int part,Spot spot,ULONGLONG tick,bool moved,Ask ask){
  Answer* s=nullptr;Answer* oldest=table;
  for(auto& c:table){
   if(c.key==key){s=&c;break;}
   if(c.now[0]+c.now[1]<oldest->now[0]+oldest->now[1])oldest=&c;
  }
  if(!s){s=oldest;*s=Answer{};s->key=key;}
  bool first=!s->known[part];
  int& left=s->open[part]?openLeft:shutLeft;
  if(first||(tick-s->now[part]>=(moved?moveMs:s->open[part]?openMs:shutMs)&&left>0)){
   if(!first)--left;
   s->open[part]=ask(key,part,spot)!=false;s->now[part]=tick;s->known[part]=true;
   if(!s->open[part])++shut;
  }
  return s->open[part];
 }
};
